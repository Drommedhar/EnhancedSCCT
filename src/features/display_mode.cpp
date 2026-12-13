#include "stdafx.h"
#include "config.hpp"
#include "display_mode.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

// OpenWindow overwrites StartupFullscreen after loading the config, so the ini setting is applied afterward.
// Borderless uses the engine's windowed path at the monitor size, then restores the borderless window style.
// WM_SIZE re-entries at that size skip the second reset.
// -fullscreen / -borderless / -windowed and -res=WxH override the ini for one launch (the editor's Play Map passes them).

static Config::Value nDisplayMode("Display", "DisplayMode", 0);

bool TimeDemoPlayback();   // fps_limit.cpp

namespace
{
    enum { Fullscreen, Borderless, Windowed };

    // UGameEngine
    constexpr ptrdiff_t Engine_Client = 0x44;

    // UWindowsClient
    constexpr ptrdiff_t Client_Viewports    = 0x2C;   // TArray<UViewport*>
    constexpr ptrdiff_t WindowedViewportX   = 0x50;
    constexpr ptrdiff_t WindowedViewportY   = 0x54;
    constexpr ptrdiff_t FullscreenViewportX = 0x58;
    constexpr ptrdiff_t FullscreenViewportY = 0x5c;
    constexpr ptrdiff_t StartupFullscreen   = 0xd8;   // BITFIELD, mask 1

    // UWindowsViewport
    constexpr ptrdiff_t Viewport_RenDev   = 0x60;
    constexpr ptrdiff_t Viewport_Window   = 0x1F0;    // WWindow*, hWnd at +4
    constexpr ptrdiff_t Viewport_Captured = 0x210;    // last SetMouseCapture Capture argument
    constexpr ptrdiff_t Window_hWnd       = 0x4;
    constexpr size_t    SetMouseCaptureSlot = 59;
    constexpr size_t    SetResVtableSlot    = 0x68 / sizeof(void*);

    using SetMouseCaptureFn = void(__thiscall*)(void* viewport, int capture, int clip, int focusOnly);
    using SetResFn          = int(__thiscall*)(void* renDev, void* viewport, int x, int y, int fullscreen, int colorBytes);

    SafetyHookMid    g_editorTest{};
    SafetyHookInline g_setRes{};
    bool             bInSetRes = false;
    int32_t          g_mode = Fullscreen;
    LONG             g_windowedStyle = 0;   // the caption style borderless replaced
    uintptr_t        g_setResFn = 0;
    uintptr_t        g_viewportVtable = 0;
    int32_t          g_resX = 0;
    int32_t          g_resY = 0;

    std::wstring LowerCommandLine()
    {
        std::wstring line(GetCommandLineW());
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line + L' ';
    }

    int32_t CommandLineMode(const std::wstring& line)
    {
        if (line.find(L" -fullscreen ") != std::wstring::npos) return Fullscreen;
        if (line.find(L" -borderless ") != std::wstring::npos) return Borderless;
        if (line.find(L" -windowed ") != std::wstring::npos)   return Windowed;
        return -1;
    }

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    // The monitor's desktop mode: in exclusive fullscreen the monitor runs the game's resolution instead
    bool DesktopArea(HWND hWnd, RECT& area)
    {
        MONITORINFOEXW monitor{};
        monitor.cbSize = sizeof(monitor);
        if (!GetMonitorInfoW(MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY), &monitor))
            return false;

        area = monitor.rcMonitor;

        DEVMODEW desktop{};
        desktop.dmSize = sizeof(desktop);
        if (EnumDisplaySettingsExW(monitor.szDevice, ENUM_REGISTRY_SETTINGS, &desktop, 0) &&
            desktop.dmPelsWidth > 0 && desktop.dmPelsHeight > 0)
        {
            if (desktop.dmFields & DM_POSITION)
            {
                area.left = desktop.dmPosition.x;
                area.top  = desktop.dmPosition.y;
            }
            area.right  = area.left + static_cast<LONG>(desktop.dmPelsWidth);
            area.bottom = area.top + static_cast<LONG>(desktop.dmPelsHeight);
        }
        return true;
    }

    const char* Name(int32_t mode)
    {
        return mode == Borderless ? "borderless" : mode == Windowed ? "windowed" : "fullscreen";
    }

    // EBP holds the client here.
    void EditorTest(SafetyHookContext& ctx)
    {
        auto client = ctx.ebp;

        if (!scct::IsReadable(reinterpret_cast<const void*>(client), StartupFullscreen + sizeof(int32_t)))
        {
            spdlog::error("DisplayMode: client {:08X} unreadable, left fullscreen", client);
            return;
        }

        auto field = [client](ptrdiff_t offset) -> int32_t& { return *reinterpret_cast<int32_t*>(client + offset); };

        // Keep the video menu resolution in the fullscreen pair while switching to windowed mode
        const int32_t x = g_resX > 0 ? g_resX : field(FullscreenViewportX);
        const int32_t y = g_resY > 0 ? g_resY : field(FullscreenViewportY);

        spdlog::info("DisplayMode: {}x{}, was {}x{} windowed / {}x{} fullscreen", x, y,
            field(WindowedViewportX), field(WindowedViewportY),
            field(FullscreenViewportX), field(FullscreenViewportY));

        if (g_mode == Fullscreen)
        {
            field(FullscreenViewportX) = x;
            field(FullscreenViewportY) = y;
            return;
        }

        field(StartupFullscreen) = 0;
        field(WindowedViewportX) = x;
        field(WindowedViewportY) = y;
    }

    int __fastcall SetRes_Hook(void* self, void*, uint8_t* viewport, int x, int y, int fullscreen, int colorBytes)
    {
        auto window = viewport ? *reinterpret_cast<uint8_t**>(viewport + Viewport_Window) : nullptr;
        auto hWnd   = window ? *reinterpret_cast<HWND*>(window + Window_hWnd) : nullptr;

        RECT area{};
        if (g_mode != Borderless || fullscreen || scct::GIsEditor || !hWnd || !DesktopArea(hWnd, area))
            return g_setRes.thiscall<int>(self, viewport, x, y, fullscreen, colorBytes);

        if (bInSetRes)
            return 1;

        x = area.right - area.left;
        y = area.bottom - area.top;

        // Leaving fullscreen releases mouse capture, so restore it after the window is resized
        const bool wasCaptured = *reinterpret_cast<int32_t*>(viewport + Viewport_Captured) != 0;

        bInSetRes = true;
        int result = g_setRes.thiscall<int>(self, viewport, x, y, fullscreen, colorBytes);

        if (result)
        {
            const LONG style = GetWindowLongW(hWnd, GWL_STYLE);
            if (!(style & WS_POPUP))
                g_windowedStyle = style;

            SetWindowLongW(hWnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(hWnd, nullptr, area.left, area.top, x, y, SWP_NOZORDER | SWP_FRAMECHANGED);

            // The clip rectangle is taken when the mouse is captured, so it is renewed on the final client area
            if (wasCaptured || *reinterpret_cast<int32_t*>(viewport + Viewport_Captured))
                (*reinterpret_cast<SetMouseCaptureFn**>(viewport))[SetMouseCaptureSlot](viewport, 1, 1, 1);
        }

        bInSetRes = false;

        spdlog::info("DisplayMode: borderless {}x{} at {},{}{}{}", x, y, area.left, area.top,
            wasCaptured ? ", mouse recaptured" : "", result ? "" : ", SetRes FAILED");
        return result;
    }

    void* Viewport()
    {
        auto engine = scct::GEngine;
        auto client = engine ? At<uint8_t*>(engine, Engine_Client) : nullptr;
        if (!client)
            return nullptr;

        auto& viewports = *reinterpret_cast<scct::ScctTArray*>(client + Client_Viewports);
        if (viewports.ArrayNum < 1)
            return nullptr;

        auto viewport = static_cast<void**>(viewports.Data)[0];
        return viewport && At<uintptr_t>(viewport, 0) == g_viewportVtable ? viewport : nullptr;
    }
}

int32_t DisplayMode_Current()
{
    return g_mode;
}

bool DisplayMode_NativeSize(int32_t& width, int32_t& height)
{
    auto viewport = Viewport();
    auto window   = viewport ? At<uint8_t*>(viewport, Viewport_Window) : nullptr;
    auto hWnd     = window ? At<HWND>(window, Window_hWnd) : nullptr;

    RECT area{};
    if (!DesktopArea(hWnd, area))
        return false;

    width  = area.right - area.left;
    height = area.bottom - area.top;
    return true;
}

void DisplayMode_KeepResolution(int32_t width, int32_t height)
{
    auto engine = scct::GEngine;
    auto client = engine ? At<uint8_t*>(engine, Engine_Client) : nullptr;
    if (!client || width <= 0 || height <= 0)
        return;

    At<int32_t>(client, FullscreenViewportX) = width;
    At<int32_t>(client, FullscreenViewportY) = height;
}

bool DisplayMode_Change(int32_t mode, int32_t width, int32_t height)
{
    if (mode == g_mode)
        return true;

    if (mode != Fullscreen && mode != Borderless && mode != Windowed)
        return false;

    if (mode == Borderless && !g_setRes)
    {
        spdlog::error("DisplayMode: borderless needs the SetRes hook, which is not installed");
        return false;
    }

    auto viewport = Viewport();
    auto renDev   = viewport ? At<uint8_t*>(viewport, Viewport_RenDev) : nullptr;
    auto window   = viewport ? At<uint8_t*>(viewport, Viewport_Window) : nullptr;
    auto hWnd     = window ? At<HWND>(window, Window_hWnd) : nullptr;

    if (!renDev || !hWnd || (*reinterpret_cast<uintptr_t**>(renDev))[SetResVtableSlot] != g_setResFn)
    {
        spdlog::error("DisplayMode: no viewport / render device to change to {}", Name(mode));
        return false;
    }

    auto client = At<uint8_t*>(scct::GEngine, Engine_Client);

    if (width <= 0 || height <= 0)
    {
        width  = At<int32_t>(client, FullscreenViewportX);
        height = At<int32_t>(client, FullscreenViewportY);
    }

    int x = width;
    int y = height;

    if (mode == Windowed)
    {
        // Only the fullscreen switch puts a caption back, so one taken by borderless is restored here
        if ((GetWindowLongW(hWnd, GWL_STYLE) & WS_POPUP) && g_windowedStyle)
            SetWindowLongW(hWnd, GWL_STYLE, g_windowedStyle);
    }

    const int32_t previous = g_mode;
    g_mode = mode;

    auto setRes = reinterpret_cast<SetResFn>((*reinterpret_cast<uintptr_t**>(renDev))[SetResVtableSlot]);
    const int result = setRes(renDev, viewport, x, y, mode == Fullscreen, 0);

    if (!result)
    {
        spdlog::error("DisplayMode: {} -> {} at {}x{}: SetRes FAILED, ini left as it was", Name(previous), Name(mode), x, y);
        return false;
    }

    spdlog::info("DisplayMode: {} -> {} at {}x{}", Name(previous), Name(mode), x, y);

    nDisplayMode.value = static_cast<float>(mode);
    Config::Write(nDisplayMode);
    return true;
}

bool EditorLaunchRequested();

FEATURE(PreInit, DisplayMode)
{
    // Disabled under the editor because its windows are owned by the editor and the SetRes hook prevents HitTest from installing
    if (EditorLaunchRequested())
    {
        spdlog::info("DisplayMode: off under the editor");
        return;
    }

    auto setRes       = hook::pattern("A1 ? ? ? ? 81 EC 80 00 00 00 85 C0");
    auto renDevCtor   = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 86 EC 40 00 00 01 00 00 00");
    auto viewportCtor = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 46 2C ? ? ? ? 89 9E F4 01 00 00 88 9E 84 02 00 00");
    if (viewportCtor.size() == 1)
        g_viewportVtable = *viewportCtor.get_first<uintptr_t>(2);

    if (setRes.size() == 1 && renDevCtor.size() == 1 && *setRes.get_first<int*>(1) == &scct::GIsEditor &&
        (*renDevCtor.get_first<uintptr_t*>(2))[SetResVtableSlot] == reinterpret_cast<uintptr_t>(setRes.get_first(0)))
    {
        g_setResFn = reinterpret_cast<uintptr_t>(setRes.get_first(0));
        g_setRes = safetyhook::create_inline(setRes.get_first(0), reinterpret_cast<void*>(SetRes_Hook));
    }
    else
        spdlog::error("DisplayMode: SetRes or its render device slot not found, borderless unavailable");

    int32_t mode = nDisplayMode;

    const std::wstring line = LowerCommandLine();
    if (const int32_t forced = CommandLineMode(line); forced >= 0)
    {
        spdlog::info("DisplayMode: {} from the command line, ini has {}", Name(forced), mode);
        mode = forced;
    }

    if (const size_t at = line.find(L" -res="); at != std::wstring::npos)
    {
        int x = 0, y = 0;
        if (swscanf_s(line.c_str() + at + 6, L"%dx%d", &x, &y) == 2 && x > 0 && y > 0)
        {
            g_resX = x;
            g_resY = y;
            spdlog::info("DisplayMode: {}x{} from the command line", x, y);
        }
        else
            spdlog::error("DisplayMode: -res= is not WIDTHxHEIGHT, ignored");
    }

    // A timedemo starts the client at 1024x768 (it loads no profile, where the game keeps its resolution): it takes the
    // size SplinterCell3.ini gives, as -res= would
    if (TimeDemoPlayback() && g_resX <= 0)
    {
        wchar_t exe[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring ini(exe);
        ini = ini.substr(0, ini.find_last_of(L"\\/") + 1) + L"SplinterCell3.ini";
        const bool windowed = mode == Windowed;
        const int x = GetPrivateProfileIntW(L"WinDrv.WindowsClient", windowed ? L"WindowedViewportX" : L"FullscreenViewportX", 0, ini.c_str());
        const int y = GetPrivateProfileIntW(L"WinDrv.WindowsClient", windowed ? L"WindowedViewportY" : L"FullscreenViewportY", 0, ini.c_str());
        if (x > 0 && y > 0)
        {
            g_resX = x;
            g_resY = y;
            spdlog::info("DisplayMode: timedemo at {}x{} from SplinterCell3.ini", x, y);
        }
    }

    if (mode != Fullscreen && mode != Borderless && mode != Windowed)
    {
        spdlog::error("DisplayMode: {} is not 0, 1 or 2, left fullscreen", mode);
        return;
    }

    if (mode == Fullscreen && g_resX <= 0)
        return;

    if (mode == Borderless && !g_setRes)
        return;

    auto editorTest = hook::pattern("39 1D ? ? ? ? 74 06 89 9D D8 00 00 00");
    if (editorTest.size() != 1 || *editorTest.get_first<int*>(2) != &scct::GIsEditor || !g_viewportVtable)
    {
        spdlog::error("DisplayMode: pattern not found, not installed");
        return;
    }

    g_editorTest = safetyhook::create_mid(editorTest.get_first(0), EditorTest);
    g_mode = mode;

    spdlog::info("DisplayMode: {}", mode == Borderless ? "borderless at the monitor resolution" : Name(mode));
}

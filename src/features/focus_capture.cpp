#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// Capture the mouse on input in windowed mode, but not when the cursor is on the window frame
constexpr bool bFocusCapture = true;

namespace
{
    constexpr size_t    TickSlot            = 24;   // UGameEngine
    constexpr size_t    SetMouseCaptureSlot = 59;   // UWindowsViewport

    constexpr ptrdiff_t Engine_Client     = 0x44;
    constexpr ptrdiff_t Client_Viewports  = 0x2C;    // TArray<UViewport*>
    constexpr ptrdiff_t Viewport_Window   = 0x1F0;   // WWindow*
    constexpr ptrdiff_t Viewport_BlitFlags = 0x204;  // bit 0 = fullscreen
    constexpr ptrdiff_t Viewport_Captured = 0x210;
    constexpr ptrdiff_t Window_hWnd       = 0x4;

    using TickFn            = void(__thiscall*)(void* engine, float deltaSeconds);
    using SetMouseCaptureFn = void(__thiscall*)(void* viewport, int capture, int clip, int focusOnly);

    TickFn Tick = nullptr;
    bool   bWasForeground = false;

    SafetyHookMid g_activateHide{};
    uintptr_t g_activateHideDone = 0;
    uintptr_t g_viewportVtable = 0;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    void* Viewport(void* engine)
    {
        auto client = At<uint8_t*>(engine, Engine_Client);
        if (!client)
            return nullptr;

        auto& viewports = *reinterpret_cast<scct::ScctTArray*>(client + Client_Viewports);
        if (viewports.ArrayNum < 1)
            return nullptr;

        auto viewport = static_cast<void**>(viewports.Data)[0];
        return viewport && At<uintptr_t>(viewport, 0) == g_viewportVtable ? viewport : nullptr;
    }

    bool CursorOnFrame(HWND hWnd)
    {
        POINT cursor{};
        RECT  window{};
        RECT  client{};

        if (!GetCursorPos(&cursor) || !GetWindowRect(hWnd, &window) || !GetClientRect(hWnd, &client))
            return false;

        MapWindowPoints(hWnd, nullptr, reinterpret_cast<POINT*>(&client), 2);
        return PtInRect(&window, cursor) && !PtInRect(&client, cursor);
    }

    // ESI is the viewport throughout the window proc
    void ActivateHide_Hook(SafetyHookContext& ctx)
    {
        if (!(At<uint32_t>(reinterpret_cast<void*>(ctx.esi), Viewport_BlitFlags) & 1))
            ctx.eip = g_activateHideDone;
    }

    void __fastcall Tick_Hook(void* self, void* edx, float deltaSeconds)
    {
        auto viewport = Viewport(self);
        auto window   = viewport ? At<uint8_t*>(viewport, Viewport_Window) : nullptr;
        auto hWnd     = window ? *reinterpret_cast<HWND*>(window + Window_hWnd) : nullptr;

        bool bForeground = hWnd && GetForegroundWindow() == hWnd;

        if (bForeground && !bWasForeground && !At<int32_t>(viewport, Viewport_Captured))
        {
            if (CursorOnFrame(hWnd))
            {
                spdlog::info("FocusCapture: window came to the front with the cursor on its frame, mouse left free");
            }
            else
            {
                (*reinterpret_cast<SetMouseCaptureFn**>(viewport))[SetMouseCaptureSlot](viewport, 1, 1, 1);
                spdlog::info("FocusCapture: window came to the front, mouse captured");
            }
        }

        bWasForeground = bForeground;

        Tick(self, deltaSeconds);
    }
}

FEATURE(PreInit, FocusCapture)
{
    if (!bFocusCapture)
        return;

    auto tick           = hook::pattern("83 EC 1C 53 55 56 8B F1 8A 86 CC 01 00 00");
    auto engineCtor     = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? E8 ? ? ? ? 83 A6 CC 01 00 00 8F 8B 0D ? ? ? ? 8B 01 68 ? ? ? ? 6A 04 FF 10 85 C0 74 0A");
    auto viewportCtor   = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 46 2C ? ? ? ? 89 9E F4 01 00 00 88 9E 84 02 00 00");
    auto activateHide   = hook::pattern("6A 00 FF D7 85 C0 7D F8 E9 ? ? ? ? 8B 84 24 A8 03 00 00 0F B7 F8");
    if (tick.size() != 1 || engineCtor.size() != 1 || viewportCtor.size() != 1 || activateHide.size() != 1)
    {
        spdlog::error("FocusCapture: pattern not found, not installed");
        return;
    }

    auto tickSlot = *engineCtor.get_first<uintptr_t*>(2) + TickSlot;
    if (*tickSlot != reinterpret_cast<uintptr_t>(tick.get_first(0)))
    {
        spdlog::error("FocusCapture: Tick slot {:08X} not as expected, not installed", reinterpret_cast<uintptr_t>(tickSlot));
        return;
    }

    g_viewportVtable   = *viewportCtor.get_first<uintptr_t>(2);
    g_activateHideDone = reinterpret_cast<uintptr_t>(activateHide.get_first(8));
    g_activateHide = safetyhook::create_mid(activateHide.get_first(0), ActivateHide_Hook);

    Tick = reinterpret_cast<TickFn>(*tickSlot);
    injector::WriteMemory<uintptr_t>(tickSlot, reinterpret_cast<uintptr_t>(&Tick_Hook), true);
    spdlog::info("FocusCapture: a window brought to the front captures the mouse as a click would");
}

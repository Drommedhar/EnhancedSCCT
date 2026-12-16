#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "raw_input.hpp"

#include <hidusage.h>

static constexpr bool bRawInput = true;

static Config::Float fLookSensitivity("Input", "LookSensitivity", 1.0f);

namespace
{
    constexpr size_t    UpdateInputSlot     = 43;   // UWindowsViewport
    constexpr size_t    CauseInputEventSlot = 30;

    constexpr ptrdiff_t Viewport_Window      = 0x1F0;   // WWindow*
    constexpr ptrdiff_t Viewport_BlitFlags   = 0x204;
    constexpr ptrdiff_t Viewport_UseDIMouse  = 0x214;
    constexpr ptrdiff_t Viewport_SavedCursor = 0x218;   // POINT, X = -1 when not captured
    constexpr ptrdiff_t Window_hWnd          = 0x4;
    constexpr uint32_t  BLIT_Fullscreen      = 0x1;

    constexpr int IK_MouseX         = 0xE4;
    constexpr int IK_MouseY         = 0xE5;
    constexpr int IK_MouseW         = 0xE7;
    constexpr int IK_MouseWheelUp   = 0xEC;
    constexpr int IK_MouseWheelDown = 0xED;

    constexpr int IST_Press   = 1;
    constexpr int IST_Release = 3;
    constexpr int IST_Axis    = 4;

    // The IK codes are the window proc's own, which are also the buttons' VKs
    constexpr struct { USHORT Down, Up; int Key; } MouseButtons[] =
    {
        { RI_MOUSE_LEFT_BUTTON_DOWN,   RI_MOUSE_LEFT_BUTTON_UP,   VK_LBUTTON  },
        { RI_MOUSE_RIGHT_BUTTON_DOWN,  RI_MOUSE_RIGHT_BUTTON_UP,  VK_RBUTTON  },
        { RI_MOUSE_MIDDLE_BUTTON_DOWN, RI_MOUSE_MIDDLE_BUTTON_UP, VK_MBUTTON  },
        { RI_MOUSE_BUTTON_4_DOWN,      RI_MOUSE_BUTTON_4_UP,      VK_XBUTTON1 },
        { RI_MOUSE_BUTTON_5_DOWN,      RI_MOUSE_BUTTON_5_UP,      VK_XBUTTON2 },
    };

    using UpdateInputFn     = void(__thiscall*)(void* viewport, int reset);
    using CauseInputEventFn = int(__thiscall*)(void* viewport, int key, int action, float delta);

    UpdateInputFn UpdateInput = nullptr;

    WNDPROC gameWndProc = nullptr;
    HWND    hGameWindow = nullptr;
    void*   gViewport   = nullptr;

    bool    bLegacyOff = false;
    int32_t deltaX     = 0;
    int32_t deltaY     = 0;

    // An overlay's hold on the game's input and its tap on the window's messages (raw_input.hpp)
    bool          bHeld    = false;
    GameInput::Tap inputTap = nullptr;
    GameInput::Tap uiTap = nullptr;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    void CauseInputEvent(void* viewport, int key, int action, float delta)
    {
        (*reinterpret_cast<CauseInputEventFn**>(viewport))[CauseInputEventSlot](viewport, key, action, delta);
    }

    // Keep side-button VK state in sync because legacy mouse messages are disabled
    void SetButtonState(int vk, bool bDown)
    {
        BYTE keys[256];
        if (GetKeyboardState(keys))
        {
            keys[vk] = bDown ? 0x80 : 0;
            SetKeyboardState(keys);
        }
    }

    void RegisterRawInput(HWND hWnd, bool bNoLegacy)
    {
        RAWINPUTDEVICE rid{};
        rid.usUsagePage = HID_USAGE_PAGE_GENERIC;
        rid.usUsage     = HID_USAGE_GENERIC_MOUSE;
        rid.dwFlags     = RIDEV_INPUTSINK | (bNoLegacy ? RIDEV_NOLEGACY : 0);
        rid.hwndTarget  = hWnd;

        if (!RegisterRawInputDevices(&rid, 1, sizeof(rid)))
            spdlog::error("RawInput: RegisterRawInputDevices failed, GetLastError {}", GetLastError());
    }

    void SetRawMode(bool bRaw)
    {
        bLegacyOff = bRaw;
        deltaX = deltaY = 0;
        RegisterRawInput(hGameWindow, bRaw);
        spdlog::info("RawInput: {}", bRaw ? "raw mouse on, legacy messages off" : "raw mouse off, the game's own mouse path");
    }

    LRESULT CALLBACK RawInputWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (uiTap && msg != WM_DESTROY && uiTap(hWnd, msg, wParam, lParam))
            return 0;
        if (inputTap && msg != WM_DESTROY && inputTap(hWnd, msg, wParam, lParam))
            return 0;

        // RIM_INPUTSINK is input that went to another window, before the next frame turns raw mode off
        if (msg == WM_INPUT && GET_RAWINPUT_CODE_WPARAM(wParam) == RIM_INPUT && bLegacyOff && gViewport)
        {
            RAWINPUT raw{};
            UINT size = sizeof(raw);

            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
                raw.header.dwType == RIM_TYPEMOUSE)
            {
                if (!(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
                {
                    deltaX += raw.data.mouse.lLastX;
                    deltaY += raw.data.mouse.lLastY;
                }

                auto flags = raw.data.mouse.usButtonFlags;

                for (auto& button : MouseButtons)
                {
                    if (flags & (button.Down | button.Up))
                    {
                        bool bDown = (flags & button.Down) != 0;
                        CauseInputEvent(gViewport, button.Key, bDown ? IST_Press : IST_Release, 1.0f);
                        SetButtonState(button.Key, bDown);
                    }
                }

                auto wheel = static_cast<SHORT>(raw.data.mouse.usButtonData);
                if ((flags & RI_MOUSE_WHEEL) && wheel)
                {
                    int key = wheel > 0 ? IK_MouseWheelUp : IK_MouseWheelDown;
                    CauseInputEvent(gViewport, IK_MouseW, IST_Axis, static_cast<float>(wheel));
                    CauseInputEvent(gViewport, key, IST_Press, 1.0f);
                    CauseInputEvent(gViewport, key, IST_Release, 1.0f);
                }
            }
        }
        // A system menu runs its own modal loop, so UpdateInput cannot hand the mouse back to it
        else if (msg == WM_ENTERMENULOOP && bLegacyOff)
        {
            SetRawMode(false);
        }
        else if (msg == WM_DESTROY && hWnd == hGameWindow)
        {
            bLegacyOff  = false;
            hGameWindow = nullptr;
            gViewport   = nullptr;
        }

        return CallWindowProcW(gameWndProc, hWnd, msg, wParam, lParam);
    }

    void Attach(HWND hWnd)
    {
        hGameWindow = hWnd;
        gameWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(hWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(RawInputWndProc)));

        bLegacyOff = false;
        RegisterRawInput(hWnd, false);
        spdlog::info("RawInput: attached to hwnd {:#x}", reinterpret_cast<uintptr_t>(hWnd));
    }

    void __fastcall UpdateInput_Hook(void* self, void* edx, int reset)
    {
        auto window = At<uint8_t*>(self, Viewport_Window);
        auto hWnd   = window ? *reinterpret_cast<HWND*>(window + Window_hWnd) : nullptr;

        if (scct::GIsEditor || !hWnd)
            return UpdateInput(self, reset);

        // With UseDIMouse the window proc ignores the mouse and DirectInput reads it every frame, so
        // raw input would duplicate movement
        if (At<int32_t>(self, Viewport_UseDIMouse))
        {
            static bool bLogged = false;
            if (!bLogged)
                spdlog::info("RawInput: UseDIMouse is True, leaving the mouse to DirectInput");
            bLogged = true;
            return UpdateInput(self, reset);
        }

        gViewport = self;

        if (hWnd != hGameWindow)
            Attach(hWnd);

        // An overlay has the input: the mouse goes back to its legacy messages (the overlay reads those through its tap)
        // and the game reads nothing this frame
        if (bHeld)
        {
            if (bLegacyOff)
                SetRawMode(false);
            return;
        }

        // The stock arm's own test for whether moves are look input or cursor position
        bool bCaptured = (At<uint32_t>(self, Viewport_BlitFlags) & BLIT_Fullscreen) || At<int32_t>(self, Viewport_SavedCursor) != -1;
        bool bRaw      = bCaptured && GetForegroundWindow() == hWnd;

        if (bRaw != bLegacyOff)
            SetRawMode(bRaw);

        UpdateInput(self, reset);

        if (!bLegacyOff)
            return;

        // Keep the cursor centered on the game's monitor
        RECT client{};
        GetClientRect(hWnd, &client);
        POINT centre{ (client.left + client.right) / 2, (client.top + client.bottom) / 2 };
        ClientToScreen(hWnd, &centre);
        SetCursorPos(centre.x, centre.y);

        if (!reset)
        {
            float sensitivity = fLookSensitivity;

            // Match the game's mouse-axis direction
            if (deltaX)
                CauseInputEvent(self, IK_MouseX, IST_Axis, static_cast<float>(deltaX) * sensitivity);

            if (deltaY)
                CauseInputEvent(self, IK_MouseY, IST_Axis, static_cast<float>(deltaY) * sensitivity);
        }

        deltaX = deltaY = 0;
    }
}

void GameInput::Hold(bool hold)
{
    bHeld = hold;
}

bool GameInput::Held()
{
    return bHeld;
}

void GameInput::SetTap(Tap tap)
{
    inputTap = tap;
}

void GameInput::SetUiTap(Tap tap)
{
    uiTap = tap;
}

HWND GameInput::Window()
{
    return hGameWindow;
}

FEATURE(PreInit, RawInput)
{
    if (!bRawInput)
        return;

    auto viewportCtor    = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 46 2C ? ? ? ? 89 9E F4 01 00 00 88 9E 84 02 00 00");
    auto updateInput     = hook::pattern("55 8B EC 83 E4 F8 81 EC 44 02 00 00 A1 ? ? ? ? 53 56 8B F1 89 84 24 48 02 00 00");
    auto causeInputEvent = hook::pattern("56 8B F1 8B 46 18 8B 48 28 8B 81 A8 00 00 00 85 C0 74 0A");
    if (viewportCtor.size() != 1 || updateInput.size() != 1 || causeInputEvent.size() != 1)
    {
        spdlog::error("RawInput: pattern not found, raw input not installed");
        return;
    }

    auto vtable = *viewportCtor.get_first<uintptr_t*>(2);
    if (vtable[UpdateInputSlot] != reinterpret_cast<uintptr_t>(updateInput.get_first(0)) ||
        vtable[CauseInputEventSlot] != reinterpret_cast<uintptr_t>(causeInputEvent.get_first(0)))
    {
        spdlog::error("RawInput: unexpected viewport vtable {:08X}, raw input not installed", reinterpret_cast<uintptr_t>(vtable));
        return;
    }

    UpdateInput = reinterpret_cast<UpdateInputFn>(vtable[UpdateInputSlot]);
    injector::WriteMemory<uintptr_t>(vtable + UpdateInputSlot, reinterpret_cast<uintptr_t>(&UpdateInput_Hook), true);
    spdlog::info("RawInput: mouse look taken from raw input while captured, one delta per frame, x{}",
        static_cast<float>(fLookSensitivity));
}

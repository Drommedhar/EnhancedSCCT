#include "stdafx.h"
#include "feature.hpp"
#include "sdl_controller.hpp"
#include "video_skip.hpp"
#include <mutex>

// Game-flow videos only poll the keyboard for skips, so A or Start held during the video and then released is
// added to the skip test. The Movies page handles pad input like the Xbox version: A or Start skips the teaser,
// B or Back closes the credits.

constexpr bool bVideoSkip = true;

namespace
{
    constexpr size_t    Flow_Viewport  = 18;     // vtable slot, 10A75638 CALL [EAX+48]
    constexpr ptrdiff_t Movies_Teaser  = 0x64;   // 0 = the credits
    constexpr ptrdiff_t Movies_Playing = 0x68;   // BYTE

    constexpr int IK_Joy1 = 0xC8;   // A
    constexpr int IK_Joy2 = 0xC9;   // B
    constexpr int IK_Joy7 = 0xCE;   // Start
    constexpr int IK_Joy8 = 0xCF;   // Back

    struct MenuKey { int code; uint16_t key; };

    SafetyHookInline g_playVideo{};
    SafetyHookInline g_skipTest{};
    SafetyHookInline g_moviesKey{};

    // The last game-flow video, so the briefing knows the map's intro was already shown full screen
    std::mutex s_lastLock;
    std::wstring s_last;
    ULONGLONG s_lastAt = 0;

    bool s_sawUp = false;
    bool s_armed = false;
//    bool s_mouseSawUp = false;
//    bool s_mouseArmed = false;

    int __fastcall PlayVideo_Hook(void* self, void* edx, const wchar_t* file, int skippable,
                                  int a3, int a4, int a5, int a6)
    {
        s_sawUp = false;
        s_armed = false;
        if (file)
        {
            std::lock_guard lock(s_lastLock);
            s_last = file;
            s_lastAt = GetTickCount64();
            std::string name;
            for (wchar_t c : s_last) name += char(c < 128 ? c : '?');
            spdlog::info("VideoSkip: playing {}", name);
        }
//        s_mouseSawUp = false;
//        s_mouseArmed = false;

        return g_playVideo.fastcall<int>(self, edx, file, skippable, a3, a4, a5, a6);
    }

    bool PadSkipReleased(void* viewport)
    {
        if (SDLController_SkipButtonDown(viewport))
        {
            if (s_sawUp)
                s_armed = true;
            return false;
        }

        s_sawUp = true;
        if (!s_armed)
            return false;

        s_armed = false;
        return true;
    }

//    // The video loop processes no window messages, so only the async state follows the button
//    bool MouseSkipReleased()
//    {
//        HWND foreground = GetForegroundWindow();
//        DWORD pid = 0;
//        bool focused = foreground && GetWindowThreadProcessId(foreground, &pid) && pid == GetCurrentProcessId();

//        bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
//        if (focused && down)
//        {
//            if (s_mouseSawUp && !s_mouseArmed)
//                spdlog::info("VideoSkip: mouse button down during the video");
//            if (s_mouseSawUp)
//                s_mouseArmed = true;
//            return false;
//        }

//        s_mouseSawUp = true;
//        if (!s_mouseArmed)
//            return false;

//        s_mouseArmed = false;
//        return true;
//    }

//    // The loop never reads the window's messages, so every click made during the video is still queued and would
//    // reach the menu once it ends. WM_INPUT is passed to DefWindowProc so the system frees its data.
//    void DropQueuedMouseInput()
//    {
//        MSG msg;
//        while (PeekMessageW(&msg, nullptr, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE))
//            ;
//        while (PeekMessageW(&msg, nullptr, WM_INPUT, WM_INPUT, PM_REMOVE))
//            DefWindowProcW(msg.hwnd, msg.message, msg.wParam, msg.lParam);
//    }

    int __fastcall SkipTest_Hook(void* self)
    {
        if (g_skipTest.fastcall<int>(self))
            return 1;

        // The skip test's own first call: slot 18 hands back the viewport it then polls the keys on
        using ViewportFn = void*(__thiscall*)(void* self);
        auto viewport = (*reinterpret_cast<ViewportFn**>(self))[Flow_Viewport](self);

        bool pad   = PadSkipReleased(viewport);
//        bool mouse = MouseSkipReleased();
//        if (mouse)
//            DropQueuedMouseInput();
//        return pad || mouse ? 1 : 0;
        return pad ? 1 : 0;
    }

    char __fastcall MoviesKey_Hook(void* self, void* edx, void* context, MenuKey* key)
    {
        auto page = static_cast<uint8_t*>(self);
        if (!key || !page[Movies_Playing])
            return g_moviesKey.fastcall<char>(self, edx, context, key);

        bool accept = key->key == IK_Joy1 || key->key == IK_Joy7;
        bool back   = key->key == IK_Joy2 || key->key == IK_Joy8;
        if (!accept && !back)
            return g_moviesKey.fastcall<char>(self, edx, context, key);

        bool credits = *reinterpret_cast<int*>(page + Movies_Teaser) == 0;
        bool close   = credits ? back : accept;

        int code = key->code;
        key->code = close ? VK_RETURN : 0;
        char handled = g_moviesKey.fastcall<char>(self, edx, context, key);
        key->code = code;
        return handled;
    }
}

bool VideoSkip_IntroShown(const std::string& map)
{
    std::lock_guard lock(s_lastLock);
    if (s_last.empty() || GetTickCount64() - s_lastAt > 10 * 60 * 1000) return false;
    std::string file;
    for (wchar_t c : s_last) file += char(c < 128 ? c : '?');
    auto lower = [](std::string text)
    {
        for (auto& c : text) c = char(std::tolower(static_cast<unsigned char>(c)));
        return text;
    };
    if (lower(file).find(lower(map) + "_intro") == std::string::npos) return false;
    s_last.clear();
    return true;
}

FEATURE(PreInit, VideoSkip)
{
    if (!bVideoSkip)
        return;

    auto playVideo = hook::pattern("83 EC 10 53 55 56 8B F1 8B 86 D8 00 00 00");
    auto skipTest  = hook::pattern("56 57 8B F9 8B 07 33 F6 FF 50 48 85 C0");
    auto moviesKey = hook::pattern("53 56 8B F1 8A 46 68 32 DB 84 C0 74 24");
    if (playVideo.size() != 1 || skipTest.size() != 1 || moviesKey.size() != 1)
    {
        spdlog::error("VideoSkip: pattern not found, videos not skippable from the pad");
        return;
    }

    g_playVideo = safetyhook::create_inline(playVideo.get_first(0), reinterpret_cast<void*>(PlayVideo_Hook));
    g_skipTest  = safetyhook::create_inline(skipTest.get_first(0),  reinterpret_cast<void*>(SkipTest_Hook));
    g_moviesKey = safetyhook::create_inline(moviesKey.get_first(0), reinterpret_cast<void*>(MoviesKey_Hook));
    spdlog::info("VideoSkip: hooks at {:08X} / {:08X} / {:08X} {}", reinterpret_cast<uintptr_t>(playVideo.get_first(0)),
        reinterpret_cast<uintptr_t>(skipTest.get_first(0)), reinterpret_cast<uintptr_t>(moviesKey.get_first(0)),
        g_playVideo && g_skipTest && g_moviesKey ? "installed" : "FAILED");
}

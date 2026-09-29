#include "stdafx.h"
#include "feature.hpp"

// In exclusive fullscreen, WM_SIZE passes the client size to SetRes instead of the display mode.
// This can leave the HDR and glow targets smaller than the back buffer until the next device rebuild.
// The display mode determines the correct size, so the call is skipped.
constexpr bool bFullscreenResize = true;

namespace
{
    constexpr ptrdiff_t Viewport_BlitFlags = 0x204;     // bit 0 = fullscreen, what IsFullscreen() returns

    SafetyHookMid g_sizeSetRes{};
    uintptr_t g_sizeSetResDone = 0;

    // ESI is the viewport throughout the window proc
    void SizeSetRes_Hook(SafetyHookContext& ctx)
    {
        if (*reinterpret_cast<const uint8_t*>(ctx.esi + Viewport_BlitFlags) & 1)
            ctx.eip = g_sizeSetResDone;
    }
}

FEATURE(PreInit, FullscreenResize)
{
    if (!bFullscreenResize)
        return;

    auto pattern = hook::pattern("8B 4E 60 8B 29 8B 16 8B CE 6A 00 FF 92 90 00 00 00 8B 4E 60 50 53 57 56 FF 55 68 8B 06"); // 10CC3AE0
    if (pattern.size() != 1)
    {
        spdlog::error("FullscreenResize: pattern not found, not installed");
        return;
    }

    g_sizeSetResDone = reinterpret_cast<uintptr_t>(pattern.get_first(0x1B));
    g_sizeSetRes = safetyhook::create_mid(pattern.get_first(0), SizeSetRes_Hook);
    spdlog::info("FullscreenResize: WM_SIZE no longer calls SetRes in fullscreen");
}

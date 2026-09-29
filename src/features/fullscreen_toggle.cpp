#include "stdafx.h"
#include "feature.hpp"

namespace
{
    constexpr bool RestoreToggle = true;

    void PutRel32(uint8_t* into, uintptr_t site, uintptr_t target)
    {
        auto rel = static_cast<uint32_t>(target - (site + 5));

        for (int i = 0; i < 4; ++i)
            into[i] = static_cast<uint8_t>(rel >> (i * 8));
    }

    bool WriteCode(uintptr_t at, const uint8_t* bytes, size_t count)
    {
        auto target = reinterpret_cast<void*>(at);

        DWORD previous = 0;
        if (!VirtualProtect(target, count, PAGE_EXECUTE_READWRITE, &previous))
            return false;

        for (size_t i = 0; i < count; ++i)
            reinterpret_cast<uint8_t*>(at)[i] = bytes[i];

        VirtualProtect(target, count, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), target, count);
        return true;
    }
}

FEATURE(PreInit, FullscreenToggle)
{
    if (!RestoreToggle)
        return;

    // Alt+Enter's ToggleFullscreen call was replaced by a one-way SetRes into fullscreen.
    // ToggleFullscreen is still compiled in, so the call is pointed back at it.
    // The whole block, not just the call, is needed because the JMP target is the end of this layout.
    auto altEnter = hook::pattern("8B 16 8B CE FF 92 90 00 00 00 85 C0 75 15 8B 55 5C 8B 4E 60 8B 01 6A 00 6A 01 52 8B 55 58 52 56 FF 50 68");
    auto toggle   = hook::pattern("56 8B F1 8B 46 18 8B 48 28 8B 81 A8 00 00 00 85 C0 75 7D");
    if (altEnter.size() != 1 || toggle.size() != 1)
    {
        spdlog::error("FullscreenToggle: pattern not found, not installed");
        return;
    }

    auto isFullscreenCall = reinterpret_cast<uintptr_t>(altEnter.get_first(4));
    auto oneWayBlock      = isFullscreenCall + 5;
    auto afterAltEnter    = reinterpret_cast<uintptr_t>(altEnter.get_first(0x23));
    auto toggleFullscreen = reinterpret_cast<uintptr_t>(toggle.get_first(0));

    uint8_t patch[10];
    patch[0] = 0xE8;
    PutRel32(patch + 1, isFullscreenCall, toggleFullscreen);
    patch[5] = 0xE9;
    PutRel32(patch + 6, oneWayBlock, afterAltEnter);

    if (!WriteCode(isFullscreenCall, patch, sizeof(patch)))
    {
        spdlog::error("FullscreenToggle: could not write {:08X}, not installed", isFullscreenCall);
        return;
    }

    spdlog::info("FullscreenToggle: alt+enter toggles instead of forcing fullscreen");
}

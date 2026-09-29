#include "stdafx.h"
#include "feature.hpp"

// A Running.ini left over from a run that did not exit cleanly makes the game delete
// SplinterCell3.ini before appInit, resetting every setting. The jump is made unconditional.

constexpr bool bDisableSafeMode = true;

namespace
{
    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    bool WriteByte(uintptr_t at, uint8_t value)
    {
        auto target = reinterpret_cast<void*>(at);

        DWORD previous = 0;
        if (!VirtualProtect(target, 1, PAGE_EXECUTE_READWRITE, &previous))
            return false;

        *reinterpret_cast<uint8_t*>(at) = value;

        VirtualProtect(target, 1, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), target, 1);
        return true;
    }
}

FEATURE(PreInit, SafeMode)
{
    if (!bDisableSafeMode)
        return;

    auto pattern = hook::pattern("FF 50 4C 85 C0 74 58 66 89 BC 24 18 02 00 00"); // 1090162A
    if (pattern.size() != 1)
    {
        spdlog::error("SafeMode: pattern not found, not disabled");
        return;
    }

    // The jump's target is just past the delete call
    auto keepIniJump = reinterpret_cast<uintptr_t>(pattern.get_first(5));
    auto deleteIni   = keepIniJump + 2 + 0x58 - 3;
    if (!BytesAre(deleteIni, { 0xFF, 0x52, 0x14 }))
    {
        spdlog::error("SafeMode: unexpected bytes at {:08X}, not disabled", deleteIni);
        return;
    }

    if (!WriteByte(keepIniJump, 0xEB))
    {
        spdlog::error("SafeMode: could not write {:08X}", keepIniJump);
        return;
    }

    spdlog::info("SafeMode: SplinterCell3.ini is no longer deleted after an unclean exit");
}

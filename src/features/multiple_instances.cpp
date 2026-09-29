#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"

static Config::Value bAllowMultipleInstances("Debug", "AllowMultipleInstances", false);

namespace
{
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

FEATURE(PreInit, AllowMultipleInstances)
{
    if (!bAllowMultipleInstances)
        return;

    // InitEngine exits when its mutex already exists. Only that check is patched.
    auto pattern = hook::pattern("FF 15 ? ? ? ? 2D B7 00 00 00 F7 D8 1B C0 40 89 85 C4 FD FF FF 74 37"); // 10921820
    if (pattern.size() != 1)
    {
        spdlog::error("AllowMultipleInstances: pattern not found, not installed");
        return;
    }

    auto guardJump = reinterpret_cast<uintptr_t>(pattern.get_first(22));
    if (!WriteByte(guardJump, 0xEB))
    {
        spdlog::error("AllowMultipleInstances: could not write {:08X}, not installed", guardJump);
        return;
    }

    spdlog::info("AllowMultipleInstances: single instance check disabled");
}

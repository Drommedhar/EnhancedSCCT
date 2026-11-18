#include "stdafx.h"
#include "feature.hpp"
#include "version.h"

// Every session description carries a version number, made from the exe's version string ("1.05" -> 105).
// The LAN server list grays out and refuses to join games with a different number. Enhanced reads
// NET_VERSION in place of that string to prevent incompatible versions from joining each other's games.

constexpr bool bNetVersion = true;

namespace
{
    const std::wstring g_netVersion = std::to_wstring(NET_VERSION);
}

FEATURE(PreInit, NetVersion)
{
    if (!bNetVersion || NET_VERSION == 0)
        return;

    auto pattern = hook::pattern("8B 0D ? ? ? ? 66 8B 01 33 D2 32 DB 66 3B C5 74 2E 90 66 3D 2E 00");
    if (pattern.size() != 1)
    {
        spdlog::error("NetVersion: pattern not found, not installed");
        return;
    }

    const auto at = reinterpret_cast<uintptr_t>(pattern.get_first(0));
    injector::WriteMemory<uint8_t>(at, 0xB9, true);
    injector::WriteMemory<uint32_t>(at + 1, reinterpret_cast<uint32_t>(g_netVersion.c_str()), true);
    injector::WriteMemory<uint8_t>(at + 5, 0x90, true);

    spdlog::info("NetVersion: co-op version {}", NET_VERSION);
}

#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"

// The session binds the port a static initializer set to 9103 before WinMain, so it is overwritten
// after appInit. Joiners take the port from the LAN answer, so only the host needs the setting.

static Config::Value iGamePort("Coop", "GamePort", 9103);

namespace
{
    constexpr uint16_t  StockPort = 9103;
}

FEATURE(PostInit, GamePort)
{
    const int32_t port = iGamePort;
    if (port == StockPort)
        return;

    if (port < 1 || port > 65535)
    {
        spdlog::error("GamePort: {} is not a port, the game keeps {}", port, StockPort);
        return;
    }

    auto initializer = hook::pattern("B8 8F 23 00 00 68 ? ? ? ? B9 ? ? ? ? C7 05 ? ? ? ? ? ? ? ? 66 A3 ? ? ? ? 66 A3 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00");
    if (initializer.size() != 1)
    {
        spdlog::error("GamePort: pattern not found, not changed");
        return;
    }

    auto& copy    = **initializer.get_first<uint16_t*>(27);
    auto& current = **initializer.get_first<uint16_t*>(33);
    if (current != StockPort || copy != StockPort)
    {
        spdlog::error("GamePort: values {} / {} at {:08X}, not changed", current, copy, reinterpret_cast<uintptr_t>(&current));
        return;
    }

    current = static_cast<uint16_t>(port);
    copy = static_cast<uint16_t>(port);
    spdlog::info("GamePort: hosted sessions listen on UDP {} (was {})", port, StockPort);
}

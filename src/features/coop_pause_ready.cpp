#include "stdafx.h"
#include "feature.hpp"

// Both co-op players start a pause ready, so the host can resume at once. Choosing a menu item still unreadies.
constexpr bool bCoopPauseReady = true;

FEATURE(PreInit, CoopPauseReady)
{
    if (!bCoopPauseReady)
        return;

    auto pattern = hook::pattern("33 C9 3B C3 0F 94 C1 51 E8 ? ? ? ? 8B 54 24 3C 52 E8 ? ? ? ? 8B 44 24 40 83 C4 08 3B C3");
    if (pattern.size() != 1)
    {
        spdlog::error("CoopPauseReady: pattern not found, not installed");
        return;
    }

    const uint8_t ready[] = { 0xB9, 0x01, 0x00, 0x00, 0x00, 0x66, 0x90 };
    injector::WriteMemoryRaw(pattern.get_first(0), const_cast<uint8_t*>(ready), sizeof(ready), true);
    spdlog::info("CoopPauseReady: both players start a co-op pause ready");
}

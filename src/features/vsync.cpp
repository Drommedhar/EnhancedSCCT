#include "stdafx.h"
#include "feature.hpp"

// SetRes always syncs windowed and syncs fullscreen from two flags still up in the menus where the device
// is built, so the Vertical Sync setting was lost. Those branches are removed, leaving the interval to
// UseVSync alone. The menus' frame rate is then held by FPSLimit.

constexpr bool bVSyncSetting = true;

namespace
{
    constexpr ptrdiff_t RenDev_UseVSync = 0x40C0;

    SafetyHookMid g_storeInterval{};

    void StoreInterval_Hook(SafetyHookContext& ctx)
    {
        auto rendev = reinterpret_cast<uint8_t*>(ctx.esi);
        spdlog::info("VSync: present interval {} ({}, UseVSync {})",
            ctx.eax == 0x80000000u ? "IMMEDIATE" : ctx.eax == 1 ? "ONE" : std::to_string(ctx.eax),
            ctx.ebp ? "fullscreen" : "windowed", *reinterpret_cast<int32_t*>(rendev + RenDev_UseVSync));
    }
}

FEATURE(PreInit, VSync)
{
    if (!bVSyncSetting)
        return;

    auto tests         = hook::pattern("3B EB 89 86 2C 4D 00 00 74 23 39 9E C0 40 00 00 75 17 38 9E 4F 4D 00 00 75 0F 38 9E 38 4D 00 00 75 07 B8 00 00 00 80"); // 10CA3DB8
    auto storeInterval = hook::pattern("89 86 30 4D 00 00 8B 86 40 4D 00 00"); // 10CA3DF9
    if (tests.size() != 1 || storeInterval.size() != 1)
    {
        spdlog::error("VSync: pattern not found, the Vertical Sync setting left as default");
        return;
    }

    // The windowed, load screen and menu tests
    injector::MakeNOP(tests.get_first(0x08), 2, true);
    injector::MakeNOP(tests.get_first(0x18), 2, true);
    injector::MakeNOP(tests.get_first(0x20), 2, true);
    g_storeInterval = safetyhook::create_mid(storeInterval.get_first(0), StoreInterval_Hook);

    spdlog::info("VSync: the Vertical Sync setting alone decides, windowed and in the menus");
}

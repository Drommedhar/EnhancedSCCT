#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// A per-pixel flicker light picks a random intensity each time its render data is built. In co-op appFRand draws
// from Net-Z's synchronized generator, so a build that only one machine's renderer makes advances that machine's
// stream alone, every later draw differs, and Net-Z's simulation checksum ends the session. In a net session the
// value is instead hashed from the light's location and the level time, the same on both
// machines for the same frame, and it consumes nothing from the shared stream.

constexpr bool bCoopFlickerIntensity = true;

namespace
{
    constexpr ptrdiff_t Engine_bOnline      = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer = 0xA8;
    constexpr ptrdiff_t Actor_Level         = 0x78;
    constexpr ptrdiff_t Actor_Location      = 0xE8;
    constexpr ptrdiff_t Level_TimeSeconds   = 0x430;

    using Frand_t = float(__cdecl*)();

    SafetyHookMid   g_light{};
    Frand_t         g_appFrand = nullptr;
    const uint8_t*  g_current = nullptr;   // the light whose render data is being built

    bool IsNetSession()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        return engine && *reinterpret_cast<int*>(engine + Engine_bMultiplayer) && *reinterpret_cast<int*>(engine + Engine_bOnline);
    }

    template <typename T>
    T At(const uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(object + offset);
    }

    uint32_t Mix(uint32_t hash, uint32_t value)
    {
        hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
        hash ^= hash >> 16;
        hash *= 0x7FEB352D;
        hash ^= hash >> 15;
        hash *= 0x846CA68B;
        return hash ^ (hash >> 16);
    }

    // ECX is the light
    void RememberLight(SafetyHookContext& ctx)
    {
        g_current = reinterpret_cast<const uint8_t*>(ctx.ecx);
    }

    float __cdecl FlickerIntensity()
    {
        if (!IsNetSession() || !g_current)
            return g_appFrand();

        uint32_t hash = Mix(0, At<uint32_t>(At<const uint8_t*>(g_current, Actor_Level), Level_TimeSeconds));
        for (ptrdiff_t i = 0; i < 3; ++i)
            hash = Mix(hash, At<uint32_t>(g_current, Actor_Location + i * 4));
        return static_cast<float>(hash >> 8) * (1.0f / 16777216.0f);
    }
}

FEATURE(PreInit, CoopFlickerIntensity)
{
    if (!bCoopFlickerIntensity)
        return;

    auto flicker = hook::pattern("8A 81 FC 02 00 00 3C 02 74 04 3C 03 75 4C 80 B9 E4 02 00 00 02 75 43 DD D8 E8");
    if (flicker.size() != 1)
    {
        spdlog::error("CoopFlickerIntensity: pattern not found, not installed");
        return;
    }

    g_light = safetyhook::create_mid(flicker.get_first(), RememberLight);
    if (!g_light)
    {
        spdlog::error("CoopFlickerIntensity: hook FAILED");
        return;
    }

    g_appFrand = reinterpret_cast<Frand_t>(injector::GetBranchDestination(flicker.get_first(0x19)).as_int());
    injector::MakeCALL(flicker.get_first(0x19), reinterpret_cast<void*>(&FlickerIntensity), true);
    spdlog::info("CoopFlickerIntensity: in co-op, a flicker light's intensity is the same on both machines and no "
                 "longer draws from the synchronized random");
}

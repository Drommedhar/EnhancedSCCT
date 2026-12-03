#include "stdafx.h"
#include "feature.hpp"

// An AI pawn counts as having reached a move point once its position one frame ahead has passed it. At 30 fps that
// look-ahead catches the point before the pawn walks into whatever stands just past it. At high frame rates the pawn
// touches the obstacle first, stops, and with no velocity the test never passes again. Above 30 fps the look-ahead
// uses a 30 fps step.

constexpr bool bAIArrivalLookahead = true;

namespace
{
    constexpr float StepTime = 1.0f / 30.0f;

    constexpr ptrdiff_t Level_DeltaTime = 0x75C;   // m_dT

    SafetyHookMid g_arrival{};
    float g_stepTime = StepTime;

    // ecx is reloaded right after this load, so pointing it at our value changes only the frame time read here
    void Arrival(SafetyHookContext& ctx)
    {
        const float dt = *reinterpret_cast<float*>(ctx.ecx + Level_DeltaTime);
        if (dt >= StepTime)
            return;

        ctx.ecx = reinterpret_cast<uintptr_t>(&g_stepTime) - Level_DeltaTime;
    }
}

FEATURE(PreInit, AIArrivalLookahead)
{
    if (!bAIArrivalLookahead)
        return;

    auto arrival = hook::pattern("8B 44 24 1C 8B 4C 24 20 8B 54 24 24 89 4C 24 48 89 44 24 44 8B 44 24 34 8B 48 78 83 C4 0C D9 81 5C 07 00 00 B9 0C 00 00 00 D9 C0 BE ? ? ? ? D8 8B 00 01 00 00 8D 7C 24 74 D9 C1 F3 A5");
    if (arrival.size() != 1)
    {
        spdlog::error("AIArrivalLookahead: pattern not found, not installed");
        return;
    }

    g_arrival = safetyhook::create_mid(arrival.get_first(0x1E), Arrival);
    if (!g_arrival)
    {
        spdlog::error("AIArrivalLookahead: hook failed to install");
        return;
    }

    spdlog::info("AIArrivalLookahead: AI arrival checks look ahead by a 30 fps step");
}

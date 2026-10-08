#include "stdafx.h"
#include "feature.hpp"

#include <unordered_map>

// A mover takes one step along its path per frame and checks for overlaps at each step. With ME_ReturnWhenEncroach,
// it turns back when it hits another actor. Fast movers can skip actors at low frame rates but hit them at high frame
// rates, so they now step at a fixed 30 Hz. Short moves do not show the stepping.

constexpr bool bFastMoverTick = true;

namespace
{
    constexpr float StepTime  = 1.0f / 30.0f;
    constexpr float FastRate  = 5.0f;   // PhysRate (1 / MoveTime), moves of 0.2 s or less
    constexpr int   MaxSteps  = 8;      // a longer hitch drops the rest instead of bursting steps
    constexpr float ResumeGap = 1.0f;   // a mover unseen this long, or a new one at a reused address, starts over

    // AMover
    constexpr ptrdiff_t Actor_Level      = 0x78;
    constexpr ptrdiff_t Actor_Flags      = 0x2F;    // bit 0: bInterpolating
    constexpr ptrdiff_t Mover_PhysRate   = 0x418;

    constexpr ptrdiff_t Level_TimeSeconds = 0x430;

    struct Mover
    {
        float accumulator = 0.0f;
        float lastTime    = 0.0f;
    };

    SafetyHookInline g_physMovingBrush{};
    float g_lastTime = 0.0f;
    std::unordered_map<uint8_t*, Mover> g_movers;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    bool Interpolating(uint8_t* mover)
    {
        return (Field<uint8_t>(mover, Actor_Flags) & 1) != 0;
    }

    void __fastcall PhysMovingBrush_Hook(uint8_t* mover, void*, float deltaTime)
    {
        if (!Interpolating(mover) || Field<float>(mover, Mover_PhysRate) < FastRate)
        {
            g_movers.erase(mover);
            g_physMovingBrush.thiscall<void>(mover, deltaTime);
            return;
        }

        const float now = Field<float>(Field<uint8_t*>(mover, Actor_Level), Level_TimeSeconds);

        // A new level or a loaded save
        if (now < g_lastTime)
            g_movers.clear();
        g_lastTime = now;

        // A move starts with a step, as it does on its first frame at 30 fps
        auto [it, fresh] = g_movers.try_emplace(mover);
        Mover& state = it->second;
        if (fresh || now - state.lastTime > ResumeGap)
            state.accumulator = StepTime;
        else
            state.accumulator += std::max(deltaTime, 0.0f);
        state.lastTime = now;

        // Between steps the mover holds still and keeps its Velocity from the last one
        for (int steps = 0; state.accumulator >= StepTime && Interpolating(mover); ++steps)
        {
            if (steps == MaxSteps)
            {
                state.accumulator = 0.0f;
                break;
            }
            g_physMovingBrush.thiscall<void>(mover, StepTime);
            state.accumulator -= StepTime;
        }

        if (!Interpolating(mover))
            g_movers.erase(mover);
    }
}

FEATURE(PreInit, FastMoverTick)
{
    if (!bFastMoverTick)
        return;

    auto physMovingBrush = hook::pattern("81 EC AC 00 00 00 53 55 56 8B F1 8D 86 E8 00 00 00 8B 08 8B 50 04 8B 40 08 89 44 24 20 0F B6 86 B7 02 00 00"); // 10A7FB50
    if (physMovingBrush.size() != 1)
    {
        spdlog::error("FastMoverTick: pattern not found, not installed");
        return;
    }

    g_physMovingBrush = safetyhook::create_inline(physMovingBrush.get_first(0), PhysMovingBrush_Hook);
    if (!g_physMovingBrush)
    {
        spdlog::error("FastMoverTick: hook failed to install");
        return;
    }

    spdlog::info("FastMoverTick: movers with a move of 0.2 s or less step at 30 Hz");
}

#include "stdafx.h"
#include "feature.hpp"

#include <cmath>

// When an AI pawn moves toward the pawn it is avoiding, it stops for 0.5 seconds. The first check after a pawn starts
// moving happens after one frame of movement. At 30 fps that step is long enough to carry a pawn sideways past the
// other one. At high frame rates the step is almost nothing, so two pawns that set off side by side keep counting
// each other as ahead and stop again in an infinite loop. Above 30 fps the check now looks ahead by the rest of a 30 fps step.

constexpr bool bAIBumpWait = true;

namespace
{
    constexpr float StepTime = 1.0f / 30.0f;

    constexpr ptrdiff_t Actor_Level      = 0x78;
    constexpr ptrdiff_t Actor_Location   = 0xE8;
    constexpr ptrdiff_t Actor_Velocity   = 0x100;
    constexpr ptrdiff_t Pawn_GroundSpeed = 0x2E8;
    constexpr ptrdiff_t AIPawn_AI        = 0x161C;
    constexpr ptrdiff_t AI_AvoidActor    = 0x57C;   // LastAvoidObject
    constexpr ptrdiff_t Level_DeltaTime  = 0x75C;   // m_dT

    SafetyHookInline g_pawnBump{};

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Stock tests Velocity . (other - pawn) >= 0 and returns 0 without side effects when it fails
    bool AheadAfterStep(uint8_t* pawn)
    {
        uint8_t* ai = Field<uint8_t*>(pawn, AIPawn_AI);
        uint8_t* other = ai != nullptr ? Field<uint8_t*>(ai, AI_AvoidActor) : nullptr;
        uint8_t* level = Field<uint8_t*>(pawn, Actor_Level);
        if (other == nullptr || level == nullptr)
            return true;

        const float lead = StepTime - Field<float>(level, Level_DeltaTime);
        const float vx = Field<float>(pawn, Actor_Velocity);
        const float vy = Field<float>(pawn, Actor_Velocity + 4);
        const float speed = std::sqrt(vx * vx + vy * vy);
        if (lead <= 0.0f || speed == 0.0f)
            return true;

        const float dx = Field<float>(other, Actor_Location) - Field<float>(pawn, Actor_Location);
        const float dy = Field<float>(other, Actor_Location + 4) - Field<float>(pawn, Actor_Location + 4);
        return vx * dx + vy * dy >= speed * Field<float>(pawn, Pawn_GroundSpeed) * lead;
    }

    int __cdecl PawnBump_Hook(uint8_t* pawn, uintptr_t a2, uintptr_t a3, uintptr_t a4, uintptr_t a5, uintptr_t a6,
                              uintptr_t a7, uintptr_t a8, uintptr_t a9, uintptr_t a10, uintptr_t a11, uintptr_t a12)
    {
        if (a2 == 0 && pawn != nullptr && !AheadAfterStep(pawn))
            return 0;

        return g_pawnBump.ccall<int>(pawn, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
    }
}

FEATURE(PreInit, AIBumpWait)
{
    if (!bAIBumpWait)
        return;

    auto pawnBump = hook::pattern("55 8B EC 83 E4 F8 81 EC C4 00 00 00 F6 05 ? ? ? ? 01 53 56 57 75 20 8B 15 ? ? ? ? 6A 02 83 CA 01 68 ? ? ? ? B9 ? ? ? ? 89 15 ? ? ? ? E8 ? ? ? ? 8B 75 08 8B 86 1C 16 00 00 85 C0");
    if (pawnBump.size() != 1)
    {
        spdlog::error("AIBumpWait: pattern not found, not installed");
        return;
    }

    g_pawnBump = safetyhook::create_inline(pawnBump.get_first(0), PawnBump_Hook);
    if (!g_pawnBump)
    {
        spdlog::error("AIBumpWait: hook failed to install");
        return;
    }

    spdlog::info("AIBumpWait: AI bump checks look ahead to a 30 fps step");
}

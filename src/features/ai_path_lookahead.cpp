#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "ue_reflect.hpp"
#include <map>

// An AI pawn following a navmesh path steers at a point GroundSpeed * 1.5 * frame time ahead of it. At high frame rates
// that point is almost on top of the pawn, so a pawn pressed against another one keeps aiming into it instead of
// around it. Above 30 fps the distance is kept at its 30 fps length.

constexpr bool bAIPathLookahead = true;

namespace
{
    constexpr float StepTime = 1.0f / 30.0f;

    constexpr ptrdiff_t Actor_Level     = 0x78;
    constexpr ptrdiff_t Level_DeltaTime = 0x75C;   // m_dT

    SafetyHookMid g_lookahead{};

    // Debug.TraceAI (milliseconds, 0 off): which pawns followed a navmesh path since the last line and where they are.
    // Map tests (tools/mapedit) read it to check that the AI still patrols an edited map.
    Config::Value nTraceAI("Debug", "TraceAI", 0);

    void TraceAI(const void* controller)
    {
        static ULONGLONG last = 0;
        static std::map<const void*, unsigned> steps;
        steps[controller]++;
        const ULONGLONG now = GetTickCount64();
        if (now - last < static_cast<ULONGLONG>(static_cast<int32_t>(nTraceAI)) || !ue::Validate())
            return;
        last = now;
        static const ue::Property location = ue::FindProperty(ue::FindClass("Engine.Actor"), "Location", "StructProperty");
        static const ue::Property controlled = ue::FindProperty(ue::FindClass("Engine.Controller"), "Pawn", "ObjectProperty");
        struct Vector { float x, y, z; };
        for (const auto& [who, count] : steps)
        {
            // The steering hook receives the controller. Read its pawn for the map actor identity and position.
            const auto pawn = ue::Read<const void*>(ue::Reference(who).Open(), controlled);
            if (!pawn || !*pawn)
                continue;
            const auto ref = ue::Reference(*pawn);
            const auto at = ue::Read<Vector>(ref.Open(), location);
            if (at)
            {
                const char* name = scct::NameAnsi(ref.name);
                spdlog::info("TraceAI: pawn {} follows a path ({} steps) at {:.1f} {:.1f} {:.1f} actor={}",
                    ref.index, count, at->x, at->y, at->z, name ? name : "unknown");
            }
        }
        steps.clear();
    }

    void Lookahead(SafetyHookContext& ctx)
    {
        if (nTraceAI > 0)
            TraceAI(reinterpret_cast<const void*>(ctx.ebp));
        auto level = *reinterpret_cast<uint8_t**>(ctx.ebp + Actor_Level);
        if (level == nullptr)
            return;

        const float dt = *reinterpret_cast<float*>(level + Level_DeltaTime);
        if (dt > 0.0f && dt < StepTime)
            *reinterpret_cast<float*>(ctx.esp + 0x24) *= StepTime / dt;
    }
}

FEATURE(PreInit, AIPathLookahead)
{
    if (!bAIPathLookahead)
        return;

    auto lookahead = hook::pattern("8B 45 78 8B 8D 1C 04 00 00 D9 80 5C 07 00 00 D8 89 E8 02 00 00 8D 95 EC 09 00 00 8D 4B 3C 52 D8 0D ? ? ? ? D9 5C 24 28 E8 ? ? ? ? 3B C6 89 44 24 14 0F 84 ? ? ? ? 39 B5 7C 05 00 00 75 12 8B 44 24 24");
    if (lookahead.size() != 1)
    {
        spdlog::error("AIPathLookahead: pattern not found, not installed");
        return;
    }

    g_lookahead = safetyhook::create_mid(lookahead.get_first(0x2E), Lookahead);
    if (!g_lookahead)
    {
        spdlog::error("AIPathLookahead: hook failed to install");
        return;
    }

    spdlog::info("AIPathLookahead: AI path steering looks ahead by a 30 fps step");
}

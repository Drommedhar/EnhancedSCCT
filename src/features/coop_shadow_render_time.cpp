#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// Drawing an actor stamps its LastRenderTime, and gameplay code reads that stamp. An NPC with disabled AI that was
// drawn in the last second still ticks. Shadow-map passes draw actors from a spotlight's view, so in co-op one
// machine could count an NPC as seen through a light only it renders, tick him, and desync the session. In a net
// session only the camera's own drawing stamps LastRenderTime.

namespace
{
    constexpr ptrdiff_t Engine_bOnline      = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer = 0xA8;
    constexpr ptrdiff_t Actor_LastRenderTime = 0x50;

    SafetyHookInline g_shadowRender{};
    SafetyHookMid    g_stamp{};
    int              g_shadowDepth = 0;

    bool IsNetSession()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        return engine && *reinterpret_cast<int*>(engine + Engine_bMultiplayer) && *reinterpret_cast<int*>(engine + Engine_bOnline);
    }

    uintptr_t __cdecl ShadowRender(void* a, void* b, void* c, void* d, void* e)
    {
        ++g_shadowDepth;
        const auto result = g_shadowRender.ccall<uintptr_t>(a, b, c, d, e);
        --g_shadowDepth;
        return result;
    }

    // EAX is the actor and EDX the time about to be stored; storing its current value back leaves it unchanged
    void Stamp(SafetyHookContext& ctx)
    {
        if (g_shadowDepth > 0 && IsNetSession())
            ctx.edx = *reinterpret_cast<uint32_t*>(ctx.eax + Actor_LastRenderTime);
    }
}

FEATURE(PreInit, CoopShadowRenderTime)
{
    auto shadowRender = hook::pattern("81 EC 20 01 00 00 8B 84 24 24 01 00 00 8B 08 53 8B 58 04 55 8B AC 24 30 01 00 00 8B 45 00");
    auto stamp = hook::pattern("8B 06 8B 48 78 8B 91 30 04 00 00 89 50 50 8B 3E");
    if (shadowRender.size() != 1 || stamp.size() != 1)
    {
        spdlog::error("CoopShadowRenderTime: pattern not found (shadow render {}, stamp {}), not installed",
            shadowRender.size(), stamp.size());
        return;
    }

    g_shadowRender = safetyhook::create_inline(shadowRender.get_first(), ShadowRender);
    g_stamp = safetyhook::create_mid(stamp.get_first(0x0B), Stamp);
    if (!g_shadowRender || !g_stamp)
    {
        spdlog::error("CoopShadowRenderTime: hook FAILED");
        return;
    }
    spdlog::info("CoopShadowRenderTime: in co-op, shadow-map passes no longer count an actor as drawn");
}

#include "stdafx.h"
#include "feature.hpp"

// Prevents clients who don't have the session's map installed from readying up,
// which can cause the host to crash when launching.

namespace
{
    constexpr ptrdiff_t Session_LocalReady = 0x8F;

    using SetReady_t = void(__cdecl*)(bool ready, int send);
    using FindMap_t  = void*(__thiscall*)(void* registry, int32_t identity);

    SafetyHookMid g_refresh[2]{};
    SafetyHookMid g_readyClick{};
    SetReady_t    g_setReady = nullptr;
    FindMap_t     g_findMap = nullptr;
    void*         g_registry = nullptr;
    uint8_t**     g_session = nullptr;
    bool          g_missionKnown = true;

    void Refresh(SafetyHookContext& ctx)
    {
        g_missionKnown = g_findMap(g_registry, static_cast<int32_t>(ctx.eax)) != nullptr;
        auto session = *g_session;
        if (!g_missionKnown && session && session[Session_LocalReady])
        {
            g_setReady(false, 1);
            spdlog::info("CoopMissingMap: the session's map is not installed, not ready");
        }
    }

    // EDX is the new ready state about to be sent; [ESP+0x10] is the same value, read back for the button
    void ReadyClick(SafetyHookContext& ctx)
    {
        if (g_missionKnown || !(ctx.edx & 0xFF))
            return;
        ctx.edx = 0;
        *reinterpret_cast<uint8_t*>(ctx.esp + 0x10) = 0;
        spdlog::info("CoopMissingMap: ready refused, the session's map is not installed");
    }

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }
}

FEATURE(PreInit, CoopMissingMap)
{
    auto refresh = hook::pattern("8B 84 24 78 04 00 00 50 B9 ? ? ? ? E8 ? ? ? ? 85 C0 74 48 8D 4C 24 10 51 8B C8");
    auto readyClick = hook::pattern("38 5C 24 78 0F 94 C1 88 4C 24 10 8B 54 24 10 6A 01 52 E8");
    if (refresh.size() != 2 || readyClick.size() != 1)
    {
        spdlog::error("CoopMissingMap: pattern not found, not installed");
        return;
    }

    const auto setReady = injector::GetBranchDestination(readyClick.get_first(0x12)).as_int();
    if (!BytesAre(setReady, { 0x8B, 0x0D }) || !BytesAre(setReady + 0x0A, { 0x8A, 0x44, 0x24, 0x04, 0x88, 0x81, 0x8F, 0x00, 0x00, 0x00 }))
    {
        spdlog::error("CoopMissingMap: ready function not as expected, not installed");
        return;
    }
    g_setReady = reinterpret_cast<SetReady_t>(setReady);
    g_session  = *reinterpret_cast<uint8_t***>(setReady + 2);
    g_registry = *refresh.get(0).get<void*>(0x09);
    g_findMap  = reinterpret_cast<FindMap_t>(injector::GetBranchDestination(refresh.get(0).get<void>(0x0D)).as_int());

    int i = 0;
    refresh.for_each_result([&](hook::pattern_match match)
    {
        g_refresh[i++] = safetyhook::create_mid(match.get<void>(0x07), Refresh);
    });
    g_readyClick = safetyhook::create_mid(readyClick.get_first(0x0F), ReadyClick);
    if (!g_refresh[0] || !g_refresh[1] || !g_readyClick)
    {
        spdlog::error("CoopMissingMap: hook FAILED");
        return;
    }
    spdlog::info("CoopMissingMap: installed");
}

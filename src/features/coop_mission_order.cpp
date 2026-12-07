#include "stdafx.h"
#include "feature.hpp"
#include "custom_maps.hpp"

// The co-op mission list is generated when creating a profile in MapRotation.ini order.
// Sort by map name to restore story order, with custom maps at the bottom.

namespace
{
    constexpr ptrdiff_t Option_Maps     = 0x0C;   // TArray<int32_t> of identities
    constexpr ptrdiff_t Option_MapCount = 0x10;
    constexpr ptrdiff_t Map_Name        = 0x04;   // FString MapName

    using FindMap_t = uint8_t*(__thiscall*)(void* registry, int32_t identity);

    SafetyHookInline g_buildMaps{};
    FindMap_t        g_findMap = nullptr;
    void*            g_registry = nullptr;

    const wchar_t* MapName(int32_t identity)
    {
        auto map = g_findMap(g_registry, identity);
        auto name = map ? *reinterpret_cast<const wchar_t**>(map + Map_Name) : nullptr;
        return name ? name : L"";
    }

    void __fastcall BuildMaps_Hook(uint8_t* option, void*, void* profile)
    {
        g_buildMaps.thiscall<void>(option, profile);

        auto maps = *reinterpret_cast<int32_t**>(option + Option_Maps);
        const int32_t count = *reinterpret_cast<int32_t*>(option + Option_MapCount);
        if (maps && count > 1)
            std::stable_sort(maps, maps + count, [](int32_t a, int32_t b)
            {
                const bool customA = CustomMaps_IsCustom(a), customB = CustomMaps_IsCustom(b);
                return customA != customB ? customB : _wcsicmp(MapName(a), MapName(b)) < 0;
            });
    }
}

FEATURE(PreInit, CoopMissionOrder)
{
    auto build    = hook::pattern("83 EC 10 53 55 56 57 8B F1 8B 56 0C 8D 6E 0C 33 FF 68 ? ? ? ? 89 7D 04 89 7D 08 8B 0D ? ? ? ? 8B 01 57 52 FF 50 04 89 45 00 39 7E 04");
    auto coopLoop = hook::pattern("8B 87 8C 00 00 00 33 DB 33 F6 3B C3 7E 3B 8B 87 88 00 00 00 8B 0C F0 51 B9 ? ? ? ? E8 ? ? ? ? 3B C3 74 18 39 58 38 74 13");
    if (build.size() != 1 || coopLoop.size() != 1)
    {
        spdlog::error("CoopMissionOrder: pattern not found, not installed");
        return;
    }

    g_registry = *coopLoop.get_first<void*>(0x19);
    g_findMap  = reinterpret_cast<FindMap_t>(injector::GetBranchDestination(coopLoop.get_first(0x1D)).as_int());

    g_buildMaps = safetyhook::create_inline(build.get_first(0), reinterpret_cast<void*>(BuildMaps_Hook));
    if (!g_buildMaps)
    {
        spdlog::error("CoopMissionOrder: mission list hook FAILED, not installed");
        return;
    }
    spdlog::info("CoopMissionOrder: mission list at {:08X}", reinterpret_cast<uintptr_t>(build.get_first(0)));
}

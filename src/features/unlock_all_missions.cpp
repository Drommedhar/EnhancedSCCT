#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "unlock_all_missions.hpp"
#include "custom_maps.hpp"

// Missions are stored in the profile with an unlocked flag, and Load Game > Missions lists only unlocked
// missions. Skipping the flag check exposes all missions. To avoid leaving gaps when the setting is disabled,
// playing a mission also unlocks every mission up to it, matching normal progression.

static Config::Value bUnlockAllMissions("General", "UnlockAllMissions", false);

namespace
{
    constexpr ptrdiff_t Handler_Menus        = 0x14;
    constexpr ptrdiff_t Menus_Profile        = 0x12C;
    constexpr ptrdiff_t Menus_ProfileName    = 0x130;
    constexpr ptrdiff_t Profile_Missions     = 0x7C;   // TArray<Mission>, story order
    constexpr ptrdiff_t Profile_MissionCount = 0x80;
    constexpr ptrdiff_t Map_Excluded         = 0x38;   // the list's own two map tests, kept as they are
    constexpr ptrdiff_t Map_Flags            = 0x7C;
    constexpr uint8_t   Map_FlagExcluded     = 0x10;

    struct Mission
    {
        int32_t map;
        int32_t unlocked;
    };
    static_assert(sizeof(Mission) == 8);

    using MapInfo_t     = uint8_t*(__thiscall*)(void* profile, int32_t index, bool coop);
    using SaveProfile_t = int32_t(__stdcall*)(void* name, void* profile);

    SafetyHookInline g_fillMissions{};
    MapInfo_t        g_mapInfo = nullptr;
    SaveProfile_t    g_saveProfile = nullptr;
    uint8_t*         g_unlockedTest = nullptr;   // the JZ that skips a locked mission

    void Apply(bool unlock)
    {
        if (g_unlockedTest)
            injector::WriteMemory<uint16_t>(g_unlockedTest, unlock ? 0x9090 : 0x5774, true);   // NOP NOP / JZ +0x57
    }

    bool Listed(uint8_t* profile, int32_t index)
    {
        auto map = g_mapInfo(profile, index, false);
        return map && *reinterpret_cast<int32_t*>(map + Map_Excluded) == 0 && !(map[Map_Flags] & Map_FlagExcluded);
    }

    void UnlockPreviousMissions(uint8_t* menus)
    {
        auto profile = *reinterpret_cast<uint8_t**>(menus + Menus_Profile);
        if (!profile)
            return;

        bool changed = CustomMaps_AddMissions(profile);
        auto missions = *reinterpret_cast<Mission**>(profile + Profile_Missions);
        const int32_t count = *reinterpret_cast<int32_t*>(profile + Profile_MissionCount);

        // Custom maps are listed unlocked and say nothing about profile progression
        int32_t furthest = -1;
        for (int32_t i = 0; i < count; ++i)
            if (missions[i].unlocked && Listed(profile, i) && !CustomMaps_IsCustom(missions[i].map))
                furthest = i;

        for (int32_t i = 0; i < furthest; ++i)
        {
            if (!missions[i].unlocked && Listed(profile, i))
            {
                missions[i].unlocked = 1;
                changed = true;
            }
        }

        if (changed)
            g_saveProfile(menus + Menus_ProfileName, profile);
    }

    void __fastcall FillMissions_Hook(uint8_t* handler, void*)
    {
        if (auto menus = *reinterpret_cast<uint8_t**>(handler + Handler_Menus))
            UnlockPreviousMissions(menus);

        g_fillMissions.thiscall<void>(handler);
    }
}

bool UnlockAllMissions_Enabled()
{
    return bUnlockAllMissions;
}

void UnlockAllMissions_Set(bool unlock)
{
    bUnlockAllMissions.value = unlock ? 1.0f : 0.0f;
    Config::Write(bUnlockAllMissions);
    Apply(unlock);
}

FEATURE(PreInit, UnlockAllMissions)
{
    auto fill = hook::pattern("83 EC 0C 53 8B D9 8B 4B 44 55 E8 ? ? ? ? 8B 43 14 8B A8 2C 01 00 00 85 ED 0F 84 ? ? ? ? 8B 85 80 00 00 00 56 33 F6 85 C0 0F 8E ? ? ? ? 57 8B 4D 7C 6A 00 8D 3C F1 56 8B CD E8 ? ? ? ? 85 C0 74 5E 8B 4F 04 85 C9 74 57 8B 48 38 85 C9 75 50 F6 40 7C 10 75 4A");
    auto save = hook::pattern("8B 44 24 28 57 50 8B CB E8 ? ? ? ? 8B 46 08 85 C0 74 05 8B 76 04");
    if (fill.size() != 1 || save.size() != 1)
    {
        spdlog::error("UnlockAllMissions: pattern not found, not installed");
        return;
    }

    g_mapInfo      = reinterpret_cast<MapInfo_t>(injector::GetBranchDestination(fill.get_first(0x3D)).as_int());
    g_saveProfile  = reinterpret_cast<SaveProfile_t>(injector::GetBranchDestination(save.get_first(0x08)).as_int());
    g_unlockedTest = fill.get_first<uint8_t>(0x4B);

    g_fillMissions = safetyhook::create_inline(fill.get_first(0), reinterpret_cast<void*>(FillMissions_Hook));
    if (!g_fillMissions)
    {
        spdlog::error("UnlockAllMissions: mission list hook FAILED, not installed");
        return;
    }

    Apply(bUnlockAllMissions);
    spdlog::info("UnlockAllMissions: mission list at {:08X}, {}", reinterpret_cast<uintptr_t>(fill.get_first(0)),
        bUnlockAllMissions ? "all missions listed" : "stock");
}

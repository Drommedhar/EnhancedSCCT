#include "stdafx.h"
#include "feature.hpp"
#include "custom_maps.hpp"
#include "scct_addrs.h"

// Custom maps aren't listed in MapRotation.ini, so their .ini Identity is replaced with a deterministic hash of
// the map name. This identity is added to the profile and stored in the new Enhanced save format (save_format.cpp).

namespace
{
    constexpr ptrdiff_t Registry_Maps     = 0x70;   // TArray<FStartMap*>
    constexpr ptrdiff_t Registry_MapCount = 0x74;
    constexpr ptrdiff_t Map_Name          = 0x04;   // FString MapName
    constexpr ptrdiff_t Map_Identity      = 0x34;
    constexpr ptrdiff_t Map_Multiplayer   = 0x38;
    constexpr ptrdiff_t Map_Flags         = 0x7C;
    constexpr uint8_t   Map_FlagMenu      = 0x01;
    constexpr ptrdiff_t Profile_Missions  = 0x7C;   // TArray<Mission>
    constexpr ptrdiff_t Profile_Stats     = 0x94;   // TArray<Stats>, parallel to missions
    constexpr ptrdiff_t Profile_Coop      = 0x88;
    constexpr ptrdiff_t Profile_CoopStats = 0xA0;
    constexpr size_t    Config_GetTString = 4;     // (section, key, TCHAR* value, size, file)
    constexpr int32_t   NoIdentity        = -1;    // -1 means no identity
    constexpr uint32_t  FirstIdentity     = 0x100; // Above all stock identities
    constexpr uint32_t  LastIdentity      = 0xFFFFFF;

    struct Mission
    {
        int32_t map;
        int32_t unlocked;
    };
    static_assert(sizeof(Mission) == 8);

    struct Stats
    {
        uint8_t bytes[0x38];
    };

    using GetTString_t = int(__thiscall*)(void* config, const wchar_t* section, const wchar_t* key, wchar_t* value, int size, const wchar_t* file);
    using AddItem_t    = int32_t(__thiscall*)(void* array, const void* item);

    SafetyHookInline     g_registerMaps{};
    SafetyHookInline     g_loadProfile{};
    AddItem_t            g_addMission = nullptr;
    AddItem_t            g_addStats = nullptr;
    std::vector<int32_t> g_custom;
    std::vector<int32_t> g_customCoop;

    bool AddMissions(uint8_t* profile, ptrdiff_t missionsAt, ptrdiff_t statsAt, const std::vector<int32_t>& custom)
    {
        bool changed = false;
        for (auto identity : custom)
        {
            auto missions = *reinterpret_cast<Mission**>(profile + missionsAt);
            const int32_t count = *reinterpret_cast<int32_t*>(profile + missionsAt + 4);
            if (std::any_of(missions, missions + count, [&](const Mission& m) { return m.map == identity; }))
                continue;

            const Mission mission{ identity, 1 };
            const Stats stats{};
            g_addMission(profile + missionsAt, &mission);
            g_addStats(profile + statsAt, &stats);
            changed = true;
        }
        return changed;
    }

    // The co-op list reads the profile directly, so custom maps are added as each profile loads
    bool __fastcall LoadProfile_Hook(void* profiles, void*, void* name, uint8_t* profile)
    {
        const bool result = g_loadProfile.thiscall<bool>(profiles, name, profile);
        if (result)
            CustomMaps_AddMissions(profile);
        return result;
    }

    std::wstring Lower(const wchar_t* text)
    {
        std::wstring s = text ? text : L"";
        for (auto& c : s)
            c = towlower(c);
        return s;
    }

    // Map names are file names, ASCII
    std::string Narrow(const std::wstring& text)
    {
        return std::string(text.begin(), text.end());
    }

    std::vector<std::wstring> StockMapNames()
    {
        std::vector<std::wstring> names;
        auto config = scct::GConfig;
        if (!config)
            return names;

        auto getString = reinterpret_cast<GetTString_t>((*reinterpret_cast<uintptr_t**>(config))[Config_GetTString]);
        for (auto key : { L"MissionSP[%i]", L"MissionCoop[%i]" })
        {
            for (int i = 0;; ++i)
            {
                wchar_t name[64], value[256] = {};
                swprintf_s(name, key, i);
                if (!getString(config, L"MAPS", name, value, static_cast<int>(std::size(value)), L"MapRotation"))
                    break;
                names.push_back(Lower(value));
            }
        }
        return names;
    }

    int32_t HashIdentity(const std::wstring& name)
    {
        uint32_t hash = 2166136261u;
        for (auto c : name)
        {
            hash ^= static_cast<uint16_t>(c);
            hash *= 16777619u;
        }
        return static_cast<int32_t>(FirstIdentity + hash % (LastIdentity - FirstIdentity + 1));
    }

    int __fastcall RegisterMaps_Hook(uint8_t* registry, void*)
    {
        int result = g_registerMaps.thiscall<int>(registry);

        g_custom.clear();
        g_customCoop.clear();
        auto stock = StockMapNames();
        if (stock.empty())
        {
            spdlog::error("CustomMaps: MapRotation.ini not read, custom maps not listed");
            return result;
        }

        std::map<int32_t, std::wstring> assigned;
        auto maps = *reinterpret_cast<uint8_t***>(registry + Registry_Maps);
        const int32_t count = *reinterpret_cast<int32_t*>(registry + Registry_MapCount);
        for (int32_t i = 0; i < count; ++i)
        {
            auto map = maps[i];
            auto name = Lower(*reinterpret_cast<const wchar_t**>(map + Map_Name));
            if ((map[Map_Flags] & Map_FlagMenu) || name.empty() || std::find(stock.begin(), stock.end(), name) != stock.end())
                continue;

            auto& identity = *reinterpret_cast<int32_t*>(map + Map_Identity);
            identity = HashIdentity(name);
            if (auto other = assigned.find(identity); other != assigned.end())
            {
                spdlog::error("CustomMaps: {} has the same identity as {}, not listed; rename one of them", Narrow(name), Narrow(other->second));
                identity = NoIdentity;
                continue;
            }
            assigned[identity] = name;

            const bool coop = *reinterpret_cast<int32_t*>(map + Map_Multiplayer) != 0;
            (coop ? g_customCoop : g_custom).push_back(identity);
            spdlog::info("CustomMaps: {} identity {:06X}{}", Narrow(name), identity, coop ? ", co-op" : "");
        }
        return result;
    }
}

bool CustomMaps_AddMissions(uint8_t* profile)
{
    const bool single = AddMissions(profile, Profile_Missions, Profile_Stats, g_custom);
    const bool coop = AddMissions(profile, Profile_Coop, Profile_CoopStats, g_customCoop);
    return single || coop;
}

bool CustomMaps_IsCustom(int32_t identity)
{
    return std::find(g_custom.begin(), g_custom.end(), identity) != g_custom.end()
        || std::find(g_customCoop.begin(), g_customCoop.end(), identity) != g_customCoop.end();
}

FEATURE(PreInit, CustomMaps)
{
    auto registerMaps = hook::pattern("55 8B EC 83 E4 F8 81 EC 6C 04 00 00 A1 ? ? ? ? 53 56 89 84 24 70 04 00 00");
    auto addMission   = hook::pattern("8B 56 34 8D 44 24 14 50 8D 4F 7C 89 54 24 18 89 5C 24 1C E8 ? ? ? ? 33 C0 B9 0E 00 00 00 8D 7C 24 50 F3 AB 8D 4C 24 50 51 8B 8C 24 94 00 00 00 81 C1 94 00 00 00 E8 ? ? ? ? 8B BC 24 90 00 00 00 EB 04 88 5C 24 13");
    auto loadProfile  = hook::pattern("83 EC 78 57 8B BC 24 84 00 00 00 80 3F 0E 89 4C 24 10 74 09 32 C0 5F 83 C4 78 C2 08 00");
    if (registerMaps.size() != 1 || addMission.size() != 1 || loadProfile.size() != 1)
    {
        spdlog::error("CustomMaps: pattern not found, not installed");
        return;
    }

    g_addMission = reinterpret_cast<AddItem_t>(injector::GetBranchDestination(addMission.get_first(0x13)).as_int());
    g_addStats   = reinterpret_cast<AddItem_t>(injector::GetBranchDestination(addMission.get_first(0x37)).as_int());

    g_registerMaps = safetyhook::create_inline(registerMaps.get_first(0), reinterpret_cast<void*>(RegisterMaps_Hook));
    if (!g_registerMaps)
    {
        spdlog::error("CustomMaps: map registry hook FAILED, not installed");
        return;
    }

    g_loadProfile = safetyhook::create_inline(loadProfile.get_first(0), reinterpret_cast<void*>(LoadProfile_Hook));
    if (!g_loadProfile)
        spdlog::error("CustomMaps: profile load hook FAILED, co-op custom maps not listed");

    spdlog::info("CustomMaps: installed");
}

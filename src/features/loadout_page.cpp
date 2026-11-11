#include "stdafx.h"
#include "feature.hpp"
#include "elite_difficulty.hpp"

// The solo loadout page (CLoadOut, P_LoadOut). A loadout is listed only when the map's ini has its section, so a map
// can drop any of them. The stock page stores the picked row as the loadout type, so rows are mapped back to types.

namespace
{
    constexpr ptrdiff_t List_ItemsBegin = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd   = 0x70;
    constexpr size_t    List_ItemSize   = 0x3C;
    constexpr ptrdiff_t List_B5         = 0xB5;    // byte the loadout page sets before enabling its list

    constexpr ptrdiff_t Loadout_Menus = 0x10;
    constexpr ptrdiff_t Menus_Mode    = 0x18;       // 1 = solo
    constexpr ptrdiff_t Loadout_Type  = 0x28;       // row picked: 0 Redding, 1 Stealth, 2 Assault
    constexpr ptrdiff_t Loadout_Page  = 0x2C;       // P_LoadOut
    constexpr ptrdiff_t Loadout_List  = 0x38;       // Lst_Menu element
    constexpr int       SoloMode      = 1;

    constexpr const wchar_t* GamePackage    = L"Localization\\PreGameMenus";
    constexpr const wchar_t* LoadoutSection = L"LOADOUT";
    constexpr const wchar_t* LoadoutKeys[]  = { L"LoadOutType[0]", L"LoadOutType[1]", L"LoadOutType[2]" };
    constexpr const wchar_t* LoadoutIniSections[] = { L"Echelon.EMissionManager", L"LOADOUT_STEALTH", L"LOADOUT_ASSAULT" };

    constexpr const wchar_t* Package = L"Localization\\Enhanced";
    constexpr const wchar_t* Section = L"Difficulty";

    using Localize_t    = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                   const wchar_t* language, int unknown, int optional);
    using ListAddItem_t = void(__thiscall*)(void* list, const wchar_t* text, int unknown);
    using ListClear_t   = void(__thiscall*)(void* list);
    using ListEnable_t  = void(__thiscall*)(void* list, bool a, bool b);
    using SetLabel_t    = void(__cdecl*)(void* page, const char* name, const wchar_t* section, const wchar_t* key,
                                         const wchar_t* package, int caps);

    Localize_t    g_localize = nullptr;      // cdecl(section, key, package, 0, 0, 1)
    ListAddItem_t g_listAddItem = nullptr;   // thiscall(list, text, 0), RET 8
    ListClear_t   g_listClear = nullptr;     // thiscall(list)
    ListEnable_t  g_listEnable = nullptr;    // thiscall(list, 1, 1), RET 8
    SetLabel_t    g_setLabel = nullptr;      // cdecl(page, element name, section, key, package, caps)

    SafetyHookInline g_loadoutShow{};
    SafetyHookMid    g_pickRow{};
    std::vector<int> g_rowTypes = { 0, 1, 2 };   // what the page lists now, empty while it shows the Elite row

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // If a map has no ini, the stock three are kept
    std::vector<int> ListedTypes(const wchar_t* map)
    {
        const std::vector<int> all = { 0, 1, 2 };
        if (!map || !*map)
            return all;

        std::error_code error;
        const auto ini = std::filesystem::absolute(std::filesystem::path(L"..\\Data\\Maps") / (std::wstring(map) + L".ini"), error);
        if (error || !std::filesystem::exists(ini, error))
            return all;

        std::vector<int> types;
        wchar_t probe[4];
        for (int type = 0; type < int(std::size(LoadoutIniSections)); ++type)
            if (GetPrivateProfileSectionW(LoadoutIniSections[type], probe, DWORD(std::size(probe)), ini.c_str()) > 0)
                types.push_back(type);
        return types.empty() ? all : types;
    }

    void FillLoadoutList(uint8_t* handler, uint8_t* list, bool elite, const std::vector<int>& types)
    {
        auto page = Field<void*>(handler, Loadout_Page);

        g_listClear(list);
        if (elite)
        {
            g_listAddItem(list, EliteDifficulty_Text(), 0);
            g_setLabel(page, "L_LoadOutType", Section, L"Elite", Package, 1);
        }
        else
        {
            for (int type : types)
                g_listAddItem(list, g_localize(LoadoutSection, LoadoutKeys[type], GamePackage, nullptr, 0, 1), 0);

            // A refilled list highlights its first row, so the type follows it
            Field<int>(handler, Loadout_Type) = types.front();
            g_setLabel(page, "L_LoadOutType", LoadoutSection, LoadoutKeys[types.front()], GamePackage, 1);
        }
        Field<uint8_t>(list, List_B5) = 1;
        g_listEnable(list, true, true);
        g_rowTypes = elite ? std::vector<int>{} : types;
    }

    // EAX is the row just picked, the stock code goes on to treat it as the loadout type
    void PickRow_Hook(SafetyHookContext& ctx)
    {
        const auto row = static_cast<int>(ctx.eax);
        if (row >= 0 && row < int(g_rowTypes.size()))
            ctx.eax = static_cast<uintptr_t>(g_rowTypes[row]);
    }

    // The page builds its three rows once, each showing brings it in line with the map and the difficulty being played
    void __fastcall LoadoutShow_Hook(uint8_t* handler, void*, uint32_t show, void* map, uint32_t a, uint32_t b)
    {
        auto menus = Field<uint8_t*>(handler, Loadout_Menus);
        auto list  = Field<uint8_t*>(handler, Loadout_List);
        if (show && menus && Field<int>(menus, Menus_Mode) == SoloMode && list && Field<void*>(handler, Loadout_Page))
        {
            const size_t rows  = (Field<uint8_t*>(list, List_ItemsEnd) - Field<uint8_t*>(list, List_ItemsBegin)) / List_ItemSize;
            const bool   elite = EliteDifficulty_IsElite();
            const auto   types = ListedTypes(map ? *reinterpret_cast<const wchar_t**>(map) : nullptr);
            if (elite)
                Field<int>(handler, Loadout_Type) = 0;   // the page's row 0 then never relabels it Redding's
            if (elite ? rows != 1 : (g_rowTypes != types || rows != types.size()))
                FillLoadoutList(handler, list, elite, types);
        }

        g_loadoutShow.thiscall<void>(handler, show, map, a, b);
    }
}

FEATURE(PreInit, LoadoutPage)
{
    auto localize    = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    auto listAddItem = hook::pattern("8B 44 24 08 83 EC 3C 55 8B 6C 24 44");
    auto loadoutShow = hook::pattern("56 57 8B 7C 24 10 8B F1 57 8D 4E 1C E8 ? ? ? ? 8B 44 24 14 8B 4E 10 89 86 80 00 00 00 8A 44 24 0C 84 C0");
    auto loadoutInit = hook::pattern("E8 ? ? ? ? 8B 46 38 83 C4 18 53 88 98 B5 00 00 00 8B 4E 38 53 E8 ? ? ? ? 88 5E 14 8A C3 5B 5E C3");
    auto loadoutFill = hook::pattern("8B 4E 38 E8 ? ? ? ? 6A 00 BB 01 00 00 00 53 6A 00 6A 00 68");
    auto pickRow     = hook::pattern("0F 85 ? ? ? ? 8B 56 38 0F BF 82 A8 00 00 00 83 E8 00 74 5E 48 74 32 48 0F 85");
    if (localize.size() != 1 || listAddItem.size() != 1 || loadoutShow.size() != 1 || loadoutInit.size() != 1 ||
        loadoutFill.size() != 1 || pickRow.size() != 1)
    {
        spdlog::error("LoadoutPage: pattern not found, not installed");
        return;
    }

    g_localize    = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_listAddItem = reinterpret_cast<ListAddItem_t>(listAddItem.get_first(0));
    g_listClear   = reinterpret_cast<ListClear_t>(injector::GetBranchDestination(loadoutFill.get_first(0x03)).as_int());
    g_listEnable  = reinterpret_cast<ListEnable_t>(injector::GetBranchDestination(loadoutInit.get_first(0x16)).as_int());
    g_setLabel    = reinterpret_cast<SetLabel_t>(injector::GetBranchDestination(loadoutInit.get_first(0x00)).as_int());

    // Rows are mapped back before any list is shortened
    g_pickRow = safetyhook::create_mid(pickRow.get_first(0x10), PickRow_Hook);
    if (!g_pickRow)
    {
        spdlog::error("LoadoutPage: row pick hook FAILED, not installed");
        return;
    }
    g_loadoutShow = safetyhook::create_inline(loadoutShow.get_first(0), LoadoutShow_Hook);
    if (!g_loadoutShow)
    {
        spdlog::error("LoadoutPage: page hook FAILED, not installed");
        return;
    }
    spdlog::info("LoadoutPage: installed, a map lists only the loadouts its ini has a section for");
}

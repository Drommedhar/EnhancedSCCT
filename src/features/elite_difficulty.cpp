#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

#include <array>
#include <utility>

// Elite difficulty for the Solo game mode, where the player gets reduced equipment and no ammo
constexpr bool bEliteDifficulty = true;

namespace
{
    constexpr uint8_t Expert   = 3;
    constexpr uint8_t Elite    = 4;
    constexpr int16_t EliteRow = 3;

    constexpr ptrdiff_t Engine_Level     = 0x17C;   // UGameEngine.GLevel
    constexpr ptrdiff_t Level_Actors     = 0x28;    // ULevel.Actors data; [0] is the LevelInfo
    constexpr ptrdiff_t Level_Difficulty = 0x454;   // LevelInfo.m_eMissionDifficulty, byte
    constexpr ptrdiff_t Page_List        = 0x40;    // Lst_Difficulty element of the solo difficulty page
    constexpr ptrdiff_t List_ItemsBegin  = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd    = 0x70;
    constexpr size_t    List_ItemSize    = 0x3C;
    constexpr ptrdiff_t List_Selected    = 0xA8;    // short
    constexpr ptrdiff_t List_B5          = 0xB5;    // byte the loadout page sets before enabling its list

    constexpr ptrdiff_t Manager_LoadoutType = 0x84; // EMissionManager.m_eLoadoutType, byte
    constexpr uint8_t   HostEliteType       = 5;    // co-op Elite: its section name is replaced, and it empties both guns

    constexpr ptrdiff_t Loadout_Menus = 0x10;
    constexpr ptrdiff_t Menus_Mode    = 0x18;       // 1 = solo
    constexpr ptrdiff_t Loadout_Type  = 0x28;       // row picked: 0 Redding, 1 Stealth, 2 Assault
    constexpr ptrdiff_t Loadout_Page  = 0x2C;       // P_LoadOut
    constexpr ptrdiff_t Loadout_List  = 0x38;       // Lst_Menu element
    constexpr int       SoloMode      = 1;

    constexpr const wchar_t* GamePackage    = L"Localization\\PreGameMenus";
    constexpr const wchar_t* LoadoutSection = L"LOADOUT";
    constexpr const wchar_t* LoadoutKeys[]  = { L"LoadOutType[0]", L"LoadOutType[1]", L"LoadOutType[2]" };

    constexpr const wchar_t* Package = L"Localization\\Enhanced";
    constexpr const wchar_t* Section = L"Difficulty";

    using Localize_t    = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                   const wchar_t* language, int unknown, int optional);
    using ListAddItem_t = void(__thiscall*)(void* list, const wchar_t* text, int unknown);
    using FString_t     = void*(__thiscall*)(void* string, const wchar_t* text);
    using ListClear_t   = void(__thiscall*)(void* list);
    using ListEnable_t  = void(__thiscall*)(void* list, bool a, bool b);
    using SetLabel_t    = void(__cdecl*)(void* page, const char* name, const wchar_t* section, const wchar_t* key,
                                         const wchar_t* package, int caps);

    Localize_t    g_localize = nullptr;      // cdecl(section, key, package, 0, 0, 1)
    ListAddItem_t g_listAddItem = nullptr;   // thiscall(list, text, 0), RET 8
    FString_t     g_fstring = nullptr;       // thiscall(string, text), RET 4
    ListClear_t   g_listClear = nullptr;     // thiscall(list)
    ListEnable_t  g_listEnable = nullptr;    // thiscall(list, 1, 1), RET 8
    SetLabel_t    g_setLabel = nullptr;      // cdecl(page, element name, section, key, package, caps)

    SafetyHookInline g_fillList{};
    SafetyHookInline g_name{};
    SafetyHookMid    g_pickRow{};
    SafetyHookMid    g_loadoutType{};
    SafetyHookMid    g_loadoutSection{};
    SafetyHookMid    g_mainGunAmmo{};
    SafetyHookMid    g_handGunAmmo{};
    uintptr_t        g_mainGunAmmoAt = 0;
    uintptr_t        g_handGunAmmoAt = 0;
    SafetyHookInline g_loadoutShow{};
    uintptr_t        g_loadoutTypeAt = 0;

    enum class Reg { Eax, Ecx, Edx, Edi };

    struct Reader
    {
        const char* pattern;
        ptrdiff_t   load;      // the read of m_eMissionDifficulty, from the pattern start
        size_t      length;
        Reg         base;      // holds the LevelInfo
        Reg         dest;
        bool        lowByte;   // MOV r8 rather than MOVZX
        const char* name;
    };

    // Native readers that branch on 1-3 or index a three-entry table with it
    constexpr Reader Readers[] =
    {
        { "83 FB 57 75 2C 8B 41 78 0F B6 80 54 04 00 00 48 74 11 83 E8 02 75 1A", 0x08, 7, Reg::Eax, Reg::Eax, false, "MakeNoise" },
        { "8B 8E 2C 04 00 00 85 C9 0F 84 0D 01 00 00 8B 46 78 0F B6 80 54 04 00 00 48 0F 84", 0x11, 7, Reg::Eax, Reg::Eax, false, "GetCurrentHearingRadius" },
        { "C7 44 24 14 00 00 E6 42 8B 56 78 0F B6 82 54 04 00 00 48 74 15 83 E8 02 74 08", 0x0B, 7, Reg::Edx, Reg::Eax, false, "AI 10BB2210 first" },
        { "8B 56 78 D8 8C 24 9C 00 00 00 0F B6 82 54 04 00 00 48 D8 8D 10 08 00 00", 0x0A, 7, Reg::Edx, Reg::Eax, false, "AI 10BB2210 second" },
        { "3C 04 72 02 B0 04 8B 7E 78 0F B6 8F 54 04 00 00 33 D2 49", 0x09, 7, Reg::Edi, Reg::Ecx, false, "10BF5440 per-difficulty table" },
        { "8B 46 78 8A 80 54 04 00 00 8B 96 10 04 00 00 FE C8 88 86 FC 03 00 00", 0x03, 6, Reg::Eax, Reg::Eax, true, "ECryoTank" },
        { "85 C0 74 6F 8B 4F 78 0F B6 81 54 04 00 00 48 74 16 48 74 03 48 74 08", 0x07, 7, Reg::Ecx, Reg::Eax, false, "KeyEvent" },
    };

    struct RangeCheck
    {
        const char* pattern;
        ptrdiff_t   limit;   // the imm8 4 of "below 4"
        const char* name;
    };

    constexpr RangeCheck RangeChecks[] =
    {
        { "8B 5C 24 38 85 DB 56 57 8B F1 7E 05 83 FB 04 7C 05 BB 02 00 00 00", 0x0E, "new game" },
        { "85 C0 74 23 50 E8 ? ? ? ? 83 C4 04 85 C0 7E 16 83 F8 04 7D 11 8B 8B 7C 01 00 00 8B 51 28 8B 0A 88 81 54 04 00 00", 0x13, "LoadMap ?MISSIONDIFF=" },
        { "85 C0 74 20 8A 46 0D 84 C0 76 19 3C 04 73 15 8D 4C 24 08", 0x0C, "save entry" },
    };

    std::array<uintptr_t, std::size(Readers)>     g_readerAt{};
    std::array<SafetyHookMid, std::size(Readers)> g_readers{};

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    uintptr_t& Register(SafetyHookContext& ctx, Reg reg)
    {
        switch (reg)
        {
        case Reg::Eax: return ctx.eax;
        case Reg::Ecx: return ctx.ecx;
        case Reg::Edx: return ctx.edx;
        default:       return ctx.edi;
        }
    }

    template <size_t I>
    void Reader_Hook(SafetyHookContext& ctx)
    {
        constexpr const Reader& reader = Readers[I];

        uint8_t difficulty = *reinterpret_cast<const uint8_t*>(Register(ctx, reader.base) + Level_Difficulty);
        if (difficulty == Elite)
            difficulty = Expert;

        auto& dest = Register(ctx, reader.dest);
        dest = reader.lowByte ? (dest & ~uintptr_t{ 0xFF }) | difficulty : difficulty;
        ctx.eip = g_readerAt[I] + reader.length;
    }

    template <size_t... I>
    constexpr auto MakeReaderHooks(std::index_sequence<I...>)
    {
        return std::array<void(*)(SafetyHookContext&), sizeof...(I)>{ &Reader_Hook<I>... };
    }

    constexpr auto ReaderHooks = MakeReaderHooks(std::make_index_sequence<std::size(Readers)>{});

    bool IsElite()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto level  = engine ? Field<uint8_t*>(engine, Engine_Level) : nullptr;
        auto actors = level ? Field<uint8_t**>(level, Level_Actors) : nullptr;
        return actors && actors[0] && Field<uint8_t>(actors[0], Level_Difficulty) == Elite;
    }

    const wchar_t* EliteText()
    {
        return g_localize(Section, L"Elite", Package, nullptr, 0, 1);
    }

    void __fastcall FillList_Hook(uint8_t* page, void*)
    {
        g_fillList.thiscall<void>(page);

        auto list = Field<uint8_t*>(page, Page_List);
        if (!list)
            return;

        g_listAddItem(list, EliteText(), 0);
    }

    // The page turns rows 0-2 into 1-3 and any other row into 0
    void PickRow_Hook(SafetyHookContext& ctx)
    {
        auto list = Field<uint8_t*>(reinterpret_cast<uint8_t*>(ctx.esi), Page_List);
        if (ctx.ecx == 0 && list && Field<int16_t>(list, List_Selected) == EliteRow)
            ctx.ecx = Elite;
    }

    // On Elite the manager reads its type as co-op Elite, whatever was stored: the section is then picked by name
    // (replaced with LOADOUT_ELITE below), and the guns are given empty rather than filled from AmmoClip*
    uint8_t LoadoutType(uintptr_t manager)
    {
        return IsElite() ? HostEliteType : Field<uint8_t>(reinterpret_cast<uint8_t*>(manager), Manager_LoadoutType);
    }

    void LoadoutType_Hook(SafetyHookContext& ctx)
    {
        ctx.eax = LoadoutType(ctx.esi);
        ctx.eip = g_loadoutTypeAt + 7;
    }

    void MainGunAmmo_Hook(SafetyHookContext& ctx)
    {
        ctx.eax = (ctx.eax & ~uintptr_t{ 0xFF }) | LoadoutType(ctx.edi);
        ctx.eip = g_mainGunAmmoAt + 6;
    }

    void HandGunAmmo_Hook(SafetyHookContext& ctx)
    {
        ctx.eax = (ctx.eax & ~uintptr_t{ 0xFF }) | LoadoutType(ctx.edi);
        ctx.eip = g_handGunAmmoAt + 6;
    }

    void LoadoutSection_Hook(SafetyHookContext& ctx)
    {
        if (IsElite())
            *reinterpret_cast<const wchar_t**>(ctx.esp) = L"LOADOUT_ELITE";
    }

    void FillLoadoutList(uint8_t* handler, uint8_t* list, bool elite)
    {
        auto page = Field<void*>(handler, Loadout_Page);

        g_listClear(list);
        if (elite)
        {
            g_listAddItem(list, EliteText(), 0);
            g_setLabel(page, "L_LoadOutType", Section, L"Elite", Package, 1);
        }
        else
        {
            for (auto key : LoadoutKeys)
                g_listAddItem(list, g_localize(LoadoutSection, key, GamePackage, nullptr, 0, 1), 0);

            const int type = std::clamp(Field<int>(handler, Loadout_Type), 0, int(std::size(LoadoutKeys)) - 1);
            g_setLabel(page, "L_LoadOutType", LoadoutSection, LoadoutKeys[type], GamePackage, 1);
        }
        Field<uint8_t>(list, List_B5) = 1;
        g_listEnable(list, true, true);
    }

    // The page builds its three rows once; each showing brings it in line with the difficulty being played
    void __fastcall LoadoutShow_Hook(uint8_t* handler, void*, uint32_t show, void* map, uint32_t a, uint32_t b)
    {
        auto menus = Field<uint8_t*>(handler, Loadout_Menus);
        auto list  = Field<uint8_t*>(handler, Loadout_List);
        if (show && menus && Field<int>(menus, Menus_Mode) == SoloMode && list && Field<void*>(handler, Loadout_Page))
        {
            const size_t rows  = (Field<uint8_t*>(list, List_ItemsEnd) - Field<uint8_t*>(list, List_ItemsBegin)) / List_ItemSize;
            const bool   elite = IsElite();
            if (elite)
                Field<int>(handler, Loadout_Type) = 0;   // the page's row 0 then never relabels it Redding's
            if (elite != (rows == 1))
                FillLoadoutList(handler, list, elite);
        }

        g_loadoutShow.thiscall<void>(handler, show, map, a, b);
    }

    // Difficulty name for the save list, pause menu and mission info; the game's names stop at 3
    void* __cdecl Name_Hook(void* string, int difficulty, int all)
    {
        if (difficulty == Elite)
            return g_fstring(string, EliteText());
        return g_name.ccall<void*>(string, difficulty, all);
    }
}

FEATURE(PreInit, EliteDifficulty)
{
    if (!bEliteDifficulty)
        return;

    auto fillList    = hook::pattern("8B 4E 40 83 C4 30 E8 ? ? ? ? 6A 01 8D 54 24 0C 68 ? ? ? ? 52 E8 ? ? ? ? 8B 48 04 33 FF 83 C4 0C 3B CF 74 04 8B 00 EB 05");
    auto pickRow     = hook::pattern("0F BF 80 A8 00 00 00 33 C9 2B C1 74 14 48 74 0A 48 75 13 B9 03 00 00 00 EB 0C B9 02 00 00 00 EB 05 B9 01 00 00 00 51 8B CE E8");
    auto nameCall    = hook::pattern("0F B6 88 54 04 00 00 6A 00 51 8D 54 24 1C 52 E8 ? ? ? ? 8B 48 04 83 C4 0C 85 C9 74 04 8B 00 EB 05");
    auto localize    = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    auto listAddItem = hook::pattern("8B 44 24 08 83 EC 3C 55 8B 6C 24 44");
    auto section     = hook::pattern("83 EC 0C 53 56 8B F1 0F B6 86 84 00 00 00 33 DB 57 33 FF 48 83 F8 05 89 7C 24 0C");
    auto loadoutShow = hook::pattern("56 57 8B 7C 24 10 8B F1 57 8D 4E 1C E8 ? ? ? ? 8B 44 24 14 8B 4E 10 89 86 80 00 00 00 8A 44 24 0C 84 C0");
    auto loadoutInit = hook::pattern("E8 ? ? ? ? 8B 46 38 83 C4 18 53 88 98 B5 00 00 00 8B 4E 38 53 E8 ? ? ? ? 88 5E 14 8A C3 5B 5E C3");
    auto loadoutFill = hook::pattern("8B 4E 38 E8 ? ? ? ? 6A 00 BB 01 00 00 00 53 6A 00 6A 00 68");
    auto mainGunAmmo = hook::pattern("E8 ? ? ? ? 8A 87 84 00 00 00 3C 05 74 21 3C 06 74 1D");
    auto handGunAmmo = hook::pattern("39 9D 64 05 00 00 5E 74 4F 8A 87 84 00 00 00 3C 05 74 2D 3C 06 74 29");
    if (fillList.size() != 1 || pickRow.size() != 1 || nameCall.size() != 1 || localize.size() != 1 ||
        listAddItem.size() != 1 || section.size() != 1 || loadoutShow.size() != 1 || loadoutInit.size() != 1 ||
        loadoutFill.size() != 1 || mainGunAmmo.size() != 1 || handGunAmmo.size() != 1)
    {
        spdlog::error("EliteDifficulty: pattern not found, not installed");
        return;
    }

    const auto fillFn = reinterpret_cast<uintptr_t>(fillList.get_first(-0x45));
    const auto nameFn = injector::GetBranchDestination(nameCall.get_first(0x0F)).as_int();
    if (!BytesAre(fillFn, { 0x83, 0xEC, 0x0C, 0x56, 0x57, 0x6A, 0x01 }) ||
        !BytesAre(nameFn, { 0x8B, 0x44, 0x24, 0x08, 0x83, 0xEC, 0x0C, 0x85, 0xC0, 0x56, 0x7E, 0x5D, 0x83, 0xF8, 0x04, 0x7D, 0x58 }) ||
        !BytesAre(nameFn + 0x54, { 0xE8 }) ||
        !BytesAre(reinterpret_cast<uintptr_t>(section.get_first(0x54)), { 0x8D, 0x4C, 0x24, 0x10, 0xE8 }))
    {
        spdlog::error("EliteDifficulty: unexpected bytes at {:08X}, {:08X} or the loadout section pick, not installed", fillFn, nameFn);
        return;
    }

    std::array<uintptr_t, std::size(RangeChecks)> limits{};
    for (size_t i = 0; i < std::size(RangeChecks); ++i)
    {
        auto pattern = hook::pattern(RangeChecks[i].pattern);
        if (pattern.size() != 1)
        {
            spdlog::error("EliteDifficulty: {} range check not found, not installed", RangeChecks[i].name);
            return;
        }
        limits[i] = reinterpret_cast<uintptr_t>(pattern.get_first(RangeChecks[i].limit));
    }

    for (size_t i = 0; i < std::size(Readers); ++i)
    {
        auto pattern = hook::pattern(Readers[i].pattern);
        if (pattern.size() != 1)
        {
            spdlog::error("EliteDifficulty: {} not found, not installed", Readers[i].name);
            return;
        }
        g_readerAt[i] = reinterpret_cast<uintptr_t>(pattern.get_first(Readers[i].load));
    }

    // Elite is only offered once every reader that cannot take a 4 is hooked
    for (size_t i = 0; i < std::size(Readers); ++i)
    {
        g_readers[i] = safetyhook::create_mid(reinterpret_cast<void*>(g_readerAt[i]), ReaderHooks[i]);
        if (!g_readers[i])
        {
            spdlog::error("EliteDifficulty: {} hook at {:08X} failed, not installed", Readers[i].name, g_readerAt[i]);
            for (auto& hook : g_readers)
                hook = {};
            return;
        }
    }

    g_localize    = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_listAddItem = reinterpret_cast<ListAddItem_t>(listAddItem.get_first(0));
    g_fstring     = reinterpret_cast<FString_t>(injector::GetBranchDestination(nameFn + 0x54).as_int());
    g_listClear   = reinterpret_cast<ListClear_t>(injector::GetBranchDestination(loadoutFill.get_first(0x03)).as_int());
    g_listEnable  = reinterpret_cast<ListEnable_t>(injector::GetBranchDestination(loadoutInit.get_first(0x16)).as_int());
    g_setLabel    = reinterpret_cast<SetLabel_t>(injector::GetBranchDestination(loadoutInit.get_first(0x00)).as_int());

    // The Elite kit and the page that shows it go in before the row that leads to them
    g_loadoutTypeAt  = reinterpret_cast<uintptr_t>(section.get_first(0x07));
    g_loadoutType    = safetyhook::create_mid(reinterpret_cast<void*>(g_loadoutTypeAt), LoadoutType_Hook);
    g_loadoutSection = safetyhook::create_mid(section.get_first(0x54), LoadoutSection_Hook);
    g_loadoutShow    = safetyhook::create_inline(loadoutShow.get_first(0), LoadoutShow_Hook);
    g_mainGunAmmoAt  = reinterpret_cast<uintptr_t>(mainGunAmmo.get_first(0x05));
    g_handGunAmmoAt  = reinterpret_cast<uintptr_t>(handGunAmmo.get_first(0x09));
    g_mainGunAmmo    = safetyhook::create_mid(reinterpret_cast<void*>(g_mainGunAmmoAt), MainGunAmmo_Hook);
    g_handGunAmmo    = safetyhook::create_mid(reinterpret_cast<void*>(g_handGunAmmoAt), HandGunAmmo_Hook);
    if (!g_loadoutType || !g_loadoutSection || !g_loadoutShow || !g_mainGunAmmo || !g_handGunAmmo)
    {
        spdlog::error("EliteDifficulty: loadout hooks failed (type {}, section {}, page {}, guns {}/{}), not installed",
                      bool(g_loadoutType), bool(g_loadoutSection), bool(g_loadoutShow), bool(g_mainGunAmmo), bool(g_handGunAmmo));
        g_loadoutType = {};
        g_loadoutSection = {};
        g_loadoutShow = {};
        g_mainGunAmmo = {};
        g_handGunAmmo = {};
        for (auto& hook : g_readers)
            hook = {};
        return;
    }

    for (auto limit : limits)
        injector::WriteMemory<uint8_t>(limit, Elite + 1, true);

    g_name     = safetyhook::create_inline(reinterpret_cast<void*>(nameFn), Name_Hook);
    g_pickRow  = safetyhook::create_mid(pickRow.get_first(0x26), PickRow_Hook);
    g_fillList = safetyhook::create_inline(reinterpret_cast<void*>(fillFn), FillList_Hook);
    if (!g_name || !g_pickRow || !g_fillList)
    {
        spdlog::error("EliteDifficulty: menu hooks failed (name {}, pick {}, list {})", bool(g_name), bool(g_pickRow), bool(g_fillList));
        return;
    }

    spdlog::info("EliteDifficulty: initialized successfully", std::size(Readers));
}

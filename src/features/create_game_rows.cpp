#include "stdafx.h"
#include "feature.hpp"
#include "coop_netsync.hpp"

// TICK RATE and INPUT DELAY rows on Create Game and the lobby's Modify Game, under DIFFICULTY. They are session options
// like the stock ones, so the page's list, its popup and its pad navigation drive them. A pick is saved to the ini,
// which the host's session reads each time it is published (CREATE GAME, and Modify's ACCEPT); both machines re-read
// the session at LAUNCH.

constexpr bool bCreateGameRows = true;

namespace
{
    constexpr ptrdiff_t Create_Options = 0x914;
    constexpr ptrdiff_t Modify_Options = 0x44;
    constexpr ptrdiff_t Options_Rows   = 0x14;   // the option list the page's rows are built from
    constexpr ptrdiff_t Rows_Menus     = 0x18;
    constexpr ptrdiff_t Menus_Popup    = 0x7C;
    constexpr size_t    OptionSlots    = 14;

    struct GameFString
    {
        const wchar_t* data;
        int32_t        count;   // including the terminator
        int32_t        max;
    };

    struct GameArray
    {
        const GameFString* data;
        int32_t            count;
        int32_t            max;
    };

    struct RowSpec
    {
        const wchar_t*       key;
        std::vector<int32_t> values;
        const wchar_t*       unit;
        int32_t              (*get)();
        void                 (*set)(int32_t);
    };

    struct Row
    {
        const uintptr_t* vtable;
        uint32_t         unused;
        uint8_t*         rows;   // written by the add
        const RowSpec*   spec;
    };

    using AddOption_t   = void(__thiscall*)(uint8_t* rows, Row* option);
    using ClosePopup_t  = void(__thiscall*)(uint8_t* rows);
    using OpenPopup_t   = void(__thiscall*)(uint8_t* popup, const GameArray* items, int32_t selected, Row* option);
    using FStringCtor_t = void*(__thiscall*)(GameFString* self, const wchar_t* text);
    using Localize_t    = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                   const wchar_t* language, int unknown, int optional);

    AddOption_t   g_addOption = nullptr;
    ClosePopup_t  g_closePopup = nullptr;
    OpenPopup_t   g_openPopup = nullptr;
    FStringCtor_t g_fstringCtor = nullptr;
    Localize_t    g_localize = nullptr;

    SafetyHookInline g_show{};
    SafetyHookInline g_modifyShow{};
    SafetyHookInline g_createOptions{};
    uint8_t*         g_createGameOptions = nullptr;
    uint8_t*         g_modifyGameOptions = nullptr;

    int32_t TickRate()
    {
        const int32_t rate = CoopNetSync_TickRate();
        return rate ? rate : 35;
    }

    const RowSpec TickRateRow{ L"TickRate", { 35, 40, 50, 60, 70, 80, 90, 100, 110, 120, 127 }, L" HZ",
                               TickRate, CoopNetSync_SetTickRate };
    const RowSpec InputDelayRow{ L"InputDelay", { 50, 40, 30, 20, 10, 0 }, L" MS",
                                 CoopNetSync_InputDelayFloorMs, CoopNetSync_SetInputDelayFloorMs };

    std::wstring Text(const RowSpec& spec, int32_t value)
    {
        return std::to_wstring(value) + spec.unit;
    }

    // The value's place in the list, or the nearest one for a value set by hand in the ini
    int32_t Index(const RowSpec& spec)
    {
        const int32_t value = spec.get();
        int32_t best = 0;
        for (int32_t i = 0; i < static_cast<int32_t>(spec.values.size()); ++i)
            if (std::abs(spec.values[i] - value) < std::abs(spec.values[best] - value))
                best = i;
        return best;
    }

    void Step(Row* row, int32_t by)
    {
        const auto count = static_cast<int32_t>(row->spec->values.size());
        row->spec->set(row->spec->values[(Index(*row->spec) + by + count) % count]);
    }

    // The popup's pick
    void __fastcall Pick(Row* row, void*, int32_t index, int32_t, int32_t)
    {
        if (index >= 0 && index < static_cast<int32_t>(row->spec->values.size()))
            row->spec->set(row->spec->values[index]);
        if (row->rows)
            g_closePopup(row->rows);
    }

    void __fastcall Ignore3(Row*, void*, int32_t, int32_t, int32_t) {}
    void __fastcall Ignore1(Row*, void*, void*) {}

    // The rows are static; the page frees its options through this
    Row* __fastcall Destroy(Row* row, void*, uint32_t)
    {
        row->rows = nullptr;
        return row;
    }

    void __fastcall Next(Row* row, void*) { Step(row, 1); }
    void __fastcall Previous(Row* row, void*) { Step(row, -1); }

    void __fastcall Open(Row* row, void*)
    {
        if (!row->rows)
            return;

        std::vector<std::wstring> texts;
        for (const int32_t value : row->spec->values)
            texts.push_back(Text(*row->spec, value));

        std::vector<GameFString> items;
        for (const auto& text : texts)
            items.push_back({ text.c_str(), static_cast<int32_t>(text.size() + 1), static_cast<int32_t>(text.size() + 1) });

        const GameArray list{ items.data(), static_cast<int32_t>(items.size()), static_cast<int32_t>(items.size()) };
        g_openPopup(*reinterpret_cast<uint8_t**>(row->rows + Rows_Menus) + Menus_Popup, &list, Index(*row->spec), row);
    }

    bool __fastcall Store(Row*, void*, void*) { return true; }

    GameFString* __fastcall Label(Row* row, void*, GameFString* out)
    {
        g_fstringCtor(out, g_localize(L"CreateGame", row->spec->key, L"Localization\\Enhanced", nullptr, 0, 1));
        return out;
    }

    GameFString* __fastcall Value(Row* row, void*, GameFString* out)
    {
        g_fstringCtor(out, Text(*row->spec, row->spec->get()).c_str());
        return out;
    }

    const uintptr_t RowVTable[OptionSlots] = {
        reinterpret_cast<uintptr_t>(&Pick),
        reinterpret_cast<uintptr_t>(&Ignore3),
        reinterpret_cast<uintptr_t>(&Ignore3),
        reinterpret_cast<uintptr_t>(&Destroy),
        reinterpret_cast<uintptr_t>(&Next),
        reinterpret_cast<uintptr_t>(&Previous),
        reinterpret_cast<uintptr_t>(&Open),
        reinterpret_cast<uintptr_t>(&Ignore1),   // from the page's options
        reinterpret_cast<uintptr_t>(&Ignore1),   // from a game info
        reinterpret_cast<uintptr_t>(&Ignore1),   // from the profile
        reinterpret_cast<uintptr_t>(&Ignore1),
        reinterpret_cast<uintptr_t>(&Store),
        reinterpret_cast<uintptr_t>(&Label),
        reinterpret_cast<uintptr_t>(&Value),
    };

    Row g_tickRateRow{ RowVTable, 0, nullptr, &TickRateRow };
    Row g_inputDelayRow{ RowVTable, 0, nullptr, &InputDelayRow };

    // The same options class serves the online pages too; only Create Game and the lobby's MODIFY get the rows
    void __fastcall Show_Hook(uint8_t* create, void*, uint32_t show)
    {
        g_createGameOptions = *reinterpret_cast<uint8_t**>(create + Create_Options);
        g_show.thiscall<void>(create, show);
    }

    void __fastcall ModifyShow_Hook(uint8_t* modify, void*, uint32_t show)
    {
        g_modifyGameOptions = *reinterpret_cast<uint8_t**>(modify + Modify_Options);
        g_modifyShow.thiscall<void>(modify, show);
    }

    uint32_t __fastcall CreateOptions_Hook(uint8_t* options, void*, uint32_t password, uint32_t name, uint32_t hostName)
    {
        const uint32_t result = g_createOptions.thiscall<uint32_t>(options, password, name, hostName);
        if (options == g_createGameOptions || options == g_modifyGameOptions)
        {
            g_addOption(options + Options_Rows, &g_tickRateRow);
            g_addOption(options + Options_Rows, &g_inputDelayRow);
        }
        return result;
    }
}

FEATURE(PreInit, CreateGameRows)
{
    if (!bCreateGameRows)
        return;

    auto show          = hook::pattern("53 8B 5C 24 08 84 DB 56 8B F1 74 0B 8B 06 FF 50 40 84 C0 74 0B EB 1B 8B 16 FF 52 40 84 C0 74 12 8B 8E 14 09 00 00 6A 00 6A 01 6A 00 53 E8");
    auto modifyShow    = hook::pattern("53 8B 5C 24 08 84 DB 56 8B F1 74 0B 8B 06 FF 50 40 84 C0 74 0B EB 1C 8B 16 FF 52 40 84 C0 74 13 8B 4E 44 33 C0 8A 46 40 6A 00 6A 00 50 53 E8");
    auto createOptions = hook::pattern("53 55 56 8B F1 8B 4E 08 85 C9 57 74 05 E8 ? ? ? ? 8D 4E 30 E8 ? ? ? ? 8A 44 24 18 84 C0 75 08 8A 44 24 1C 84 C0 74 34");
    auto rows          = hook::pattern("56 8B F1 8B 46 10 85 C0 74 22 50 E8 ? ? ? ? 8B 4E 14 83 C4 04 85 C9 C7 46 10 00 00 00 00 74 04 8B 01 FF 10 C7 46 14 00 00 00 00 5E C3 CC CC 8B 44 24 04 8D 54 24 04 89 48 08 52 83 C1 04 E8");
    auto openPopup     = hook::pattern("83 EC 08 53 56 8B F1 8B 46 2C 33 DB 3B C3 0F 84 ? ? ? ? 39 5E 0C 0F 84 ? ? ? ? 8B 46 08 80 60 18 FE 8B 46 04 80 48 18 01");
    auto fstringCtor   = hook::pattern("53 56 8B 74 24 0C 66 83 3E 00 8B D9");
    auto localize      = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    if (show.size() != 1 || modifyShow.size() != 1 || createOptions.size() != 1 || rows.size() != 1 ||
        openPopup.size() != 1 || fstringCtor.size() != 1 || localize.size() != 1)
    {
        spdlog::error("CreateGameRows: pattern not found (show {}, modify show {}, options {}, rows {}, popup {}, string {}, "
                      "localize {}), not installed", show.size(), modifyShow.size(), createOptions.size(), rows.size(),
                      openPopup.size(), fstringCtor.size(), localize.size());
        return;
    }

    g_closePopup  = reinterpret_cast<ClosePopup_t>(rows.get_first(0));
    g_addOption   = reinterpret_cast<AddOption_t>(rows.get_first(0x30));
    g_openPopup   = reinterpret_cast<OpenPopup_t>(openPopup.get_first(0));
    g_fstringCtor = reinterpret_cast<FStringCtor_t>(fstringCtor.get_first(0));
    g_localize    = reinterpret_cast<Localize_t>(localize.get_first(0));

    g_show          = safetyhook::create_inline(show.get_first(0), reinterpret_cast<void*>(Show_Hook));
    g_modifyShow    = safetyhook::create_inline(modifyShow.get_first(0), reinterpret_cast<void*>(ModifyShow_Hook));
    g_createOptions = safetyhook::create_inline(createOptions.get_first(0), reinterpret_cast<void*>(CreateOptions_Hook));
    if (!g_show || !g_modifyShow || !g_createOptions)
    {
        spdlog::error("CreateGameRows: a hook failed to install, none installed");
        g_show = {};
        g_modifyShow = {};
        g_createOptions = {};
        return;
    }

    spdlog::info("CreateGameRows: TICK RATE and INPUT DELAY rows on Create Game and Modify Game");
}

#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// The mission statistics page adds a Difficulty row below Time Played. Row labels use the current list size, so the
// extra row shifts the labels for every row added after it.

constexpr bool bMissionStatsDifficulty = true;

namespace
{
    constexpr ptrdiff_t Engine_Level     = 0x17C;   // UGameEngine.GLevel
    constexpr ptrdiff_t Level_Actors     = 0x28;    // ULevel.Actors data; [0] is the LevelInfo
    constexpr ptrdiff_t Level_Difficulty = 0x454;   // LevelInfo.m_eMissionDifficulty, byte
    constexpr ptrdiff_t Level_Mode       = 0x455;   // LevelInfo.m_eMissionMode, byte
    constexpr uint8_t   SilentMode       = 3;       // Co-op's Elite
    constexpr uint8_t   Elite            = 4;       // Solo Elite (EliteDifficulty)

    constexpr ptrdiff_t List_ItemsBegin = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd   = 0x70;
    constexpr size_t    List_ItemSize   = 0x3C;

    constexpr int TimePlayedRow = 1;   // the row the difficulty goes under

    // UE2 FString; AddStatRow only reads its arguments (each is copied through FString::Caps)
    struct FString
    {
        const wchar_t* data;
        int32_t        num;   // characters including the terminator, 0 when empty
        int32_t        max;
    };
    static_assert(sizeof(FString) == 0x0C);

    using Localize_t = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                const wchar_t* language, int unknown, int optional);

    SafetyHookInline g_addStatRow{};
    Localize_t       g_localize = nullptr;   // cdecl(section, key, package, 0, 0, 1); the result is a shared buffer
    int              g_row = 0;              // the game's rows added so far in this fill

    template <typename T>
    T Field(const uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(object + offset);
    }

    std::wstring Localize(const wchar_t* section, const wchar_t* key, const wchar_t* package)
    {
        const wchar_t* text = g_localize(section, key, package, nullptr, 0, 1);
        return text ? text : L"";
    }

    FString View(const std::wstring& text)
    {
        const int32_t num = text.empty() ? 0 : static_cast<int32_t>(text.size() + 1);
        return { text.empty() ? nullptr : text.c_str(), num, num };
    }

    std::wstring DifficultyText()
    {
        auto engine = static_cast<const uint8_t*>(scct::GEngine);
        auto level  = engine ? Field<const uint8_t*>(engine, Engine_Level) : nullptr;
        auto actors = level ? Field<const uint8_t* const*>(level, Level_Actors) : nullptr;
        if (!actors || !actors[0])
            return Localize(L"OPTIONSVALUE", L"OptionUnknown", L"Localization\\PreGameMenus");

        const uint8_t difficulty = Field<uint8_t>(actors[0], Level_Difficulty);
        std::wstring text;
        if (difficulty == Elite)
            text = Localize(L"Difficulty", L"Elite", L"Localization\\Enhanced");
        else if (difficulty >= 1 && difficulty <= 3)
            text = Localize(L"OPTIONSVALUE", std::format(L"Difficulty[{}]", difficulty).c_str(), L"Localization\\PreGameMenus");
        else
            text = Localize(L"OPTIONSVALUE", L"OptionUnknown", L"Localization\\PreGameMenus");

        // Co-op's Elite is a mode picked beside the difficulty, so both are shown
        if (Field<uint8_t>(actors[0], Level_Mode) == SilentMode)
            text += L" / " + Localize(L"OPTIONSVALUE", L"Mode[3]", L"Localization\\PreGameMenus");
        return text;
    }

    void __fastcall AddStatRow_Hook(void* review, void*, uint8_t* list, const FString* label, const FString* value,
                                    const FString* teammateValue)
    {
        // The fill clears the list first, then adds its rows in a fixed order, MissionStat[0] to MissionStat[10]
        if (list && Field<uint8_t*>(list, List_ItemsEnd) == Field<uint8_t*>(list, List_ItemsBegin))
            g_row = 0;
        const int row = g_row++;

        if (row <= TimePlayedRow)
        {
            g_addStatRow.thiscall<void>(review, list, label, value, teammateValue);
            if (row == TimePlayedRow)
            {
                const std::wstring name = Localize(L"LOADSAVE", L"DifficultyInfo", L"Localization\\PreGameMenus");
                const std::wstring text = DifficultyText();
                const FString nameString = View(name), textString = View(text), empty{};
                g_addStatRow.thiscall<void>(review, list, &nameString, &textString, &empty);
            }
            return;
        }

        const std::wstring name = Localize(L"MISSIONREVIEW", std::format(L"MissionStat[{}]", row).c_str(), L"Localization\\InGameMenus");
        const FString nameString = View(name);
        g_addStatRow.thiscall<void>(review, list, &nameString, value, teammateValue);
    }
}

FEATURE(PreInit, MissionStatsDifficulty)
{
    if (!bMissionStatsDifficulty)
        return;

    auto addStatRow = hook::pattern("83 EC 18 53 56 8B 74 24 24 85 F6 8B D9 0F 84 DD 00 00 00 57 6A 00 68 ? ? ? ? 8B CE E8 ? ? ? ? 8B 4C 24 2C 8B F8 8D 44 24 0C 50");
    auto localize   = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    if (addStatRow.size() != 1 || localize.size() != 1)
    {
        spdlog::error("MissionStatsDifficulty: pattern not found, not installed");
        return;
    }

    g_localize   = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_addStatRow = safetyhook::create_inline(addStatRow.get_first(0), AddStatRow_Hook);
    spdlog::info("MissionStatsDifficulty: AddStatRow hook at {:08X} {}", reinterpret_cast<uintptr_t>(addStatRow.get_first(0)),
        g_addStatRow ? "installed" : "FAILED");
}

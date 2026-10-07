#include "stdafx.h"
#include "feature.hpp"

// A menu list that refuses a row (disabled or past the end) clears the current row without
// redrawing the row it left. When moving past a disabled row with the keyboard, the previous
// row therefore remained highlighted. On the Controls page, every binding row stayed selected.
// Redraw the row that was left.

constexpr bool bMenuListHighlight = true;

namespace
{
    // Magma list
    constexpr ptrdiff_t List_Current = 0xA8;   // int16, -1 = none

    using RefreshRow_t = void(__thiscall*)(void* list, int row);
    RefreshRow_t g_refreshRow = nullptr;

    SafetyHookInline g_setCurrent{};

    bool __fastcall SetCurrent_Hook(void* list, void*, int row, int force, int scroll)
    {
        auto& current = *reinterpret_cast<int16_t*>(static_cast<uint8_t*>(list) + List_Current);
        const int16_t left = current;

        bool accepted = g_setCurrent.thiscall<bool>(list, row, force, scroll);
        if (!accepted && left >= 0 && current == -1)
            g_refreshRow(list, left);

        return accepted;
    }
}

FEATURE(PreInit, MenuListHighlight)
{
    if (!bMenuListHighlight)
        return;

    auto pattern = hook::pattern("51 53 55 56 8B F1 8B 46 6C 57 66 8B BE A8 00 00 00 66 85 FF 0F 94 C3");
    if (pattern.size() != 1 || *pattern.get_first<uint8_t>(0xC3) != 0xE8)
    {
        spdlog::error("MenuListHighlight: pattern not found, not installed");
        return;
    }

    g_refreshRow = reinterpret_cast<RefreshRow_t>(injector::GetBranchDestination(pattern.get_first(0xC3)).as_int());
    g_setCurrent = safetyhook::create_inline(pattern.get_first(0), SetCurrent_Hook);
    spdlog::info("MenuListHighlight: SetCurrent hook at {:08X} {}", reinterpret_cast<uintptr_t>(pattern.get_first(0)), g_setCurrent ? "installed" : "FAILED");
}

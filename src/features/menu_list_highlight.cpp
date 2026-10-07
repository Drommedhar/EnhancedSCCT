#include "stdafx.h"
#include "feature.hpp"

// Refusing a row (disabled or past the end) clears the current row without redrawing it.
// When navigating past a disabled row, the row that was left therefore remains highlighted.
// Redraw the previous row when the refusal occurs.
// Hook the refusal path instead of the function entry since other features pattern-scan the entry point.

constexpr bool bMenuListHighlight = true;

namespace
{
    // Magma list
    constexpr ptrdiff_t List_Current = 0xA8;   // int16, -1 = none

    using RefreshRow_t = void(__thiscall*)(void* list, int row);
    RefreshRow_t g_refreshRow = nullptr;

    SafetyHookMid g_refuse{};

    // At the store of -1 into the current row, ESI is the list and the current row is still the one being left
    void Refuse_Hook(SafetyHookContext& ctx)
    {
        auto list = reinterpret_cast<uint8_t*>(ctx.esi);
        auto& current = *reinterpret_cast<int16_t*>(list + List_Current);
        const int16_t left = current;
        if (left < 0)
            return;

        current = -1;
        g_refreshRow(list, left);
    }
}

FEATURE(PreInit, MenuListHighlight)
{
    if (!bMenuListHighlight)
        return;

    auto pattern = hook::pattern("5F 66 C7 86 A8 00 00 00 FF FF 5E 5D 32 C0 5B 59 C2 0C 00");
    if (pattern.size() != 1 || *pattern.get_first<uint8_t>(0x44) != 0xE8)
    {
        spdlog::error("MenuListHighlight: pattern not found, not installed");
        return;
    }

    auto refuse = pattern.get_first(1);
    g_refreshRow = reinterpret_cast<RefreshRow_t>(injector::GetBranchDestination(pattern.get_first(0x44)).as_int());
    g_refuse = safetyhook::create_mid(refuse, Refuse_Hook);
    spdlog::info("MenuListHighlight: refusal hook at {:08X} {}", reinterpret_cast<uintptr_t>(refuse), g_refuse ? "installed" : "FAILED");
}

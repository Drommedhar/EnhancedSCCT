#include "stdafx.h"
#include "feature.hpp"


// Add D-pad navigation and map B/Back to Escape in menus
constexpr bool bMenuNavigation = true;

namespace
{
    constexpr int IK_DPadUp    = 0x97;
    constexpr int IK_DPadDown  = 0x98;
    constexpr int IK_DPadLeft  = 0x99;
    constexpr int IK_DPadRight = 0x9A;
    constexpr int IK_Joy2      = 0xC9;   // B
    constexpr int IK_Joy8      = 0xCF;   // Back

    struct MenuKey { int key; int menuKey; };
    constexpr MenuKey kAdded[] = {
        { IK_DPadUp,    VK_UP     },
        { IK_DPadDown,  VK_DOWN   },
        { IK_DPadLeft,  VK_LEFT   },
        { IK_DPadRight, VK_RIGHT  },
        { IK_Joy2,      VK_ESCAPE },
        { IK_Joy8,      VK_ESCAPE },
    };

    SafetyHookInline g_fillMenuKeys{};
    int* g_menuKeys = nullptr;

    void FillMenuKeys_Hook()
    {
        g_fillMenuKeys.ccall<void>();

        auto table = g_menuKeys;
        for (const auto& m : kAdded)
        {
            if (table[m.key] == -1)
                table[m.key] = m.menuKey;
            else
                spdlog::error("MenuNavigation: key {:02X} already maps to {:02X}, left alone", m.key, table[m.key]);
        }

        spdlog::info("MenuNavigation: D-pad, B and Back added to the menu keys");
    }
}

FEATURE(PreInit, MenuNavigation)
{
    if (!bMenuNavigation)
        return;

    auto fillMenuKeys = hook::pattern("68 00 04 00 00 6A FF 68 ? ? ? ? E8 ? ? ? ? BA 26 00 00 00 B9 27 00 00 00");
    if (fillMenuKeys.size() != 1)
    {
        spdlog::error("MenuNavigation: pattern not found, menu keys unchanged");
        return;
    }

    g_menuKeys = *fillMenuKeys.get_first<int*>(8);
    g_fillMenuKeys = safetyhook::create_inline(fillMenuKeys.get_first(0), reinterpret_cast<void*>(FillMenuKeys_Hook));
    spdlog::info("MenuNavigation: hook at {:08X} {}", reinterpret_cast<uintptr_t>(fillMenuKeys.get_first(0)),
        g_fillMenuKeys ? "installed" : "FAILED");
}

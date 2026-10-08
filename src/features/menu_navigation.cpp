#include "stdafx.h"
#include "feature.hpp"


// Add D-pad navigation and map B/Back and the right mouse button to Escape in menus
constexpr bool bMenuNavigation = true;

namespace
{
    constexpr int IK_RightMouse = 0x02;
    constexpr int IK_Escape     = 0x1B;
    constexpr int IK_DPadUp     = 0x97;
    constexpr int IK_DPadDown   = 0x98;
    constexpr int IK_DPadLeft   = 0x99;
    constexpr int IK_DPadRight  = 0x9A;
    constexpr int IK_Joy2       = 0xC9;   // B
    constexpr int IK_Joy8       = 0xCF;   // Back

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
    SafetyHookInline g_pressState{};
    SafetyHookInline g_releaseState{};
    int* g_menuKeys = nullptr;

    // The menus take mouse buttons as clicks on whatever is under the cursor, never through the key table
    int RightClickAsEscape(int key)
    {
        return key == IK_RightMouse ? IK_Escape : key;
    }

    char __fastcall PressState_Hook(void* self, void*, int key, float delta)
    {
        return g_pressState.thiscall<char>(self, RightClickAsEscape(key), delta);
    }

    char __fastcall ReleaseState_Hook(void* self, void*, int key, float delta)
    {
        return g_releaseState.thiscall<char>(self, RightClickAsEscape(key), delta);
    }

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

    auto pressState   = hook::pattern("83 EC 20 55 56 8B F1 8B 6E 40 85 ED 75 0A 5E 33 C0 5D 83 C4 20 C2 08 00");
    auto releaseState = hook::pattern("83 EC 18 53 56 8B F1 8B 5E 40 85 DB 75 0A 5E 33 C0 5B 83 C4 18 C2 08 00");
    if (pressState.size() != 1 || releaseState.size() != 1)
    {
        spdlog::error("MenuNavigation: pattern not found, right-click is not Escape in menus");
        return;
    }

    g_pressState   = safetyhook::create_inline(pressState.get_first(0),   reinterpret_cast<void*>(PressState_Hook));
    g_releaseState = safetyhook::create_inline(releaseState.get_first(0), reinterpret_cast<void*>(ReleaseState_Hook));
    spdlog::info("MenuNavigation: right-click hooks at {:08X} / {:08X} {}", reinterpret_cast<uintptr_t>(pressState.get_first(0)),
        reinterpret_cast<uintptr_t>(releaseState.get_first(0)), g_pressState && g_releaseState ? "installed" : "FAILED");
}

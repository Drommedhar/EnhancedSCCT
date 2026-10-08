#include "stdafx.h"
#include "feature.hpp"


// Add D-pad navigation and map B/Back and the right mouse button to Escape in menus. On the pause menu's own page
// they close it, as Escape does, instead of playing the page's back sound.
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

    constexpr ptrdiff_t Interaction_Menus   = 0x40;
    constexpr ptrdiff_t Page_Id             = 0x14;
    constexpr ptrdiff_t Context_PagesBegin  = 0x04;   // 8-byte entries, the page first
    constexpr ptrdiff_t Context_PagesEnd    = 0x08;
    constexpr size_t    ThrowMenuEventSlot  = 37;   // thiscall(interaction, EMenuEvent, int, int)
    constexpr int       eMenuEvent_Pause    = 6;

    // Magma names every page by the CRC-32 of its name
    constexpr uint32_t Crc32(std::string_view text)
    {
        uint32_t crc = 0xFFFFFFFF;
        for (char c : text)
        {
            crc ^= static_cast<uint8_t>(c);
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
        }
        return ~crc;
    }

    constexpr uint32_t P_Pause = Crc32("P_Pause");
    constexpr uint32_t P_Opsat = Crc32("P_Opsat");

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

    using Context_t   = void*(__thiscall*)(void* menus);
    using TopPage_t   = uint8_t*(__thiscall*)(void* context, char withFocus);
    using ThrowMenu_t = void(__thiscall*)(void* interaction, int menuEvent, int param1, int param2);

    Context_t g_context = nullptr;
    TopPage_t g_topPage = nullptr;

    uint8_t* s_pressPage[256]{};
    bool     s_swallowRelease[256]{};
    bool     s_rightClickStock = false;

    bool IsBackKey(int key)
    {
        return key == IK_RightMouse || key == IK_Joy2 || key == IK_Joy8 || key == IK_Escape;
    }

    uint8_t* Context(void* interaction)
    {
        auto menus = *reinterpret_cast<void**>(static_cast<uint8_t*>(interaction) + Interaction_Menus);
        return menus ? static_cast<uint8_t*>(g_context(menus)) : nullptr;
    }

    uint8_t* TopPage(void* interaction)
    {
        auto context = Context(interaction);
        return context ? g_topPage(context, 0) : nullptr;
    }

    // The OPSAT map pans on a right-button drag, and its pages and popups all sit above P_Opsat
    bool OpsatOpen(void* interaction)
    {
        auto context = Context(interaction);
        if (!context)
            return false;

        auto begin = *reinterpret_cast<uint8_t**>(context + Context_PagesBegin);
        auto end   = *reinterpret_cast<uint8_t**>(context + Context_PagesEnd);
        for (auto entry = begin; begin && entry < end; entry += 8)
        {
            auto page = *reinterpret_cast<uint8_t**>(entry);
            if (page && *reinterpret_cast<uint32_t*>(page + Page_Id) == P_Opsat)
                return true;
        }
        return false;
    }

    // The menus take mouse buttons as clicks on whatever is under the cursor, never through the key table
    int RightClickAsEscape(int key)
    {
        return key == IK_RightMouse ? IK_Escape : key;
    }

    char __fastcall PressState_Hook(void* self, void*, int key, float delta)
    {
        if (!IsBackKey(key))
            return g_pressState.thiscall<char>(self, key, delta);

        auto page = TopPage(self);
        s_pressPage[key] = page;

        if (key == IK_RightMouse && OpsatOpen(self))
        {
            s_rightClickStock = true;
            return g_pressState.thiscall<char>(self, key, delta);
        }
        if (key == IK_RightMouse)
            s_rightClickStock = false;

        if (key != IK_Escape && page && *reinterpret_cast<uint32_t*>(page + Page_Id) == P_Pause)
        {
            auto throwMenuEvent = (*reinterpret_cast<ThrowMenu_t**>(self))[ThrowMenuEventSlot];
            throwMenuEvent(self, eMenuEvent_Pause, 0, 0);
            s_swallowRelease[key] = true;
            return 1;
        }

        return g_pressState.thiscall<char>(self, RightClickAsEscape(key), delta);
    }

    // The release goes to the menus only if the page it was pressed on is still on top: a press can open a menu
    // (Back opens the OPSAT) or leave one, and the new page would take the release as Escape
    char __fastcall ReleaseState_Hook(void* self, void*, int key, float delta)
    {
        if (!IsBackKey(key))
            return g_releaseState.thiscall<char>(self, key, delta);

        if (s_swallowRelease[key])
        {
            s_swallowRelease[key] = false;
            return 1;
        }

        if (key == IK_RightMouse && s_rightClickStock)
        {
            s_rightClickStock = false;
            return g_releaseState.thiscall<char>(self, key, delta);
        }

        if (TopPage(self) != s_pressPage[key])
            return 0;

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

    auto pressState   = hook::pattern("83 EC 20 55 56 8B F1 8B 6E 40 85 ED 75 0A 5E 33 C0 5D 83 C4 20 C2 08 00 53 8B CD E8 ? ? ? ? 8B D8 85 DB 0F 84 ? ? ? ? 6A 00 8B CB E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 8B 46 2C 85 C0 74 04 8B C8");
    auto releaseState = hook::pattern("83 EC 18 53 56 8B F1 8B 5E 40 85 DB 75 0A 5E 33 C0 5B 83 C4 18 C2 08 00");
    if (pressState.size() != 1 || releaseState.size() != 1)
    {
        spdlog::error("MenuNavigation: pattern not found, right-click is not Escape in menus and B/Back do not close the pause menu");
        return;
    }

    // The press handler's own first calls: the menus' input context, then its top page
    g_context = reinterpret_cast<Context_t>(injector::GetBranchDestination(pressState.get_first(0x1B)).as_int());
    g_topPage = reinterpret_cast<TopPage_t>(injector::GetBranchDestination(pressState.get_first(0x2E)).as_int());

    g_pressState   = safetyhook::create_inline(pressState.get_first(0),   reinterpret_cast<void*>(PressState_Hook));
    g_releaseState = safetyhook::create_inline(releaseState.get_first(0), reinterpret_cast<void*>(ReleaseState_Hook));
    spdlog::info("MenuNavigation: back-key hooks at {:08X} / {:08X} {}", reinterpret_cast<uintptr_t>(pressState.get_first(0)),
        reinterpret_cast<uintptr_t>(releaseState.get_first(0)), g_pressState && g_releaseState ? "installed" : "FAILED");
}

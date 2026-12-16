#include "stdafx.h"
#include "feature.hpp"
#include "menu_cursor.hpp"

// The menus' cursor is A_Cursor in system_PC, shared by every menu page. Its image is hidden while controller
// input is active, hiding the cursor on every page. It returns when mouse or keyboard input is used.

constexpr bool bMenuCursor = true;

namespace
{
    constexpr size_t    Menus_GetPackage = 0x34 / sizeof(void*);   // vtable, thiscall(menus, const char* name)
    constexpr ptrdiff_t Area_Children    = 0x08;   // vector of children: begin, end
    constexpr ptrdiff_t Child_Flags      = 0x18;   // bit 0 visible

    // Magma names every area by the CRC-32 of its name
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

    constexpr uint32_t A_Cursor = Crc32("A_Cursor");
    constexpr LONG     MouseSlack = 2;              // pixels the mouse may drift without counting as moved

    using GetPackage_t = void*(__thiscall*)(void* menus, const char* name);
    using FindArea_t   = uint8_t*(__thiscall*)(void* package, uint32_t id);

    SafetyHookInline g_attach{};
    FindArea_t g_findArea = nullptr;
    uint8_t*  g_cursor = nullptr;       // A_Cursor, once a page has been given it
    bool      g_hidden = false;
    POINT     g_mouse{};
    bool      g_mouseKnown = false;
    uint64_t  g_lastMouseInput = 0;

    void Apply(uint8_t* cursor = g_cursor)
    {
        if (!cursor)
            return;

        auto begin = *reinterpret_cast<uint8_t***>(cursor + Area_Children);
        auto end   = *reinterpret_cast<uint8_t***>(cursor + Area_Children + 4);
        for (auto child = begin; begin && child != end; ++child)
        {
            uint8_t& flags = (*child)[Child_Flags];
            flags = static_cast<uint8_t>((flags & ~1) | (g_hidden ? 0 : 1));
        }
    }

    void __fastcall AttachCursor_Hook(void* menus, void*, void* page)
    {
        g_attach.thiscall<void>(menus, page);

        auto getPackage = (*reinterpret_cast<GetPackage_t**>(menus))[Menus_GetPackage];
        auto package = getPackage(menus, "system_PC");
        auto cursor = package ? g_findArea(package, A_Cursor) : nullptr;
        if (cursor != g_cursor)
        {
            g_cursor = cursor;
            spdlog::info("MenuCursor: A_Cursor is {}", static_cast<void*>(cursor));
        }
        Apply();
    }

    void NoteMouse()
    {
        POINT now{};
        if (GetCursorPos(&now))
        {
            const bool moved = std::abs(now.x - g_mouse.x) > MouseSlack || std::abs(now.y - g_mouse.y) > MouseSlack;
            if (g_mouseKnown && moved)
                g_lastMouseInput = GetTickCount64();
            if (!g_mouseKnown || moved)
                g_mouse = now;
            g_mouseKnown = true;
        }

        for (int button : { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON })
            if (GetAsyncKeyState(button) & 0x8000)
                g_lastMouseInput = GetTickCount64();
    }
}

// A co-op mission runs two menus, each with its own system_PC and so its own A_Cursor; the one attached last is not
// always the one drawn, so each menus' own is set as it ticks
void MenuCursor_Tick(void* menus)
{
    if (!g_attach || !menus)
        return;

    auto getPackage = (*reinterpret_cast<GetPackage_t**>(menus))[Menus_GetPackage];
    auto package = getPackage(menus, "system_PC");
    Apply(package ? g_findArea(package, A_Cursor) : nullptr);
}

void MenuCursor_Update(uint64_t lastPadInput)
{
    if (!g_attach)
        return;

    NoteMouse();

    const bool hide = lastPadInput > g_lastMouseInput;
    if (hide == g_hidden)
        return;

    g_hidden = hide;
    Apply();
    spdlog::info("MenuCursor: {}", hide ? "controller in use, cursor hidden" : "mouse in use, cursor shown");
}

void MenuCursor_Suppress(bool suppress)
{
    bool hidden = g_hidden;
    g_hidden |= suppress;
    Apply();
    g_hidden = hidden;
}

bool MenuCursor_Visible()
{
    return !g_hidden;
}

FEATURE(PreInit, MenuCursor)
{
    if (!bMenuCursor)
        return;

    auto attachCursor = hook::pattern("51 8B 01 56 68 ? ? ? ? FF 50 34 8D 4C 24 04 68 ? ? ? ? 51 8B F0 E8 ? ? ? ? 8B 00 83 C4 08 50 8B CE E8 ? ? ? ? 85 C0 5E 74 10 8B 4C 24 08");
    auto findArea     = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
    if (attachCursor.size() != 1 || findArea.size() != 1)
    {
        spdlog::error("MenuCursor: pattern not found, the cursor always shows");
        return;
    }

    auto attach = reinterpret_cast<uintptr_t>(attachCursor.get_first(0));   // thiscall(menus, page), RET 4
    g_findArea  = reinterpret_cast<FindArea_t>(findArea.get_first(0));     // thiscall(package, id), RET 4

    g_attach = safetyhook::create_inline(reinterpret_cast<void*>(attach), reinterpret_cast<void*>(&AttachCursor_Hook));
    if (g_attach)
        spdlog::info("MenuCursor: hook at {:08X} installed; the menu cursor hides while the controller is in use", attach);
    else
        spdlog::error("MenuCursor: hook at {:08X} FAILED", attach);
}

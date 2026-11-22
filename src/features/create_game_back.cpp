#include "stdafx.h"
#include "feature.hpp"

// Coop LAN's CREATE GAME opens the Games List, which then opens Create Game over itself, so backing out of Create
// Game landed on the Games List. Backing out of a Create Game opened that way now closes the Games List too.

constexpr bool bCreateGameBack = true;

namespace
{
    // The Games List's page-shown callback runs on the handler's interface at +8
    constexpr ptrdiff_t Shown_Handler    = -8;
    constexpr ptrdiff_t Shown_Create     = 0x70;   // Create Game handler
    constexpr ptrdiff_t Shown_OpenCreate = 0x80;   // byte, set by Coop LAN's CREATE GAME
    constexpr ptrdiff_t Page_Id          = 0x14;
    constexpr size_t    Slot_Show        = 15;

    using Show_t = void(__thiscall*)(void* handler, bool show);

    SafetyHookInline g_listShown{};
    SafetyHookInline g_back{};
    const uint32_t*  g_listId = nullptr;
    uint8_t*         g_list   = nullptr;   // the Games List under a Create Game opened from Coop LAN
    uint8_t*         g_create = nullptr;

    char __fastcall ListShown_Hook(uint8_t* self, void*, uint8_t* page)
    {
        const bool openCreate = self[Shown_OpenCreate] != 0;
        const char result = g_listShown.thiscall<char>(self, page);

        if (page && *reinterpret_cast<uint32_t*>(page + Page_Id) == *g_listId)
        {
            const bool opened = openCreate && !self[Shown_OpenCreate];
            g_list   = opened ? self + Shown_Handler : nullptr;
            g_create = opened ? *reinterpret_cast<uint8_t**>(self + Shown_Create) : nullptr;
        }
        return result;
    }

    bool __fastcall Back_Hook(uint8_t* self, void*, void* event)
    {
        auto list = self == g_create ? g_list : nullptr;
        const bool closed = g_back.thiscall<bool>(self, event);
        if (closed && list)
        {
            g_list = nullptr;
            g_create = nullptr;
            (*reinterpret_cast<Show_t**>(list))[Slot_Show](list, false);
        }
        return closed;
    }
}

FEATURE(PreInit, CreateGameBack)
{
    if (!bCreateGameBack)
        return;

    auto listShown = hook::pattern("8B 44 24 04 8B 40 14 56 8B F1 3B 05 ? ? ? ? 0F 85 ? ? ? ? E8 ? ? ? ? 85 C0 75 1E 8B 46 0C 8B 48 04 85 C9");
    auto back      = hook::pattern("53 56 8B F1 8B 06 32 DB FF 50 40 84 C0 74 0B 8B 16 6A 00 8B CE FF 52 3C B3 01 8B 46 14 88 58 14");
    if (listShown.size() != 1 || back.size() != 1)
    {
        spdlog::error("CreateGameBack: pattern not found, not installed");
        return;
    }

    g_listId    = *listShown.get_first<const uint32_t*>(12);
    g_listShown = safetyhook::create_inline(listShown.get_first(0), reinterpret_cast<void*>(ListShown_Hook));
    g_back      = safetyhook::create_inline(back.get_first(0), reinterpret_cast<void*>(Back_Hook));
    if (!g_listShown || !g_back)
    {
        spdlog::error("CreateGameBack: a hook failed to install, none installed");
        g_listShown = {};
        g_back = {};
        return;
    }

    spdlog::info("CreateGameBack: backing out of Coop LAN's Create Game returns to Coop LAN");
}

#include "stdafx.h"
#include "feature.hpp"
#include "menu_sounds.hpp"

// The OPSAT's page handler moves its own lists and opens and closes its own pages, so the menus' sound listener
// never hears it: no move thud, no select sound and a silent step back, where the pause menu and the Xbox OPSAT
// have all three. Leaving the OPSAT stays silent, as it is on the Xbox. The message boxes take Up / Down without a
// thud either, and the quit box Alt+F4 opens comes up without the select a click on Exit makes.
constexpr bool bMenuSounds = true;

namespace
{
    constexpr ptrdiff_t Handler_Menus        = 0x18;
    constexpr ptrdiff_t Menus_Interaction    = 0x04;
    constexpr ptrdiff_t Menus_Ready          = 0x08;   // BYTE
    constexpr ptrdiff_t Menus_PlayerIndex    = 0x0C;   // BYTE
    constexpr ptrdiff_t Menus_SoundListener  = 0xCC;
    constexpr ptrdiff_t Listener_ArrowKey    = 0x14;   // BYTE, the next focus change thuds
    constexpr ptrdiff_t Context_PagesBegin   = 0x04;   // 8-byte entries, the page first
    constexpr ptrdiff_t Context_PagesEnd     = 0x08;
    constexpr ptrdiff_t Page_Id              = 0x14;
    constexpr ptrdiff_t Viewport_Players     = 0x64;
    constexpr ptrdiff_t Controller_Pawn      = 0x2B4;
    constexpr ptrdiff_t Interaction_SndBack  = 0x5C;   // m_sndCloseMenu
    constexpr ptrdiff_t Interaction_SndSelect = 0x60;  // m_sndSelect
    constexpr ptrdiff_t Interaction_SndMove  = 0x64;   // m_sndHighlight
    constexpr ptrdiff_t Menus_MessageBoxes   = 0x24;   // what the message box opener runs on
    constexpr uint64_t  QuitBoxDelayMs       = 500;
    constexpr size_t    Audio_PlaySoundSlot  = 0x7C / sizeof(void*);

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

    constexpr uint32_t P_Opsat  = Crc32("P_Opsat");
    constexpr uint32_t P_MsgBox = Crc32("P_MsgBox");
    constexpr uint32_t SubPages[] = { Crc32("P_Goals"), Crc32("P_Notes"), Crc32("P_Datas"), Crc32("P_Equipment"), Crc32("P_Map") };

    using IsTop_t      = bool(__thiscall*)(void* menus, const char* page);
    using GetAudio_t   = void*(__thiscall*)(void* menus);
    using Viewport_t   = uint8_t*(__thiscall*)(void* interaction);
    using FindPlayer_t = uint8_t*(__thiscall*)(void* players, int index);
    using PlaySound_t  = void(__thiscall*)(void* audio, void* actor, void* sound, int slot, int, int, int, int);

    IsTop_t      g_isTop      = nullptr;
    GetAudio_t   g_getAudio   = nullptr;
    Viewport_t   g_viewport   = nullptr;
    FindPlayer_t g_findPlayer = nullptr;

    SafetyHookInline g_opsatKey{};
    SafetyHookInline g_opsatShow{};
    SafetyHookInline g_popPage{};
    SafetyHookInline g_pushPage{};
    SafetyHookInline g_pageKey{};
    SafetyHookMid    g_altF4{};
    SafetyHookMid    g_closeCommand{};
    SafetyHookMid    g_openMessageBox{};

    uint8_t* s_menus = nullptr;
    bool     s_closing = false;
    bool     s_opened = false;
    uint8_t* s_messageBoxMenus = nullptr;
    uint64_t s_windowQuitAt = 0;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    // The listener's own way of playing a menu sound, on the menus' player
    void PlayMenuSound(uint8_t* menus, ptrdiff_t soundOffset)
    {
        auto interaction = menus ? At<uint8_t*>(menus, Menus_Interaction) : nullptr;
        if (!interaction || !At<uint8_t>(menus, Menus_Ready))
            return;

        auto audio = g_getAudio(menus);
        auto viewport = g_viewport(interaction);
        auto players = viewport ? At<void*>(viewport, Viewport_Players) : nullptr;
        auto controller = players ? g_findPlayer(players, At<uint8_t>(menus, Menus_PlayerIndex)) : nullptr;
        if (!audio || !controller)
            return;

        auto playSound = (*reinterpret_cast<PlaySound_t**>(audio))[Audio_PlaySoundSlot];
        playSound(audio, At<void*>(controller, Controller_Pawn), At<void*>(interaction, soundOffset), 3, 0, 0, 0, 0);
    }

    uint32_t TopPageId(void* context)
    {
        auto begin = At<uint8_t*>(context, Context_PagesBegin);
        auto end = At<uint8_t*>(context, Context_PagesEnd);
        if (!begin || end == begin)
            return 0;

        auto page = *reinterpret_cast<uint8_t**>(end - 8);
        return page ? At<uint32_t>(page, Page_Id) : 0;
    }

    bool IsSubPage(uint32_t id)
    {
        for (uint32_t page : SubPages)
            if (page == id)
                return true;
        return false;
    }

    char __fastcall OpsatKey_Hook(void* self, void*, void* area, int* record)
    {
        auto menus = At<uint8_t*>(self, Handler_Menus);
        auto listener = menus ? At<uint8_t*>(menus, Menus_SoundListener) : nullptr;
        int code = record ? record[0] : -1;
        s_menus = menus;

        bool onMap = menus && g_isTop(menus, "P_Map");
        bool arrow = code >= VK_LEFT && code <= VK_DOWN;

        // Set as the listener's own key notice would; the focus change it waits for clears it
        if (listener && !onMap && (code == VK_UP || code == VK_DOWN))
            At<uint8_t>(listener, Listener_ArrowKey) = 1;

        // Enter on an item of a page; opening a page plays its own select in PushPage_Hook, and a goal plays the
        // listener's own
        bool select = code == VK_RETURN && menus && !onMap && !g_isTop(menus, "P_Opsat") && !g_isTop(menus, "P_Goals");
        s_opened = false;
        char handled = g_opsatKey.thiscall<char>(self, area, record);

        if (select && !s_opened)
            PlayMenuSound(menus, Interaction_SndSelect);

        // The map zooms and steps on the game's bindings for these keys; taken here (the menus' consumed byte the
        // handler wrote is left alone, so the game still gets them) the menus no longer move focus and thud
        if (onMap && arrow)
            return 1;
        return handled;
    }

    // Closing the OPSAT from a sub-page pops that page first; it is not a step back
    void __fastcall OpsatShow_Hook(void* self, void*, int show)
    {
        s_menus = At<uint8_t*>(self, Handler_Menus);
        s_closing = !static_cast<uint8_t>(show);
        g_opsatShow.thiscall<void>(self, show);
        s_closing = false;
    }

    // Any way into a page from the OPSAT's own (Enter, A, a click on its header)
    void __fastcall PushPage_Hook(void* context, void*, void* page, int replace, int level)
    {
        uint32_t before = TopPageId(context);
        g_pushPage.thiscall<void>(context, page, replace, level);

        if (before == P_Opsat && IsSubPage(TopPageId(context)))
        {
            s_opened = true;
            PlayMenuSound(s_menus, Interaction_SndSelect);
        }
    }

    void __fastcall PopPage_Hook(void* context, void*, int all, int level)
    {
        uint32_t before = TopPageId(context);
        g_popPage.thiscall<void>(context, all, level);

        if (!s_closing && IsSubPage(before) && TopPageId(context) == P_Opsat)
            PlayMenuSound(s_menus, Interaction_SndBack);
    }

    // The game window's Alt+F4 and Close both ask the menus for the quit box
    void WindowQuit(SafetyHookContext&)
    {
        s_windowQuitAt = GetTickCount64();
    }

    void OpenMessageBox(SafetyHookContext& ctx)
    {
        s_messageBoxMenus = reinterpret_cast<uint8_t*>(ctx.ecx) - Menus_MessageBoxes;
        if (s_windowQuitAt && GetTickCount64() - s_windowQuitAt < QuitBoxDelayMs)
            PlayMenuSound(s_messageBoxMenus, Interaction_SndSelect);
        s_windowQuitAt = 0;
    }

    // Every key the top page's focused area gets; a message box's Yes / No move without telling the listener
    char __fastcall PageKey_Hook(void* page, void*, int* record)
    {
        int code = record ? record[0] : -1;
        if ((code == VK_UP || code == VK_DOWN) && s_messageBoxMenus && At<uint32_t>(page, Page_Id) == P_MsgBox)
            PlayMenuSound(s_messageBoxMenus, Interaction_SndMove);

        return g_pageKey.thiscall<char>(page, record);
    }
}

void MenuSounds_Play(uint8_t* menus, ptrdiff_t soundOffset)
{
    if (g_getAudio)
        PlayMenuSound(menus, soundOffset);
}

FEATURE(PreInit, MenuSounds)
{
    if (!bMenuSounds)
        return;

    auto opsatKey  = hook::pattern("51 53 56 57 8B 7C 24 18 8B 47 0C 8B F1 8B 48 04 33 DB 3B CB 89 5C 24 0C 74 04 8B 00 EB 05 B8 ? ? ? ? 68 ? ? ? ? 50 E8 ? ? ? ? 83 C4 08 85 C0 0F 85 ? ? ? ? 8B 4E 18 68 ? ? ? ? E8 ? ? ? ? 84 C0 74 19 53 8B CE E8");
    auto opsatShow = hook::pattern("56 8B F1 8B 46 3C 85 C0 0F 84 ? ? ? ? 8B 46 18 33 C9 8A 48 0C 51 8B 48 04 E8 ? ? ? ? 8B 48 64 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 8A 44 24 08 84 C0 0F 84");
    auto popPage   = hook::pattern("83 EC 0C 53 55 56 57 8B F1 C6 44 24 13 00 8B FF 8B 46 04 85 C0 75 04 33 C9 EB 08 8B 4E 08 2B C8 C1 F9 03 8D 69 FF");
    auto pushPage  = hook::pattern("83 EC 08 53 56 8B F1 8B 4E 04 85 C9 57 75 04 33 FF EB 20 8B 7E 08 2B F9 C1 FF 03 85 FF 7E 14 8D 44 F9 FD");
    auto select    = hook::pattern("56 57 8B F9 8B 77 10 8A 46 08 84 C0 74 79 8B 4E 04 85 C9 74 72 E8 ? ? ? ? 85 C0 74 69 8B 4E 04 85 C9 74 07 E8 ? ? ? ? EB 02 33 C0 8B 48 48 85 C9 74 52 8B 44 24 0C 8B 48 08 8B 11 FF 52 0C 83 F8 0C 74 41 8B 4F 10 E8 ? ? ? ? 8B F0 8B 47 10 8B 78 04 33 C9 8A 48 0C 51 8B CF E8 ? ? ? ? 8B 48 64 E8 ? ? ? ? 8B 4F 60 8B 80 B4 02 00 00 8B 16");
    auto pageKey    = hook::pattern("56 8B F1 8B 46 24 85 C0 74 3C 53 50 32 DB E8 ? ? ? ? 83 C4 04 84 C0 74 09 8B 46 24 F6 40 4C 02 74 15");
    auto altF4      = hook::pattern("8B 4E 30 85 C9 6A 00 74 11 8B 11 6A 00 6A 28");
    auto closeCmd   = hook::pattern("8B 16 8B CE FF 92 90 00 00 00 85 C0 8B 76 30 6A 00 8B CE 75 1B");
    auto messageBox = hook::pattern("56 8B F1 8A 46 30 84 C0 75 06 32 C0 5E C2 2C 00 8B 0D ? ? ? ? 8B 01 53 55 57 68 ? ? ? ? 6A 44 FF 10 85 C0 8B 5C");
    if (opsatKey.size() != 1 || opsatShow.size() != 1 || popPage.size() != 1 || pushPage.size() != 1 || select.size() != 1 ||
        pageKey.size() != 1 || altF4.size() != 1 || closeCmd.size() != 1 || messageBox.size() != 1)
    {
        spdlog::error("MenuSounds: pattern not found, not installed");
        return;
    }

    // The OPSAT handler's own page test, and the listener's select sound's three calls: audio, viewport, player
    g_isTop      = reinterpret_cast<IsTop_t>(injector::GetBranchDestination(opsatKey.get_first(0x41)).as_int());
    g_getAudio   = reinterpret_cast<GetAudio_t>(injector::GetBranchDestination(select.get_first(0x49)).as_int());
    g_viewport   = reinterpret_cast<Viewport_t>(injector::GetBranchDestination(select.get_first(0x5E)).as_int());
    g_findPlayer = reinterpret_cast<FindPlayer_t>(injector::GetBranchDestination(select.get_first(0x66)).as_int());

    g_opsatKey  = safetyhook::create_inline(opsatKey.get_first(0),  reinterpret_cast<void*>(OpsatKey_Hook));
    g_opsatShow = safetyhook::create_inline(opsatShow.get_first(0), reinterpret_cast<void*>(OpsatShow_Hook));
    g_popPage   = safetyhook::create_inline(popPage.get_first(0),   reinterpret_cast<void*>(PopPage_Hook));
    g_pushPage  = safetyhook::create_inline(pushPage.get_first(0),  reinterpret_cast<void*>(PushPage_Hook));
    g_pageKey        = safetyhook::create_inline(pageKey.get_first(0), reinterpret_cast<void*>(PageKey_Hook));
    g_altF4          = safetyhook::create_mid(altF4.get_first(0), WindowQuit);
    g_closeCommand   = safetyhook::create_mid(closeCmd.get_first(0), WindowQuit);
    g_openMessageBox = safetyhook::create_mid(messageBox.get_first(0), OpenMessageBox);

    spdlog::info("MenuSounds: message box hooks at {:08X} / {:08X}, quit at {:08X} / {:08X} {}",
        reinterpret_cast<uintptr_t>(pageKey.get_first(0)), reinterpret_cast<uintptr_t>(messageBox.get_first(0)),
        reinterpret_cast<uintptr_t>(altF4.get_first(0)), reinterpret_cast<uintptr_t>(closeCmd.get_first(0)),
        g_pageKey && g_altF4 && g_closeCommand && g_openMessageBox ? "installed" : "FAILED");
    spdlog::info("MenuSounds: OPSAT hooks at {:08X} / {:08X} / {:08X} / {:08X} {}", reinterpret_cast<uintptr_t>(opsatKey.get_first(0)),
        reinterpret_cast<uintptr_t>(opsatShow.get_first(0)), reinterpret_cast<uintptr_t>(popPage.get_first(0)),
        reinterpret_cast<uintptr_t>(pushPage.get_first(0)), g_opsatKey && g_opsatShow && g_popPage && g_pushPage ? "installed" : "FAILED");
}

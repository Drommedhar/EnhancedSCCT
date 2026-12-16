#include "stdafx.h"
#include "feature.hpp"
#include "game_ui.hpp"

// A map whose briefing lists no characters opens straight on its loadout page, as if LOADOUT had been clicked.
// That loadout has no way back to the empty briefing, its back button is hidden and Back does nothing.

constexpr bool bSkipEmptyBriefing = true;

namespace
{
    constexpr ptrdiff_t Briefing_Listener = 0x08;   // receives the page's clicks; slot 3 is the click handler
    constexpr ptrdiff_t Briefing_Return   = 0x10;   // what the loadout reports to when accepted
    constexpr ptrdiff_t Briefing_Page     = 0x20;   // P_Briefing
    constexpr ptrdiff_t Briefing_List     = 0x24;   // Lst_Perso
    constexpr ptrdiff_t Briefing_Loadout  = 0x44;   // the loadout page's handler, made by the LOADOUT click
    constexpr ptrdiff_t List_ItemsBegin   = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd     = 0x70;
    constexpr ptrdiff_t Briefing_Closing  = 0x49;
    constexpr ptrdiff_t Briefing_Autoplay = 0x4C;   // set as the page activates; the tick then voices each speaker in turn
    constexpr ptrdiff_t Briefing_Speaker  = 0x50;   // the speaker whose line plays
    constexpr ptrdiff_t Tick_SpeakCall    = 0x1BB;  // the tick's call that voices the current speaker
    constexpr ptrdiff_t Briefing_Sound    = 0x14;   // holds the audio object the speak call plays the line on
    constexpr ptrdiff_t Speak_AudioCall   = 0x1BF;  // the speak call's own call that fetches that audio object
    constexpr size_t    Audio_Stop        = 0x9C / 4;  // audio->Stop(slot), which the speak call runs first
    constexpr int       Voice_Slot        = 3;
    constexpr ptrdiff_t Loadout_Page      = 0x2C;   // P_LoadOut
    constexpr ptrdiff_t Loadout_Return    = 0x80;
    constexpr ptrdiff_t Page_Children     = 0x08;   // begin, end
    constexpr ptrdiff_t Page_Id           = 0x14;
    constexpr ptrdiff_t Page_Flags        = 0x20;   // bit 1 active
    constexpr ptrdiff_t Child_Flags       = 0x18;   // bit 0 visible
    constexpr size_t    Listener_Click    = 3;

    // Magma names every element by the CRC-32 of its name in the .mgm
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

    constexpr uint32_t P_Briefing = Crc32("P_Briefing");
    constexpr uint32_t B_LoadOut  = Crc32("B_LoadOut");
    constexpr uint32_t B_Back     = Crc32("B_Back");

    // What a click handler reads of the event: the clicked element's id
    struct Event
    {
        uint32_t unknown;
        uint32_t id;
        void*    element;
    };

    constexpr ptrdiff_t Listener_Menus = 0x10;      // the menus' sound listener's

    using Click_t      = bool(__thiscall*)(void* listener, Event* event);
    using Speak_t      = int(__thiscall*)(uint8_t* briefing);   // stops the voice slot, plays the current speaker's line
    using Audio_t      = uint8_t*(__thiscall*)(uint8_t* holder);
    using Stop_t       = void(__thiscall*)(uint8_t* audio, int slot);
    using IsTop_t      = bool(__thiscall*)(void* menus, const char* page);
    using FindChild_t  = uint8_t*(__thiscall*)(void* area, uint32_t id);
    using SetEnabled_t = void(__thiscall*)(void* button, bool enabled);

    SafetyHookInline g_open{};
    SafetyHookInline g_tick{};
    SafetyHookInline g_back{};
    SafetyHookInline g_closeSound{};
    IsTop_t      g_isTop = nullptr;
    FindChild_t  g_findChild = nullptr;
    SetEnabled_t g_setEnabled = nullptr;
    Speak_t      g_speak = nullptr;
    Audio_t      g_audio = nullptr;
    uint8_t* g_voiced = nullptr;       // the briefing whose speaker line was last played
    bool g_speaking = false;           // a line of ours may still be playing
    int g_voice = -1;
    uint8_t* g_pending = nullptr;      // an empty briefing waiting to be shown in full
    uint8_t* g_skipped = nullptr;      // the briefing whose loadout cannot go back

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // A level load rebuilds the pages, so the next map's loadout has its button again
    void HideBack(uint8_t* child)
    {
        Field<uint8_t>(child, Child_Flags) &= ~1;
        g_setEnabled(child, false);
    }

    // The briefing can be freed without being closed, so a pointer to it is only ever compared
    void __fastcall Open_Hook(uint8_t* briefing, void*, uint32_t show, void* map)
    {
        g_pending = nullptr;
        g_skipped = nullptr;
        if (show & 0xFF) g_voiced = nullptr;

        g_open.thiscall<void>(briefing, show, map);
        GameUI::Briefing(briefing, (show & 0xFF) != 0, map);

        auto list = Field<uint8_t*>(briefing, Briefing_List);
        if (!(show & 0xFF) || !list || Field<uint8_t*>(list, List_ItemsBegin) != Field<uint8_t*>(list, List_ItemsEnd))
            return;

        // The page stays on the stack, as its tick closes it after ACCEPT, but shows nothing
        auto page = Field<uint8_t*>(briefing, Briefing_Page);
        auto begin = page ? Field<uint8_t**>(page, Page_Children) : nullptr;
        auto end   = page ? Field<uint8_t**>(page, Page_Children + 4) : nullptr;
        for (auto child = begin; begin && child != end; ++child)
            if (*child)
                Field<uint8_t>(*child, Child_Flags) &= ~1;
        g_pending = briefing;
    }

    // The page takes focus as it comes in, so the click waits for its first tick, as a player's would
    void OpenLoadout(uint8_t* briefing, bool presented)
    {
        auto listener = briefing + Briefing_Listener;
        auto click = (*reinterpret_cast<Click_t**>(listener))[Listener_Click];
        Event event{ 0, B_LoadOut, nullptr };
        click(listener, &event);

        auto loadout = Field<uint8_t*>(briefing, Briefing_Loadout);
        if (!loadout || Field<uint8_t*>(loadout, Loadout_Return) != briefing + Briefing_Return)
        {
            if (presented) GameUI::Cancel();
            spdlog::error("SkipEmptyBriefing: the LOADOUT click did not open the loadout page");
            return;
        }

        if (presented)
        {
            GameUI::Opened(loadout);
            return;
        }

        g_skipped = briefing;
        auto page = Field<uint8_t*>(loadout, Loadout_Page);
        auto back = page ? g_findChild(page, B_Back) : nullptr;
        if (back)
            HideBack(back);
        spdlog::info("SkipEmptyBriefing: no briefing characters, loadout opened{}", back ? "" : " (no back button found)");
    }

    void Speak(uint8_t* briefing)
    {
        const int wanted = GameUI::Speaker();
        auto list = Field<uint8_t*>(briefing, Briefing_List);
        if (!g_speak || wanted < 0 || !list || (briefing == g_voiced && wanted == g_voice)) return;
        auto begin = Field<uint8_t*>(list, List_ItemsBegin), end = Field<uint8_t*>(list, List_ItemsEnd);
        if (!begin || end <= begin || wanted >= (end - begin) / 0x3C) return;
        Field<int32_t>(briefing, Briefing_Speaker) = wanted;
        g_speak(briefing);
        Field<uint32_t>(briefing, Briefing_Autoplay) = 0;
        g_voiced = briefing;
        g_voice = wanted;
        g_speaking = true;
        spdlog::info("SkipEmptyBriefing: our briefing shows speaker {}, its voice line plays", wanted);
    }

    // Our briefing ended (skipped, or its loadout confirmed): the line still playing stops with it.
    void Silence(uint8_t* briefing)
    {
        g_speaking = false;
        auto holder = Field<uint8_t*>(briefing, Briefing_Sound);
        auto audio = holder && g_audio ? g_audio(holder) : nullptr;
        if (!audio) return;
        (*reinterpret_cast<Stop_t**>(audio))[Audio_Stop](audio, Voice_Slot);
        spdlog::info("SkipEmptyBriefing: our briefing ended, its voice line stops");
    }

    bool __fastcall Tick_Hook(uint8_t* briefing, void*, uint8_t* page, float delta)
    {
        // Our briefing is on screen while this page waits underneath it, never shown. Its own sequence stays off
        // (it would move on to the next speaker by itself); it voices the speaker our page shows instead, and a
        // new speaker cuts the line before.
        const bool hidden = GameUI::WaitingForChoice();
        if (hidden) Field<uint32_t>(briefing, Briefing_Autoplay) = 0;
        const bool result = g_tick.thiscall<bool>(briefing, page, delta);
        if (hidden) Field<uint32_t>(briefing, Briefing_Autoplay) = 0;
        if (hidden) Speak(briefing);

        // A LOADOUT click of the player's own leaves nothing to do
        const bool presented = GameUI::Ready(briefing);
        if (((briefing == g_pending && !GameUI::WaitingForChoice()) || presented) && page && Field<uint32_t>(page, Page_Id) == P_Briefing && (Field<uint8_t>(page, Page_Flags) & 2) &&
            !Field<uint8_t>(briefing, Briefing_Closing))
        {
            g_pending = nullptr;
            if (!Field<uint8_t*>(briefing, Briefing_Loadout))
                OpenLoadout(briefing, presented);
            else if (presented)
                GameUI::Cancel();
        }
        // The choice made (or the wait over), the line still playing stops in this same tick.
        if (g_speaking && briefing == g_voiced && (!GameUI::WaitingForChoice() || GameUI::Speaker() < 0)) Silence(briefing);
        return result;
    }

    // The back button and Escape both end here, it takes the click event (RET 4)
    bool __fastcall Back_Hook(uint8_t* loadout, void*, void* event)
    {
        if (g_skipped && Field<uint8_t*>(loadout, Loadout_Return) == g_skipped + Briefing_Return)
        {
            spdlog::info("SkipEmptyBriefing: back refused");
            return false;
        }
        return g_back.thiscall<bool>(loadout, event);
    }

    // The menus' back sound, which Escape plays before the loadout is asked to go back
    bool __fastcall CloseSound_Hook(uint8_t* listener, void*, void* event)
    {
        if (g_skipped && g_isTop(Field<uint8_t*>(listener, Listener_Menus), "P_LoadOut"))
            return false;
        return g_closeSound.thiscall<bool>(listener, event);
    }
}

FEATURE(PreInit, SkipEmptyBriefing)
{
    if (!bSkipEmptyBriefing)
        return;

    auto open       = hook::pattern("83 EC 0C 56 57 8B 7C 24 1C 83 EC 0C 8B F1 8B CC 57 E8 ? ? ? ? 8D 44 24 14 50 E8 ? ? ? ? 83 C4 10 50 8D 4E 38 E8");
    auto tick       = hook::pattern("83 EC 1C 53 55 56 57 8B 7C 24 30 68 ? ? ? ? 57 8B F1 E8 ? ? ? ? 83 C4 08 85 C0 0F 84 ? ? ? ? F6 47 20 02 0F 84 ? ? ? ? 8A 46 48 33 DB 3A C3 74 0F 8D 46 44 50");
    auto back       = hook::pattern("56 8B F1 8B 46 10 C6 40 14 01 8B 4E 10 68 ? ? ? ? E8 ? ? ? ? 84 C0 75 11 8B 4E 10 68 ? ? ? ? E8 ? ? ? ? 84 C0 74 5D 57 8B BE 80");
    auto closeSound = hook::pattern("56 57 8B F9 8B 77 10 8A 46 08 84 C0 0F 84 ? ? ? ? 8B 4E 04 85 C9 0F 84 ? ? ? ? E8 ? ? ? ? 85 C0 74 7B 8B 4E 04 85 C9 74 07 E8");
    auto findChild  = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto setEnabled = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
    if (open.size() != 1 || tick.size() != 1 || back.size() != 1 || closeSound.size() != 1 || findChild.size() != 1 || setEnabled.size() != 1)
    {
        spdlog::error("SkipEmptyBriefing: pattern not found (open {}, tick {}, back {}, close sound {}, find child {}, set enabled {}), not installed",
            open.size(), tick.size(), back.size(), closeSound.size(), findChild.size(), setEnabled.size());
        return;
    }

    // The back function's own page test
    g_isTop      = reinterpret_cast<IsTop_t>(injector::GetBranchDestination(back.get_first(0x12)).as_int());
    g_findChild  = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_setEnabled = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));
    // The voice call inside the tick; its target must start like the speaker function (sub esp,20h; push esi; mov esi,ecx)
    auto speakCall = static_cast<uint8_t*>(tick.get_first(Tick_SpeakCall));
    auto speak = *speakCall == 0xE8 ? reinterpret_cast<uint8_t*>(injector::GetBranchDestination(speakCall).as_int()) : nullptr;
    constexpr uint8_t SpeakStart[] = { 0x83, 0xEC, 0x20, 0x56, 0x8B, 0xF1 };
    if (speak && std::memcmp(speak, SpeakStart, sizeof SpeakStart) == 0 && speak[Speak_AudioCall] == 0xE8)
    {
        g_speak = reinterpret_cast<Speak_t>(speak);
        g_audio = reinterpret_cast<Audio_t>(injector::GetBranchDestination(speak + Speak_AudioCall).as_int());
    }
    else spdlog::warn("SkipEmptyBriefing: speaker voice call not found, our briefing stays silent");

    g_open = safetyhook::create_inline(open.get_first(0), reinterpret_cast<void*>(&Open_Hook));
    g_tick = safetyhook::create_inline(tick.get_first(0), reinterpret_cast<void*>(&Tick_Hook));
    g_back = safetyhook::create_inline(back.get_first(0), reinterpret_cast<void*>(&Back_Hook));
    g_closeSound = safetyhook::create_inline(closeSound.get_first(0), reinterpret_cast<void*>(&CloseSound_Hook));
    if (!g_open || !g_tick || !g_back || !g_closeSound)
    {
        spdlog::error("SkipEmptyBriefing: hook FAILED (open {}, tick {}, back {}, close sound {}), not installed",
            static_cast<bool>(g_open), static_cast<bool>(g_tick), static_cast<bool>(g_back), static_cast<bool>(g_closeSound));
        g_open = {};
        g_tick = {};
        g_back = {};
        g_closeSound = {};
        return;
    }
    spdlog::info("SkipEmptyBriefing: installed");
}

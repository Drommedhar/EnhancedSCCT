#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"
#include "scct_globals.hpp"

#include <cmath>
#include <d3d9.h>

// Stock co-op drops the loading screen as soon as the map loads, letting the first player start immediately.
// When enabled, the world stays paused until both players press a key. Each press is sent through the co-op message
// stream using a value stock never sends. Both machines resume once they receive both presses in the same
// order, applying the pause to every player controller just as the co-op pause menu does, keeping both
// simulations synchronized.

constexpr bool bCoopLoadingReady = true;

namespace
{
    constexpr ptrdiff_t Engine_bOnline      = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer = 0xA8;
    constexpr ptrdiff_t Engine_Client       = 0x44;
    constexpr ptrdiff_t Client_Viewports    = 0x2C;
    constexpr ptrdiff_t Viewport_Actor      = 0x30;
    constexpr ptrdiff_t Actor_Level         = 0x78;
    constexpr ptrdiff_t Level_bIsStartMenu  = 0x758;
    constexpr ptrdiff_t Level_Game          = 0x5D0;
    constexpr ptrdiff_t Game_PlayerList     = 0x2E0;   // TArray<PlayerController>
    constexpr size_t    Object_ProcessEvent = 4;       // vtable slot
    constexpr size_t    Interaction_SavingScreen = 0xA0 / 4;
    constexpr size_t    Device_DrawTile     = 0x124 / 4;
    constexpr size_t    Audio_Update        = 0x6C / 4;
    constexpr uint8_t   StartMenuMask       = 0x08;

    constexpr ptrdiff_t Screen_Page      = 0x04;
    constexpr ptrdiff_t Screen_Events    = 0x08;   // the page's event handler interface
    constexpr ptrdiff_t Screen_KeyArmed  = 0x5D;
    constexpr ptrdiff_t Screen_PressKey  = 0x4C;   // T_PressKey's instance
    constexpr ptrdiff_t Instance_Element = 0x08;
    constexpr ptrdiff_t Event_Element    = 0x04;
    constexpr size_t    Screen_Show      = 6;
    constexpr size_t    Screen_Done      = 7;
    constexpr size_t    Screen_Visible   = 3;
    constexpr size_t    RenDev_Present   = 60;
    constexpr ptrdiff_t RenDev_Direct3D  = 0x4D3C;
    constexpr ptrdiff_t RenDev_SizeX     = 0x46C0;
    constexpr ptrdiff_t RenDev_SizeY     = 0x46C4;

    // The load bar as the load draws it, full, in 640x480 page units
    constexpr float     BarLeft = 56.0f, BarTop = 355.0f, BarWidth = 259.0f, BarHeight = 4.0f;
    constexpr D3DCOLOR  BarColor = D3DCOLOR_COLORVALUE(0.8157f, 0.8902f, 0.6863f, 1.0f);
    constexpr size_t    Events_Slots[]   = { 6, 8 };


    constexpr int       Msg_Pause   = 3;
    constexpr int       MenuEvent_QueryQuit = 0x28;
    constexpr int32_t   ReadyValue  = 2;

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

    constexpr uint32_t T_PressKey = Crc32("T_PressKey");
    constexpr size_t   MaxPlayers = 4;

    constexpr float    SilentDb   = -96.0f;   // the game's own fade-out level
    // Keys pressed in the first frames after a co-op load never come back through the lockstep, so the prompt
    // waits until a press would count
    constexpr int      ArmFrames  = 60;
    // As the co-op training box: once one player is ready, the other is made ready when this runs out
    constexpr float    WaitSeconds = 30.0f;

    struct PauseGameParms { int32_t bPause, bPauseAllSounds, result; };

    using Show_t      = void(__thiscall*)(uint8_t* screen, bool show, bool waitKey);
    using Done_t      = void(__thiscall*)(uint8_t* screen, bool done);
    using Event_t     = bool(__thiscall*)(uint8_t* events, const uint8_t* event, int arg);
    using FindFunction_t = void*(__thiscall*)(uint8_t* object, int32_t name, int global);
    using ProcessEvent_t = void(__thiscall*)(uint8_t* object, void* function, void* parms, void* result);
    using StopInput_t    = void(__thiscall*)(uint8_t* controller);
    using SavingScreen_t = void(__thiscall*)(void* interaction, int show, void* message, int arg);
    using AudioUpdate_t  = void(__thiscall*)(void* audio, void* viewport);
    using Present_t      = void(__thiscall*)(uint8_t* renDev, uint8_t* viewport, int force);
    using Visible_t      = bool(__thiscall*)(void* screen);
    using DrawTile_t     = void(__thiscall*)(void* device, int a1, int a2, float a3, float a4, int a5, int a6,
                                             float a7, float a8, float a9, float a10, float a11);
    using MasterLevel_t  = void(__cdecl*)(float db, float fadeSeconds, int unknown);
    using SendPause_t = int(__cdecl*)(int value);
    using SyncEvent_t = void(__thiscall*)(void* hud, int subtype, const uint8_t* message);
    using SetText_t   = void(__cdecl*)(void* page, uint32_t element, const wchar_t* section, const wchar_t* key, const wchar_t* package, int flag);
    using RawText_t   = void(__thiscall*)(void* element, const wchar_t* text);
    using Localize_t  = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                 const wchar_t* language, int unknown, int optional);

    enum class State { Idle, Loading, Holding };

    Show_t      g_show = nullptr;
    Done_t      g_done = nullptr;
    Event_t     g_event[std::size(Events_Slots)]{};
    FindFunction_t g_findFunction  = nullptr;
    const int32_t* g_pauseGameName = nullptr;
    StopInput_t    g_stopInputPush = nullptr;
    StopInput_t    g_stopInputPop  = nullptr;
    AudioUpdate_t  g_audioUpdate   = nullptr;
    Present_t      g_present       = nullptr;
    uintptr_t*     g_presentSlot   = nullptr;
    SafetyHookInline g_notifyMenu{};
    bool           g_savingHidden  = false;   // the warm-up's show was skipped, so its hide is too
    MasterLevel_t  g_masterLevel   = nullptr;
    SendPause_t g_sendPause = nullptr;
    SetText_t   g_setText   = nullptr;
    RawText_t   g_rawText   = nullptr;
    Localize_t  g_localize  = nullptr;
    const uint32_t* g_eventsCatcher = nullptr;   // the page's catch-all button
    SyncEvent_t g_syncEvent = nullptr;

    State    g_state  = State::Idle;
    uint8_t* g_screen = nullptr;
    uint8_t  g_ready  = 0;      // bit per co-op role, 1 host and 2 joiner
    bool     g_sent   = false;
    uint8_t* g_stopped[MaxPlayers]{};   // the controllers whose input the hold stopped
    int      g_holdFrames = 0;
    float     g_waitLeft  = -1.0f;   // seconds, counting once either player is ready
    int       g_waitShown = -1;
    ULONGLONG g_waitTick  = 0;

    template <typename T>
    T Field(const void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
    }

    bool IsNetSession()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        return engine && Field<int>(engine, Engine_bMultiplayer) && Field<int>(engine, Engine_bOnline);
    }

    uint8_t* LocalController()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto client = engine ? Field<uint8_t*>(engine, Engine_Client) : nullptr;
        auto viewports = client ? Field<uint8_t**>(client, Client_Viewports) : nullptr;
        auto viewport = viewports ? viewports[0] : nullptr;
        return viewport ? Field<uint8_t*>(viewport, Viewport_Actor) : nullptr;
    }

    void SetPrompt(uint8_t* screen, const wchar_t* key)
    {
        g_setText(Field<void*>(screen, Screen_Page), T_PressKey, L"Loading", key, L"Localization\\PreGame_PC", 1);
    }

    void StartWait()
    {
        if (g_waitLeft >= 0.0f)
            return;
        g_waitLeft  = WaitSeconds;
        g_waitShown = -1;
        g_waitTick  = GetTickCount64();
    }

    void SendReady()
    {
        if (g_sent)
            return;
        g_sent = true;
        g_sendPause(ReadyValue);
        StartWait();
        spdlog::info("CoopLoadingReady: local player ready");
    }

    // The ready player sees the seconds left, as the training box shows them
    void WaitTick(uint8_t* screen)
    {
        if (g_waitLeft < 0.0f)
            return;
        const ULONGLONG now = GetTickCount64();
        g_waitLeft = std::max(0.0f, g_waitLeft - (now - g_waitTick) / 1000.0f);
        g_waitTick = now;
        if (g_waitLeft <= 0.0f && !g_sent)
        {
            spdlog::info("CoopLoadingReady: the teammate is ready and {} s passed", WaitSeconds);
            SendReady();
        }

        auto instance = Field<uint8_t*>(screen, Screen_PressKey);
        auto element  = instance ? Field<void*>(instance, Instance_Element) : nullptr;
        const int seconds = static_cast<int>(g_waitLeft);
        if (!g_sent || !element || seconds == g_waitShown)
            return;
        g_waitShown = seconds;
        const wchar_t* waiting = g_localize(L"Loading", L"CoopWaiting", L"Localization\\PreGame_PC", nullptr, 0, 1);
        wchar_t text[128];
        swprintf_s(text, L"%s ( %i )", waiting ? waiting : L"", seconds);
        g_rawText(element, text);
    }

    // The event wrapper the pause menu uses leaves bPauseAllSounds false, which keeps the level's ambience playing
    void PauseGame(uint8_t* controller, bool pause)
    {
        PauseGameParms parms{ pause, true, 0 };
        auto function = g_findFunction(controller, *g_pauseGameName, 0);
        auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(controller));
        reinterpret_cast<ProcessEvent_t>(vtable[Object_ProcessEvent])(controller, function, &parms, nullptr);
    }

    // The load draws its bar straight into the frame, and solo's held screen keeps it because the world is not
    // drawn under the page. The world is drawn during this hold, so the bar is redrawn full at every present.
    
    // The device's size is used rather than the viewport's, since in co-op these values switch to the partner's 
    // screen while their player is being processed.
    void DrawBar(IDirect3DDevice9* device, const uint8_t* renDev)
    {
        auto viewW = static_cast<float>(Field<int32_t>(renDev, RenDev_SizeX));
        auto viewH = static_cast<float>(Field<int32_t>(renDev, RenDev_SizeY));
        IDirect3DSurface9* backBuffer = nullptr;
        if (viewW <= 0 || viewH <= 0 || device->TestCooperativeLevel() != D3D_OK ||
            FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
            return;

        // The page is kept 4:3 and centered on a wider screen, and stretched to fill a narrower one
        float scaleX = viewW / 640.0f, scaleY = viewH / 480.0f, left = 0.0f;
        if (viewW * 480.0f > viewH * 640.0f)
        {
            scaleX = scaleY;
            left   = (viewW - 640.0f * scaleY) * 0.5f;
        }
        const D3DRECT bar = { std::lround(left + BarLeft * scaleX), std::lround(BarTop * scaleY),
                              std::lround(left + (BarLeft + BarWidth) * scaleX), std::lround((BarTop + BarHeight) * scaleY) };

        IDirect3DSurface9* savedRT = nullptr;
        D3DVIEWPORT9 savedViewport{};
        device->GetRenderTarget(0, &savedRT);
        device->GetViewport(&savedViewport);
        device->SetRenderTarget(0, backBuffer);
        device->Clear(1, &bar, D3DCLEAR_TARGET, BarColor, 1.0f, 0);
        device->SetRenderTarget(0, savedRT ? savedRT : backBuffer);
        device->SetViewport(&savedViewport);
        if (savedRT)
            savedRT->Release();
        backBuffer->Release();
    }

    void __fastcall Present_Hook(uint8_t* renDev, void*, uint8_t* viewport, int force)
    {
        if (g_state == State::Holding && g_screen && viewport)
        {
            if (++g_holdFrames == ArmFrames)
                g_done(g_screen, true);
            WaitTick(g_screen);
            auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(g_screen));
            auto device = Field<IDirect3DDevice9*>(renDev, RenDev_Direct3D);
            if (device && reinterpret_cast<Visible_t>(vtable[Screen_Visible])(g_screen))
                DrawBar(device, renDev);
        }
        g_present(renDev, viewport, force);
    }

    // The player list is in the same order on both machines, so its first controller is the pauser on both
    void Hold(uint8_t* level)
    {
        auto game  = Field<uint8_t*>(level, Level_Game);
        auto list  = game ? Field<uint8_t**>(game, Game_PlayerList) : nullptr;
        auto count = game ? Field<int32_t>(game, Game_PlayerList + 4) : 0;
        size_t stopped = 0;
        for (int32_t i = 0; list && i < count && stopped < MaxPlayers; ++i)
        {
            if (!list[i])
                continue;
            g_stopInputPush(list[i]);
            g_stopped[stopped++] = list[i];
        }
        if (stopped)
            PauseGame(g_stopped[0], true);
        if (!g_present)
        {
            g_present = reinterpret_cast<Present_t>(*g_presentSlot);
            injector::WriteMemory<uintptr_t>(g_presentSlot, reinterpret_cast<uintptr_t>(&Present_Hook), true);
        }
        // Pausing only holds the sounds already playing; the master level also covers those started after
        g_masterLevel(SilentDb, 0.0f, 0);
        g_holdFrames = 0;
    }

    void Release()
    {
        auto screen = g_screen;
        g_state  = State::Idle;
        g_screen = nullptr;
        g_masterLevel(0.0f, 0.0f, 0);
        if (g_stopped[0])
            PauseGame(g_stopped[0], false);
        for (auto& controller : g_stopped)
        {
            if (controller)
                g_stopInputPop(controller);
            controller = nullptr;
        }
        SetPrompt(screen, L"PressKey");
        g_show(screen, false, false);
        spdlog::info("CoopLoadingReady: both players ready, the level starts");
    }

    void __fastcall Show_Hook(uint8_t* screen, void*, bool show, bool waitKey)
    {
        if (show)
        {
            g_state = State::Loading;
            g_ready = 0;
            g_sent  = false;
            g_waitLeft = -1.0f;
            std::fill(std::begin(g_stopped), std::end(g_stopped), nullptr);
        }
        else if (g_state == State::Loading && !waitKey && IsNetSession())
        {
            g_state = State::Idle;
            auto controller = LocalController();
            auto level = controller ? Field<uint8_t*>(controller, Actor_Level) : nullptr;
            if (level && !(Field<uint8_t>(level, Level_bIsStartMenu) & StartMenuMask))
            {
                g_state  = State::Holding;
                g_screen = screen;
                Hold(level);
                spdlog::info("CoopLoadingReady: map loaded, holding the loading screen until both players are ready");
                return;
            }
        }
        else if (g_state == State::Holding)
        {
            // Anything else closing the screen (a session ending) ends the hold with the level it held
            g_state  = State::Idle;
            g_screen = nullptr;
            std::fill(std::begin(g_stopped), std::end(g_stopped), nullptr);
            g_masterLevel(0.0f, 0.0f, 0);
            SetPrompt(screen, L"PressKey");
        }
        g_show(screen, show, waitKey);
    }

    // The co-op shader cache runs over the first rendered frames, which the hold keeps behind the loading page,
    // so its caching screen and progress bar are not drawn over the page
    void __fastcall SavingScreen_Hook(void* interaction, void*, int show, void* message, int arg)
    {
        if (show ? g_state == State::Holding : g_savingHidden)
        {
            g_savingHidden = show != 0;
            return;
        }
        auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(interaction));
        reinterpret_cast<SavingScreen_t>(vtable[Interaction_SavingScreen])(interaction, show, message, arg);
    }

    void __fastcall WarmUpBar_Hook(void* device, void*, int a1, int a2, float a3, float a4, int a5, int a6,
                                   float a7, float a8, float a9, float a10, float a11)
    {
        if (g_state == State::Holding)
            return;
        auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(device));
        reinterpret_cast<DrawTile_t>(vtable[Device_DrawTile])(device, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11);
    }

    // The engine skips the audio update on its own hidden frames; skipping it for the hold keeps sounds that
    // triggers start during the hold from being heard
    void __fastcall AudioUpdate_Hook(void* audio, void*, void* viewport)
    {
        if (g_state != State::Holding)
            g_audioUpdate(audio, viewport);
    }

    // Solo's loading screen ignores Alt+F4 because the game flow is not yet in play; co-op's flow already is, so
    // the quit box would open over the held screen
    bool __fastcall NotifyMenu_Hook(uint8_t* controller, void*, int event, int arg1, int arg2)
    {
        if (event == MenuEvent_QueryQuit && g_state == State::Holding)
            return false;
        return g_notifyMenu.thiscall<bool>(controller, event, arg1, arg2);
    }

    template <size_t Index>
    bool __fastcall Event_Hook(uint8_t* events, void*, const uint8_t* event, int arg)
    {
        auto screen = events - Screen_Events;
        if (g_state != State::Holding || screen != g_screen || Field<uint32_t>(event, Event_Element) != *g_eventsCatcher ||
            !Field<uint8_t>(screen, Screen_KeyArmed))
            return g_event[Index](events, event, arg);

        SendReady();
        return true;
    }

    // The co-op pause message reaches the HUD as menu sync event 3, { role, value }
    void __fastcall SyncEvent_Hook(void* hud, void*, int subtype, const uint8_t* message)
    {
        if (subtype != Msg_Pause || !message || (g_state != State::Holding && Field<int32_t>(message, 4) != ReadyValue))
            return g_syncEvent(hud, subtype, message);

        const auto role  = Field<uint16_t>(message, 0);
        const auto value = Field<int32_t>(message, 4);
        if (g_state != State::Holding || value != ReadyValue || role < 1 || role > 2)
            return;

        g_ready |= 1 << role;
        StartWait();
        if (g_ready == ((1 << 1) | (1 << 2)))
            Release();
    }
}

FEATURE(PreInit, CoopLoadingReady)
{
    if (!bCoopLoadingReady)
        return;

    auto screenCtor = hook::pattern("C7 06 ? ? ? ? C7 07 ? ? ? ? C7 46 10 ? ? ? ? 89 5E 50 89 5E 54 89 5E 58");
    auto pauseShow  = hook::pattern("8B CF E8 ? ? ? ? 6A 01 8B CF E8 ? ? ? ? 6A 01 8B CF E8 ? ? ? ? 8B 46 C0 8B 48 04 8B 4C 31 D4");
    auto pauseSend  = hook::pattern("E8 ? ? ? ? 85 C0 75 49 6A 01 E8 ? ? ? ? 83 C4 04 5E C2 08 00 85 C0 75 37");
    auto syncEvent  = hook::pattern("8D 8E 2C 0A 00 00 E8 ? ? ? ? 5F 5E B0 01 5D 81 C4 48 01 00 00 C2 0C 00 8B 84 24 60 01 00 00 8B 8C 24 5C 01 00 00 50 51 8B CE E8");
    auto master     = hook::pattern("56 6A 00 8B F1 6A 00 6A 00 C6 86 6C 01 00 00 00 C7 86 F8 00 00 00 00 00 00 00 E8 ? ? ? ? 8B 86 58 01 00 00 6A 00 50 E8");
    auto warmShow   = hook::pattern("8B 95 78 48 00 00 8B 4A 6C 8B 01 57 8D 54 24 18 52 6A 01 FF 90 A0 00 00 00 8D 4C 24 14 E8 ? ? ? ? FF 85 CC 4C 00 00 89 BD D0 4C 00 00");
    auto warmHide   = hook::pattern("8B 8D 78 48 00 00 8B 49 6C 8B 11 53 8D 44 24 18 50 53 FF 92 A0 00 00 00 8B 0D");
    auto warmBar    = hook::pattern("6A 00 6A 00 83 EC 08 D9 5C 24 04 D9 44 24 58 D8 4C 24 64 D8 44 24 4C D9 1C 24 51 52 8B CD FF 90 24 01 00 00 8B 85 3C 4D 00 00");
    auto renDevCtor = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 86 EC 40 00 00 01 00 00 00");
    auto notifyMenu = hook::pattern("8B 81 94 03 00 00 85 C0 74 2A 8B 50 6C 85 D2 74 23 56 8B 74 24 10 56");
    auto audioCtor  = hook::pattern("C7 46 28 ? ? ? ? 33 C0 C7 06 ? ? ? ? C7 46 28 ? ? ? ? 89 46 2C 89 46 30 89 46 34 89 46 38");
    auto rawText    = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
    if (screenCtor.size() != 1 || pauseShow.size() != 1 || pauseSend.size() != 1 || syncEvent.size() != 1 ||
        master.size() != 1 || warmShow.size() != 1 || warmHide.size() != 1 || warmBar.size() != 1 ||
        audioCtor.size() != 1 || notifyMenu.size() != 1 || renDevCtor.size() != 1 || rawText.size() != 1)
    {
        spdlog::error("CoopLoadingReady: pattern not found ({} / {} / {} / {} / {} / {} / {} / {} / {} / {} / {} / {}), not installed",
            screenCtor.size(), pauseShow.size(), pauseSend.size(), syncEvent.size(), master.size(),
            warmShow.size(), warmHide.size(), warmBar.size(), audioCtor.size(), notifyMenu.size(), renDevCtor.size(),
            rawText.size());
        return;
    }

    auto screenVTable = *screenCtor.get_first<uintptr_t*>(2);
    auto eventsVTable = *screenCtor.get_first<uintptr_t*>(8);
    auto show = screenVTable[Screen_Show];
    auto done = screenVTable[Screen_Done];
    auto bytesAre = [](uintptr_t at, std::initializer_list<uint8_t> expected)
        { return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at)); };

    // The text call inside LoadingDone is the setter used here; both key handlers test the catch-all button first
    bool handlersOk = true;
    for (auto slot : Events_Slots)
        handlersOk &= bytesAre(eventsVTable[slot], { 0x8B, 0x44, 0x24, 0x04, 0x8B, 0x40, 0x04, 0x56, 0x8B, 0xF1, 0x3B, 0x05 });
    if (!bytesAre(show, { 0x8A, 0x44, 0x24, 0x04, 0x84, 0xC0, 0x56, 0x8B, 0xF1 }) ||
        !bytesAre(done, { 0x53, 0x8A, 0x5C, 0x24, 0x08, 0x84, 0xDB }) || !bytesAre(done + 0x3E, { 0xE8 }) || !handlersOk)
    {
        spdlog::error("CoopLoadingReady: unexpected loading screen slots {:08X} / {:08X} / {:08X} / {:08X}, not installed",
            show, done, eventsVTable[Events_Slots[0]], eventsVTable[Events_Slots[1]]);
        return;
    }

    g_show          = reinterpret_cast<Show_t>(show);
    g_done          = reinterpret_cast<Done_t>(done);
    g_setText       = reinterpret_cast<SetText_t>(injector::GetBranchDestination(done + 0x3E).as_int());
    g_rawText       = reinterpret_cast<RawText_t>(rawText.get_first(0));
    // The localized setter looks its text up with the engine's Localize
    if (!bytesAre(reinterpret_cast<uintptr_t>(g_setText) + 0x5A, { 0xE8 }))
    {
        spdlog::error("CoopLoadingReady: unexpected text setter {:08X}, not installed", reinterpret_cast<uintptr_t>(g_setText));
        return;
    }
    g_localize      = reinterpret_cast<Localize_t>(injector::GetBranchDestination(reinterpret_cast<uintptr_t>(g_setText) + 0x5A).as_int());
    auto stopInput = injector::GetBranchDestination(pauseShow.get_first(0x02)).as_int();
    auto pauseGame = injector::GetBranchDestination(pauseShow.get_first(0x0B)).as_int();
    if (!bytesAre(stopInput, { 0x8B, 0x91, 0xB4, 0x05, 0x00, 0x00 }) || !bytesAre(stopInput + 0x30, { 0x8B, 0x81, 0xB4, 0x05, 0x00, 0x00 }) ||
        !bytesAre(pauseGame + 0x1E, { 0xA1 }) || !bytesAre(pauseGame + 0x2A, { 0xE8 }))
    {
        spdlog::error("CoopLoadingReady: unexpected stop-input or PauseGame wrapper {:08X} / {:08X}, not installed", stopInput, pauseGame);
        return;
    }
    g_stopInputPush = reinterpret_cast<StopInput_t>(stopInput);
    g_stopInputPop  = reinterpret_cast<StopInput_t>(stopInput + 0x30);
    g_masterLevel   = reinterpret_cast<MasterLevel_t>(injector::GetBranchDestination(master.get_first(0x1A)).as_int());
    g_pauseGameName = *reinterpret_cast<const int32_t**>(pauseGame + 0x1F);
    g_findFunction  = reinterpret_cast<FindFunction_t>(injector::GetBranchDestination(pauseGame + 0x2A).as_int());
    g_sendPause     = reinterpret_cast<SendPause_t>(injector::GetBranchDestination(pauseSend.get_first(0x0B)).as_int());
    g_eventsCatcher = *reinterpret_cast<const uint32_t**>(eventsVTable[Events_Slots[0]] + 0x0C);
    g_event[0]      = reinterpret_cast<Event_t>(eventsVTable[Events_Slots[0]]);
    g_event[1]      = reinterpret_cast<Event_t>(eventsVTable[Events_Slots[1]]);

    // The call site, not the handler, since coop_saves hooks the handler's entry
    g_syncEvent     = reinterpret_cast<SyncEvent_t>(injector::GetBranchDestination(syncEvent.get_first(0x2B)).as_int());
    injector::MakeCALL(syncEvent.get_first(0x2B), SyncEvent_Hook, true);
    // Each site is a 6-byte indirect call, replaced by a direct call and a NOP
    injector::MakeCALL(warmShow.get_first(0x13), SavingScreen_Hook, true);
    injector::MakeNOP(warmShow.get_first(0x18), 1, true);
    injector::MakeCALL(warmHide.get_first(0x12), SavingScreen_Hook, true);
    injector::MakeNOP(warmHide.get_first(0x17), 1, true);
    injector::MakeCALL(warmBar.get_first(0x1E), WarmUpBar_Hook, true);
    injector::MakeNOP(warmBar.get_first(0x23), 1, true);
    g_notifyMenu = safetyhook::create_inline(notifyMenu.get_first(0), NotifyMenu_Hook);
    if (!g_notifyMenu)
    {
        spdlog::error("CoopLoadingReady: NotifyMenu hook FAILED, not installed");
        return;
    }

    g_presentSlot = *renDevCtor.get_first<uintptr_t*>(2) + RenDev_Present;

    auto audioVTable = *audioCtor.get_first<uintptr_t*>(0x0B);
    g_audioUpdate = reinterpret_cast<AudioUpdate_t>(audioVTable[Audio_Update]);
    injector::WriteMemory<uintptr_t>(&audioVTable[Audio_Update], reinterpret_cast<uintptr_t>(&AudioUpdate_Hook), true);
    injector::WriteMemory<uintptr_t>(&screenVTable[Screen_Show], reinterpret_cast<uintptr_t>(&Show_Hook), true);
    injector::WriteMemory<uintptr_t>(&eventsVTable[Events_Slots[0]], reinterpret_cast<uintptr_t>(&Event_Hook<0>), true);
    injector::WriteMemory<uintptr_t>(&eventsVTable[Events_Slots[1]], reinterpret_cast<uintptr_t>(&Event_Hook<1>), true);
    spdlog::info("CoopLoadingReady: installed");
}

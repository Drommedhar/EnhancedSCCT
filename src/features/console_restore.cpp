#include "stdafx.h"
#include "config.hpp"
#include "elite_difficulty.hpp"
#include "feature.hpp"
#include "game_ui.hpp"
#include "scct_globals.hpp"
#include "script_call.hpp"
#include "ue_reflect.hpp"
#include <sstream>

// Page Up switches between the cheats ghost (fly through walls) and walk, as if typed in the console.
// SCCT removed the Console object but kept the class, so it is created on the first tilde and toggled
// with exec Type(). In co-op sessions, keys reaching interactions are lockstep-replayed on both machines,
// so the console is disabled to avoid consuming simulation input.

static Config::Value bEnableConsole("Debug", "EnableConsole", false);
// A timedemo, played or recorded, makes Sam invincible (the game's cheat) in each level it reaches: a demo recorded so
// plays back the same, nothing on the way can kill him and end it early. Off: the demo as the game plays it
static Config::Value bTimeDemoInvincible("General", "TimeDemoInvincible", true);
bool TimeDemoStockInput();   // fps_limit.cpp
// Every this many replayed frames of a timedemo, where Sam stands, in the log (TimeDemoTrace: ...): runs of one demo
// compare by it, frame by frame, to tell where one left the recorded path. 0: off
static Config::Value nTimeDemoTrace("General", "TimeDemoTrace", 0);
// At most every this many milliseconds, on a key event, where Sam stands (TraceSam: ...): walking tests read it from the
// log (tools/mapedit). Needs Debug.EnableConsole. 0: off
static Config::Value nTraceSam("Debug", "TraceSam", 0);
static Config::String traceStops("Debug", "TraceStops", "");

namespace
{
    // Script member order of Engine.InteractionMaster and Engine.Interaction, read back on a running game.
    constexpr ptrdiff_t IMaster_Client             = 0x28;
    constexpr ptrdiff_t IMaster_Console            = 0x30;
    constexpr ptrdiff_t Interaction_Flags          = 0x28;
    constexpr ptrdiff_t Interaction_ViewportOwner  = 0x2C;
    constexpr ptrdiff_t Viewport_Console           = 0x34;

    // Declaration order; the console is visible only while typing.
    constexpr uint32_t Interaction_bActive  = 0x1;
    constexpr uint32_t Interaction_bVisible = 0x2;

    // The test CauseInputEvent makes before sending an event to the session instead of handling it.
    constexpr ptrdiff_t Client_Engine              = 0x28;
    constexpr ptrdiff_t Engine_bOnline             = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer        = 0xA8;
    constexpr ptrdiff_t Engine_bRecordReplay       = 0xB8;

    constexpr uint8_t IK_Tilde  = 0xC0;
    constexpr uint8_t IK_PageUp = 0x21;
    constexpr ptrdiff_t Viewport_Actor = 0x30;   // the PlayerController
    constexpr uint8_t IST_Press = 1;

    // UObject vtable slot 4, the slot AddInteraction itself calls to raise its script event.
    constexpr size_t UObject_ProcessEvent = 4;

    // FString::operator= only copies out of the source, so a literal can stand in for one.
    struct FStringIn { const wchar_t* Data; int32_t ArrayNum; int32_t ArrayMax; };

    using AddInteraction_t = void*   (__thiscall*)(void* self, const FStringIn* name, void* attachTo);
    using FNameCtor_t      = int32_t*(__thiscall*)(int32_t* self, const wchar_t* name, int32_t findType);
    using FindFunction_t   = void*   (__thiscall*)(void* self, int32_t name, int32_t globalOnly);
    using ProcessEvent_t   = void    (__thiscall*)(void* self, void* function, void* parms, void* result);

    SafetyHookInline g_masterProcessKeyEvent{};
    AddInteraction_t g_addInteraction = nullptr;
    FNameCtor_t      g_fnameCtor = nullptr;
    FindFunction_t   g_findFunction = nullptr;

    void*& FieldAt(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<void**>(static_cast<uint8_t*>(object) + offset);
    }

    // Raises a script function that takes no parameters. False if this object has no such function,
    // which is why the FName is looked up with FNAME_Find rather than added.
    bool CallNullary(void* object, const wchar_t* name)
    {
        int32_t fname = 0;
        g_fnameCtor(&fname, name, 0);

        if (fname == 0)
            return false;

        auto function = g_findFunction(object, fname, 0);

        if (!function)
            return false;

        auto vtable = *static_cast<ProcessEvent_t**>(object);
        vtable[UObject_ProcessEvent](object, function, nullptr, nullptr);
        return true;
    }

    // The two engine functions a script call needs, found on first use where the console itself is not restored
    bool ScriptCallReady()
    {
        if (g_fnameCtor && g_findFunction)
            return true;
        static bool looked = false;
        if (looked)
            return false;
        looked = true;
        auto fnameCtor    = hook::pattern("83 EC 44 A1 ? ? ? ? 55 8B 6C 24 4C 85 ED 56");
        auto findFunction = hook::pattern("8B 41 0C 56 8B 74 24 08 8B D6 83 E2 7F");
        if (fnameCtor.size() != 1 || findFunction.size() != 1)
        {
            spdlog::error("GameScript: FName or FindFunction not found, no script calls");
            return false;
        }
        g_fnameCtor    = reinterpret_cast<FNameCtor_t>(fnameCtor.get_first(0));
        g_findFunction = reinterpret_cast<FindFunction_t>(findFunction.get_first(0));
        return true;
    }

    // Runs a console command as typed (Actor.ConsoleCommand(string Command) returns string, a native function)
    void ConsoleCommand(void* actor, const wchar_t* command)
    {
        int32_t fname = 0;
        g_fnameCtor(&fname, L"ConsoleCommand", 0);
        auto function = fname ? g_findFunction(actor, fname, 0) : nullptr;
        if (!function)
        {
            spdlog::error("ConsoleRestore: no ConsoleCommand on the player");
            return;
        }
        const int32_t length = static_cast<int32_t>(std::wcslen(command)) + 1;
        struct { FStringIn command; FStringIn result; } parms{ { command, length, length }, { nullptr, 0, 0 } };
        auto vtable = *static_cast<ProcessEvent_t**>(actor);
        vtable[UObject_ProcessEvent](actor, function, &parms, nullptr);
        // Its output, as the console would print it ("Unrecognized command" when the game lacks the cheat)
        auto narrow = [](const wchar_t* w, int32_t n)
        {
            std::string out;
            for (int32_t i = 0; w && i < n && w[i]; ++i)
                out += static_cast<char>(w[i] < 128 ? w[i] : '?');
            return out;
        };
        spdlog::info("ConsoleRestore: {} -> \"{}\"", narrow(command, length), narrow(parms.result.Data, parms.result.ArrayNum));
    }

    // Page Up: ghost (fly through walls) and back to walking, for getting to places quickly while testing
    bool g_ghost = false;

    void CreateConsole(void* imaster, void* viewport)
    {
        static const wchar_t kConsoleClass[] = L"Engine.Console";
        constexpr int32_t kLength = static_cast<int32_t>(sizeof(kConsoleClass) / sizeof(wchar_t));

        const FStringIn name{ kConsoleClass, kLength, kLength };

        // No viewport puts it in GlobalInteractions, which see keys before the menus and draw on top.
        auto console = g_addInteraction(imaster, &name, nullptr);

        if (!console)
        {
            spdlog::error("ConsoleRestore: AddInteraction(\"Engine.Console\") returned none");
            return;
        }

        FieldAt(console, Interaction_ViewportOwner) = viewport;
        FieldAt(imaster, IMaster_Console) = console;

        // Also lets a profile's Tilde=Type and the console's other exec functions reach it.
        FieldAt(viewport, Viewport_Console) = console;

        // Fills the keyboard object the Typing state masks input with; nothing in the game calls it.
        if (!CallNullary(console, L"Setup"))
            spdlog::error("ConsoleRestore: console has no Setup(), typing may not take keys");

        spdlog::info("ConsoleRestore: console {:08X} on master {:08X}, viewport {:08X}",
            reinterpret_cast<uintptr_t>(console), reinterpret_cast<uintptr_t>(imaster),
            reinterpret_cast<uintptr_t>(viewport));
    }

    bool IsNetSession(void* engine)
    {
        auto flag = [engine](ptrdiff_t offset) { return *reinterpret_cast<int*>(static_cast<uint8_t*>(engine) + offset) != 0; };
        return engine && ((flag(Engine_bMultiplayer) && flag(Engine_bOnline)) || flag(Engine_bRecordReplay));
    }

    uint32_t& FlagsOf(void* interaction)
    {
        return *reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(interaction) + Interaction_Flags);
    }

    // The controller the timedemo made invincible last: each level has its own, and the cheat toggles
    void* g_invincibleActor = nullptr;

    // Sam's pawn on this controller, once he has one, and whether he is invincible (EPlayerController.bInvincible, the
    // cheat's flag: the controller's, not the pawn's)
    void* PawnOf(void* controller, std::optional<bool>& invincible)
    {
        invincible.reset();
        if (!ue::Validate())
            return nullptr;
        static const ue::Property pawnOf = ue::FindProperty(ue::FindClass("Engine.Controller"), "Pawn", "ObjectProperty");
        const auto pawn = ue::Read<void*>(ue::Reference(controller).Open(), pawnOf);
        if (!pawn || !*pawn)
            return nullptr;
        const ue::ObjectRef ref = ue::Reference(controller);
        invincible = ue::ReadBool(ref.Open(), ue::FindProperty(ref.type, "bInvincible", "BoolProperty"));
        return *pawn;
    }

    // The player's controller the demo's input last went to
    void* g_demoActor = nullptr;

    // The demo's input in a level (played: the events it replays; recorded: the player's) makes Sam invincible there,
    // at the first event once he has his pawn
    void TimeDemoInvincible(void* viewport)
    {
        auto actor = FieldAt(viewport, Viewport_Actor);
        g_demoActor = actor;
        if (!bTimeDemoInvincible || !actor || actor == g_invincibleActor)
            return;
        std::optional<bool> invincible;
        if (!PawnOf(actor, invincible))
            return;
        g_invincibleActor = actor;
        if (invincible.value_or(false))
            return;
        ConsoleCommand(actor, L"invincible");
        PawnOf(actor, invincible);
        spdlog::info("ConsoleRestore: timedemo, Sam invincible (General.TimeDemoInvincible): {}",
            invincible ? (*invincible ? "yes" : "no, the cheat did not set it") : "no bInvincible on his controller");
    }

    // Optional solo test itinerary. Page Up enters the normal ghost mode before
    // repositioning the player. The next Page Up restores walking as usual.
    void TraceStop(void* actor)
    {
        static std::istringstream route{static_cast<const std::string&>(traceStops)};
        std::array<float, 3> place{};
        for (auto& axis : place)
            if (!(route >> axis) || !std::isfinite(axis) || std::abs(axis) > 524288) return;
        std::optional<bool> invincible;
        void* pawn = PawnOf(actor, invincible);
        if (!pawn) return;
        auto ref = ue::Reference(pawn);
        auto loc = ue::FindProperty(ref.type, "Location", "StructProperty");
        auto collision = ue::ReadBool(ref.Open(), ue::FindProperty(ref.type,"bCollides","BoolProperty"));
        if (collision.value_or(true) || !ue::Read<decltype(place)>(ref.Open(), loc))
        {
            spdlog::error("TraceStop: ghost mode required");
            return;
        }
        if (!invincible.value_or(true)) ConsoleCommand(actor, L"invincible");
        std::memcpy(static_cast<uint8_t*>(pawn) + loc.offset, place.data(), sizeof(place));
        spdlog::info("TraceStop: moved in ghost mode to {} {} {}", place[0], place[1], place[2]);
    }

    void TraceDevice(ue::ObjectRef ref, const char* name)
    {
        auto view = ref.Open();
        std::string fields;
        static constexpr std::string_view objects[]{"Mesh", "StaticMesh", "SensorHeadMesh", "SensorBaseMesh",
            "Target", "AIZone", "Interaction", "Handle", "Glass", "Controller", "CurrentEAIZone"};
        static constexpr std::string_view flags[]{"bZoneIsInAlarm", "bGlassBroken", "bInexperienced", "bFixedPosition"};
        ue::ForEachProperty(ref.address, [&](std::string_view key, std::string_view kind, ue::Property prop) {
            if (kind == "ObjectProperty" && std::ranges::find(objects, key) != std::end(objects))
            {
                auto value = ue::Read<const void*>(view, prop);
                auto object = value && *value ? scct::NameAnsi(ue::Reference(*value).name) : nullptr;
                fields += std::format(" {}={}", key, object ? object : "-");
            }
            if (kind == "BoolProperty" && std::ranges::find(flags, key) != std::end(flags))
                if (auto flag = ue::ReadBool(view, prop))
                    fields += std::format(" {}={}", key, *flag);
            if (key == "eState" && kind == "ByteProperty")
                if (auto state = ue::Read<uint8_t>(view, prop))
                    fields += std::format(" state={}", *state);
        });
        if (ue::IsA(ref.address, ue::FindClass("EAIPawn")))
        {
            struct { int channel, sequence; float frame, rate, count; } anim{};
            if (GameScript::Call(const_cast<void*>(ref.address), L"GetAnimParams", &anim))
                if (auto sequence = scct::NameAnsi(anim.sequence))
                    fields += std::format(" anim={} frame={:.2f}", sequence, anim.frame);
        }
        spdlog::info("TraceDevice: {} actor={}{}", name, scct::NameAnsi(ref.name), fields);
    }

    void TraceGameplay()
    {
        static ULONGLONG next = 0;
        if (GetTickCount64() < next) return;
        next = GetTickCount64() + 500;
        const auto tag = ue::FindProperty(ue::FindClass("Actor"), "Tag", "NameProperty");
        const auto volume = ue::FindClass("EAIVolume"), sound = ue::FindClass("ESoundTrigger");
        const auto ammo = ue::FindClass("EAmmoFn7"), door = ue::FindClass("ESwingingDoor");
        const auto zone = ue::FindClass("EAIZone"), pawn = ue::FindClass("EAIPawn");
        const auto keypad = ue::FindClass("EKeyPad");
        const ue::UClass* types[]{volume, sound, ammo, door, zone, pawn, keypad, ue::FindClass("ESensor"), ue::FindClass("EAlarmPanel")};
        unsigned pickups = 0;
        ue::ForEachObjectOfClass(types, [&](ue::ObjectRef ref) {
            auto view = ref.Open();
            auto id = ue::Read<int>(view, tag);
            auto name = id ? scct::NameAnsi(*id) : nullptr;
            bool ai = ue::IsA(ref.address, pawn);
            bool authored = name && std::string_view(name).starts_with("GP_");
            if (!name || (!ai && !authored)) return;
            if (authored && ref.type != volume && ref.type != sound && ref.type != ammo)
                TraceDevice(ref, name);
            if (ai || ref.type == keypad)
            {
                auto xyz = ue::Read<std::array<float, 3>>(view, ue::FindProperty(ref.type, "Location", "StructProperty"));
                if (xyz) spdlog::info("{}: {} actor={} at {:.1f} {:.1f} {:.1f}",
                                      ai ? "TraceAI" : "TraceTrigger", name, scct::NameAnsi(ref.name),
                                      xyz->at(0), xyz->at(1), xyz->at(2));
            }
            else if (ref.type == ammo) ++pickups;
            else if (ref.type == door)
            {
                auto status = ue::Read<uint8_t>(view, ue::FindProperty(ref.type, "eStatus", "ByteProperty"));
                auto lock = ue::Read<uint8_t>(view, ue::FindProperty(ref.type, "eLocked", "ByteProperty"));
                if (status) spdlog::info("TraceTrigger: {} door status={} lock={}", name, *status, lock ? int(*lock) : -1);
            }
            else if (ref.type == zone || ref.type == volume || ref.type == sound)
            {
                auto flag = ref.type == zone ? "bEnabled" : ref.type == volume ? "bAllReadyBeenTrigged" : "bAlreadyVisited";
                if (auto state = ue::ReadBool(view, ue::FindProperty(ref.type, flag, "BoolProperty")))
                    spdlog::info("TraceTrigger: {} {}={}", name, flag, *state);
            }
        });
        spdlog::info("TraceTrigger: authored EAmmoFn7 remaining={}", pickups);
    }

    void TraceSam(void* viewport)
    {
        static ULONGLONG last = 0;
        const ULONGLONG now = GetTickCount64();
        auto actor = viewport ? FieldAt(viewport, Viewport_Actor) : nullptr;
        if (nTraceSam <= 0 || !actor || now - last < static_cast<ULONGLONG>(static_cast<int32_t>(nTraceSam)) || !ue::Validate())
            return;
        last = now;
        std::optional<bool> invincible;
        static const ue::Property location = ue::FindProperty(ue::FindClass("Engine.Actor"), "Location", "StructProperty");
        struct Vector { float x, y, z; };
        void* pawn = PawnOf(actor, invincible);
        const auto at = pawn ? ue::Read<Vector>(ue::Reference(pawn).Open(), location) : std::nullopt;
        if (at) TraceGameplay();
        if (at)
            spdlog::info("TraceSam: Sam at {:.1f} {:.1f} {:.1f}", at->x, at->y, at->z);
    }

    int __fastcall MasterProcessKeyEvent_Hook(void* self, void*, int key, int action, float delta, void* viewport)
    {
        TraceSam(viewport);
        if (viewport && TimeDemoStockInput())
            TimeDemoInvincible(viewport);

        auto client = self ? FieldAt(self, IMaster_Client) : nullptr;
        auto console = self ? FieldAt(self, IMaster_Console) : nullptr;

        if (client && (IsNetSession(FieldAt(client, Client_Engine)) || EliteDifficulty_IsElite()))
        {
            if (!console)
                return g_masterProcessKeyEvent.unsafe_fastcall<int>(self, nullptr, key, action, delta, viewport);

            // Opened in the menus before the session started: Type() in the Typing state closes it
            if (FlagsOf(console) & Interaction_bVisible)
                CallNullary(console, L"Type");

            uint32_t active = FlagsOf(console) & Interaction_bActive;
            FlagsOf(console) &= ~Interaction_bActive;
            int result = g_masterProcessKeyEvent.unsafe_fastcall<int>(self, nullptr, key, action, delta, viewport);
            FlagsOf(console) |= active;
            return result;
        }

        // Page Up switches tabs on our settings pages, so the ghost toggle only listens outside them.
        const bool menu = GameUI::MenuActive() || GameUI::GraphicsActive();
        if (bEnableConsole && !menu && static_cast<uint8_t>(key) == IK_PageUp && static_cast<uint8_t>(action) == IST_Press && viewport && !(console && (FlagsOf(console) & Interaction_bVisible)))
        {
            if (auto actor = FieldAt(viewport, Viewport_Actor))
            {
                g_ghost = !g_ghost;
                ConsoleCommand(actor, g_ghost ? L"ghost" : L"walk");
                if (g_ghost && nTraceSam > 0) TraceStop(actor);
                return 1;
            }
        }

        if (bEnableConsole && static_cast<uint8_t>(key) == IK_Tilde && static_cast<uint8_t>(action) == IST_Press && self && viewport)
        {
            if (!console)
                CreateConsole(self, viewport);

            console = FieldAt(self, IMaster_Console);

            // Declining rather than eating the key: if Type() is not there the game should still get
            // whatever tilde is bound to.
            if (console && CallNullary(console, L"Type"))
                return 1;
        }

        return g_masterProcessKeyEvent.unsafe_fastcall<int>(self, nullptr, key, action, delta, viewport);
    }
}

// Each frame a timedemo replays (fps_limit.cpp): every General.TimeDemoTrace frames, where Sam stands
void TimeDemoFrame()
{
    static uint32_t frame = 0;
    ++frame;
    const int every = nTimeDemoTrace;
    if (every <= 0 || frame % static_cast<uint32_t>(every) != 0 || !g_demoActor || !ue::Validate())
        return;
    static const ue::Property pawnOf = ue::FindProperty(ue::FindClass("Engine.Controller"), "Pawn", "ObjectProperty");
    static const ue::Property location = ue::FindProperty(ue::FindClass("Engine.Actor"), "Location", "StructProperty");
    const auto pawn = ue::Read<void*>(ue::Reference(g_demoActor).Open(), pawnOf);
    struct Vector { float x, y, z; };
    const auto at = pawn && *pawn ? ue::Read<Vector>(ue::Reference(*pawn).Open(), location) : std::nullopt;
    if (at)
        spdlog::info("TimeDemoTrace: frame {} Sam at {:.1f} {:.1f} {:.1f}", frame, at->x, at->y, at->z);
    else
        spdlog::info("TimeDemoTrace: frame {} no Sam", frame);
}

bool GameScript::Call(void* object, const wchar_t* function, void* parms)
{
    if (!object || !ScriptCallReady())
        return false;
    int32_t fname = 0;
    g_fnameCtor(&fname, function, 0);
    auto found = fname ? g_findFunction(object, fname, 0) : nullptr;
    if (!found)
        return false;
    auto vtable = *static_cast<ProcessEvent_t**>(object);
    vtable[UObject_ProcessEvent](object, found, parms, nullptr);
    return true;
}

bool GameScript::ConsoleCommand(void* actor, const wchar_t* command)
{
    if (!actor || !ScriptCallReady())
        return false;
    ::ConsoleCommand(actor, command);
    return true;
}

FEATURE(PostInit, ConsoleRestore)
{
    if (!bEnableConsole && !((bTimeDemoInvincible || nTimeDemoTrace > 0) && TimeDemoStockInput()))
        return;

    auto masterProcessKeyEvent = hook::pattern("51 8A 44 24 08 56 57 8B 7C 24 18 57");
    auto addInteraction        = hook::pattern("83 EC 14 8B 44 24 18 53 56 57 33 FF");
    auto fnameCtor             = hook::pattern("83 EC 44 A1 ? ? ? ? 55 8B 6C 24 4C 85 ED 56");
    auto findFunction          = hook::pattern("8B 41 0C 56 8B 74 24 08 8B D6 83 E2 7F");

    for (auto [what, pattern] : { std::pair{ "MasterProcessKeyEvent", &masterProcessKeyEvent },
                                  std::pair{ "AddInteraction", &addInteraction },
                                  std::pair{ "FName", &fnameCtor },
                                  std::pair{ "FindFunction", &findFunction } })
    {
        if (pattern->size() != 1)
        {
            spdlog::error("ConsoleRestore: {} not found, console not restored", what);
            return;
        }
    }

    g_addInteraction = reinterpret_cast<AddInteraction_t>(addInteraction.get_first(0));
    g_fnameCtor      = reinterpret_cast<FNameCtor_t>(fnameCtor.get_first(0));
    g_findFunction   = reinterpret_cast<FindFunction_t>(findFunction.get_first(0));

    g_masterProcessKeyEvent = safetyhook::create_inline(masterProcessKeyEvent.get_first(0), MasterProcessKeyEvent_Hook);

    spdlog::info("ConsoleRestore: hook at {:08X} {}", reinterpret_cast<uintptr_t>(masterProcessKeyEvent.get_first(0)),
        g_masterProcessKeyEvent ? "installed" : "FAILED");
}

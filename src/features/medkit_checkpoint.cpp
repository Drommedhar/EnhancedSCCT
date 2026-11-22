#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// Medkits offer a one-time checkpoint save where script allows it (EMedKitInteraction.CanCheckpoint), including once
// the medkit is empty. The save goes through the F5 quick save under a rotating checkpoint name (oldest of three
// slots), so it gets the same HUD message and a Load Game entry. EPlayerController.IsCheckpointSaving, native(4001), lets CanSaveGame pass it on Elite.

constexpr bool bMedkitCheckpoint = true;

namespace
{
    constexpr int       kNative       = 4001;          // 3973..4095 are unused by the exe and the script
    constexpr uint8_t   EX_DebugInfo  = 0x42;
    constexpr uint8_t   SaveAction    = 0x7F;          // USE MEDKIT takes its index, 0

    constexpr ptrdiff_t Frame_Object  = 0x08;
    constexpr ptrdiff_t Frame_Code    = 0x0C;
    constexpr ptrdiff_t Interaction_MedKit = 0x2C8;    // EMedKitInteraction.MedKit, filled by IsAvailable
    constexpr ptrdiff_t MedKit_Shots       = 0x3FC;
    constexpr ptrdiff_t Profile_Records     = 0xAC;    // save records, newest first
    constexpr ptrdiff_t Profile_RecordCount = 0xB0;
    constexpr int       CheckpointSlots     = 3;

    constexpr size_t UObject_ProcessEvent = 4;

    constexpr const wchar_t* Package = L"Localization\\Enhanced";
    constexpr const wchar_t* Section = L"MedKit";

    struct FStringLayout
    {
        const wchar_t* data;
        int32_t        count;
        int32_t        max;
    };

    struct SaveRecord
    {
        FStringLayout name;
        uint8_t       rest[4];
    };
    static_assert(sizeof(SaveRecord) == 0x10);

    using Native_t       = void(__thiscall*)(void* object, void* stack, void* result);
    using FNameCtor_t    = int32_t*(__thiscall*)(int32_t* self, const wchar_t* name, int32_t findType);
    using FindFunction_t = void*   (__thiscall*)(void* self, int32_t name, int32_t globalOnly);
    using ProcessEvent_t = void    (__thiscall*)(void* self, void* function, void* parms, void* result);
    using Localize_t     = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                    const wchar_t* language, int unknown, int optional);
    using AddAction_t    = void(__thiscall*)(void* interaction, void* actions, const FStringLayout* text, const uint8_t* action);

    SafetyHookInline g_getDescription{};
    SafetyHookInline g_initInteract{};
    SafetyHookMid    g_shots{};
    SafetyHookMid    g_saveName{};
    SafetyHookMid    g_destroy{};
    uintptr_t        g_shotsAt = 0;
    uintptr_t        g_destroyAt = 0;

    FNameCtor_t    g_fnameCtor = nullptr;
    FindFunction_t g_findFunction = nullptr;
    Localize_t     g_localize = nullptr;
    AddAction_t    g_addAction = nullptr;

    bool g_saving = false;
    bool g_named  = false;

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Native_t* Natives()
    {
        return reinterpret_cast<Native_t*>(&scct::GNatives);
    }

    bool CallEvent(void* object, int32_t& name, const wchar_t* text, void* parms)
    {
        if (name == 0)
            g_fnameCtor(&name, text, 0);

        auto function = name ? g_findFunction(object, name, 0) : nullptr;
        if (!function)
            return false;

        auto vtable = *static_cast<ProcessEvent_t**>(object);
        vtable[UObject_ProcessEvent](object, function, parms, nullptr);
        return true;
    }

    bool CanCheckpoint(void* interaction)
    {
        static int32_t name = 0;
        struct { uint32_t ReturnValue; } parms{};
        return CallEvent(interaction, name, L"CanCheckpoint", &parms) && parms.ReturnValue;
    }

    bool IsEmpty(void* interaction)
    {
        auto medkit = At<void*>(interaction, Interaction_MedKit);
        return medkit && At<int32_t>(medkit, MedKit_Shots) == 0;
    }

    void __fastcall GetDescription_Hook(void* self, void*, void* actions, void* controller)
    {
        // An empty medkit would play the heal on a missing dose, so it offers only the save
        if (!IsEmpty(self))
            g_getDescription.thiscall<void>(self, actions, controller);

        if (!CanCheckpoint(self))
            return;

        auto text = g_localize(L"MenuPause", L"Savegame", L"Localization\\PreGame_PC", nullptr, 0, 1);
        FStringLayout string{ text, static_cast<int32_t>(wcslen(text)) + 1, static_cast<int32_t>(wcslen(text)) + 1 };
        g_addAction(self, actions, &string, &SaveAction);
    }

    void __fastcall InitInteract_Hook(void* self, void*, void* controller, uint32_t action)
    {
        if (static_cast<uint8_t>(action) != SaveAction)
            return g_initInteract.thiscall<void>(self, controller, action);

        static int32_t name = 0;
        struct { void* Instigator; } parms{ controller };

        g_saving = true;
        g_named  = false;
        CallEvent(self, name, L"CheckpointSave", &parms);
        g_saving = false;

        if (!g_named)
            spdlog::error("MedkitCheckpoint: the save did not start");
    }

    // The dose count gates availability; an empty medkit stays available while its save is unused
    void Shots_Hook(SafetyHookContext& ctx)
    {
        ctx.eax = At<int32_t>(reinterpret_cast<void*>(ctx.ecx), MedKit_Shots);
        if (ctx.eax == 0 && CanCheckpoint(reinterpret_cast<void*>(ctx.esi)))
            ctx.eax = 1;
        ctx.eip = g_shotsAt + 6;
    }

    // PostInteract destroys the interaction once the last dose is used, which would take the unused save with it
    void Destroy_Hook(SafetyHookContext& ctx)
    {
        if (CanCheckpoint(reinterpret_cast<void*>(ctx.esi)))
            ctx.eip = g_destroyAt + 0x0D;
    }

    int FindRecord(void* profile, const wchar_t* name)
    {
        auto records = At<SaveRecord*>(profile, Profile_Records);
        for (int i = 0; i < At<int32_t>(profile, Profile_RecordCount); ++i)
            if (records[i].name.data && _wcsicmp(records[i].name.data, name) == 0)
                return i;
        return -1;
    }

    // Every save re-sorts the profile's list by file date, newest first, so the highest index is the oldest checkpoint
    const wchar_t* CheckpointName(void* profile)
    {
        static wchar_t name[64];
        auto base = g_localize(Section, L"CheckpointName", Package, nullptr, 0, 1);

        int slot = 1;
        int oldest = -1;
        for (int n = 1; n <= CheckpointSlots; ++n)
        {
            swprintf_s(name, L"%s %d", base, n);
            const int at = FindRecord(profile, name);
            if (at < 0)
            {
                slot = n;
                break;
            }
            if (at > oldest)
            {
                oldest = at;
                slot = n;
            }
        }

        swprintf_s(name, L"%s %d", base, slot);
        return name;
    }

    // EAX holds the quick save's name just before it is copied into the save record
    void SaveName_Hook(SafetyHookContext& ctx)
    {
        if (!g_saving)
            return;

        ctx.eax = reinterpret_cast<uintptr_t>(CheckpointName(*reinterpret_cast<void**>(ctx.esp + 0x18)));
        g_named = true;
        spdlog::info("MedkitCheckpoint: saving");
    }

    void __fastcall execIsCheckpointSaving(void* self, void*, void* stack, uint32_t* result)
    {
        auto& code = At<uint8_t*>(stack, Frame_Code);
        if (*++code == EX_DebugInfo)
        {
            ++code;
            Natives()[EX_DebugInfo](At<void*>(stack, Frame_Object), stack, nullptr);
        }

        *result = g_saving;
    }
}

FEATURE(PostInit, MedkitCheckpoint)
{
    if (!bMedkitCheckpoint)
        return;

    auto execUndefined  = hook::pattern("8B 44 24 04 8B 48 0C 0F B6 51 FF 52");
    auto descriptionEnd = hook::pattern("8B 0D ? ? ? ? 8B 11 50 FF 52 08 83 C4 10 C2 08 00 8B 44 24 04 83 EC 0C 56 50 8B F1 E8");
    auto isAvailable    = hook::pattern("83 EC 3C 56 8B F1 8B 86 C8 02 00 00 85 C0 75 12 8B 46 6C 50 E8 ? ? ? ? 83 C4 04 89 86 C8 02 00 00 8B 8E C8 02 00 00 8B 81 FC 03 00 00 85 C0 0F 84");
    auto initInteract   = hook::pattern("83 EC 0C 56 57 8B 7C 24 18 8B 87 B4 02 00 00 8B 90 30 15 00 00 8B F1 8B 88 20 04 00 00 3B CA 0F 84");
    auto postInteract   = hook::pattern("8B 44 24 04 56 50 8B F1 E8 ? ? ? ? 8B 8E D0 02 00 00 33 C0 89 81 84 02 00 00 8B 96 C8 02 00 00 89 86 D0 02 00 00 39 82 FC 03 00 00 75 0D 8B 4E 7C 8B 11 50 56 FF 92 8C 00 00 00 5E C2 04 00");
    auto quickSave      = hook::pattern("83 EC 0C A1 ? ? ? ? 56 8B F1 50 8D 4C 24 08 E8 ? ? ? ? 8B 54 24 18 8B 44 24 14 8D 4C 24 04 51 52 50 8B CE");
    auto fnameCtor      = hook::pattern("83 EC 44 A1 ? ? ? ? 55 8B 6C 24 4C 85 ED 56");
    auto findFunction   = hook::pattern("8B 41 0C 56 8B 74 24 08 8B D6 83 E2 7F");
    auto localize       = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");

    for (auto [what, pattern] : { std::pair{ "execUndefined", &execUndefined },
                                  std::pair{ "GetDescription", &descriptionEnd },
                                  std::pair{ "IsAvailable", &isAvailable },
                                  std::pair{ "InitInteract", &initInteract },
                                  std::pair{ "PostInteract", &postInteract },
                                  std::pair{ "quick save", &quickSave },
                                  std::pair{ "FName", &fnameCtor },
                                  std::pair{ "FindFunction", &findFunction },
                                  std::pair{ "Localize", &localize } })
    {
        if (pattern->size() != 1)
        {
            spdlog::error("MedkitCheckpoint: {} not found, not installed", what);
            return;
        }
    }

    const auto getDescription = reinterpret_cast<uintptr_t>(descriptionEnd.get_first(-0x8E));
    if (!BytesAre(getDescription, { 0x83, 0xEC, 0x10, 0x56, 0x6A, 0x01, 0x6A, 0x00, 0x6A, 0x00, 0x68 }) ||
        !BytesAre(getDescription + 0x43, { 0xE8 }))
    {
        spdlog::error("MedkitCheckpoint: GetDescription at {:08X} is not the expected code, not installed", getDescription);
        return;
    }

    const auto addAction = injector::GetBranchDestination(getDescription + 0x43).as_int();
    if (!BytesAre(addAction, { 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x6A, 0x01, 0x6A, 0x10, 0x8B, 0xCF, 0xE8 }))
    {
        spdlog::error("MedkitCheckpoint: AddAction at {:08X} is not the expected code, not installed", addAction);
        return;
    }

    auto& slot = Natives()[kNative];
    if (reinterpret_cast<void*>(slot) != execUndefined.get_first(0))
    {
        spdlog::error("MedkitCheckpoint: native {} holds {:08X}, not execUndefined, not installed",
            kNative, reinterpret_cast<uintptr_t>(slot));
        return;
    }

    g_fnameCtor    = reinterpret_cast<FNameCtor_t>(fnameCtor.get_first(0));
    g_findFunction = reinterpret_cast<FindFunction_t>(findFunction.get_first(0));
    g_localize     = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_addAction    = reinterpret_cast<AddAction_t>(addAction);
    g_shotsAt      = reinterpret_cast<uintptr_t>(isAvailable.get_first(0x28));
    g_destroyAt    = reinterpret_cast<uintptr_t>(postInteract.get_first(0x2F));

    g_saveName       = safetyhook::create_mid(quickSave.get_first(0x0B), SaveName_Hook);
    g_shots          = safetyhook::create_mid(reinterpret_cast<void*>(g_shotsAt), Shots_Hook);
    g_destroy        = safetyhook::create_mid(reinterpret_cast<void*>(g_destroyAt), Destroy_Hook);
    g_getDescription = safetyhook::create_inline(reinterpret_cast<void*>(getDescription), GetDescription_Hook);
    g_initInteract   = safetyhook::create_inline(initInteract.get_first(0), InitInteract_Hook);
    if (!g_saveName || !g_shots || !g_destroy || !g_getDescription || !g_initInteract)
    {
        spdlog::error("MedkitCheckpoint: hooks failed (name {}, shots {}, destroy {}, description {}, interact {}), not installed",
                      bool(g_saveName), bool(g_shots), bool(g_destroy), bool(g_getDescription), bool(g_initInteract));
        g_saveName = {};
        g_shots = {};
        g_destroy = {};
        g_getDescription = {};
        g_initInteract = {};
        return;
    }

    slot = reinterpret_cast<Native_t>(&execIsCheckpointSaving);
    spdlog::info("MedkitCheckpoint: initialized, EPlayerController.IsCheckpointSaving is native {}", kNative);
}

#include "stdafx.h"
#include "feature.hpp"

#include <cstring>

// In thermal and EMF vision, a light's HeatRadius dropped it from the pawn's visibility lights when the pawn was
// outside that radius, so the player could go fully hidden. The visibility list now comes from a normal gather.

constexpr bool bVisionVisibility = true;

namespace
{
    // The per-actor lighting record the renderer fills
    constexpr ptrdiff_t Info_Actor = 0x00;
    constexpr ptrdiff_t Info_Lists = 0x88;   // eight light lists, rebuilt by each gather
    constexpr int       InfoListCount = 8;

    // Scene node
    constexpr ptrdiff_t Node_Lights     = 0x24;    // this frame's light records, {record, next}
    constexpr ptrdiff_t Node_LeafLights = 0x8D4;   // per-leaf lists of the same records

    constexpr ptrdiff_t Actor_Leaves    = 0xB8;
    constexpr ptrdiff_t Actor_LeafCount = 0xBC;

    constexpr ptrdiff_t Record_Flags = 0x98;   // a gather marks the lights it used, which decides their shadow maps

    constexpr int MaxSaved = 512;

    SafetyHookInline g_gather{};
    SafetyHookInline g_setLightInfo{};
    uintptr_t g_gatherOriginal = 0;
    bool g_keepVisibility = false;

    uint32_t g_savedLists[InfoListCount];
    uint8_t* g_savedInfo = nullptr;
    uint8_t* g_savedRecord[MaxSaved];
    uint32_t g_savedFlags[MaxSaved];
    int g_savedCount = 0;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    void SaveRecords(uint8_t* entry)
    {
        for (int guard = 0; entry && guard < MaxSaved && g_savedCount < MaxSaved; guard++)
        {
            uint8_t* record = Field<uint8_t*>(entry, 0);
            if (record)
            {
                g_savedRecord[g_savedCount] = record;
                g_savedFlags[g_savedCount] = Field<uint32_t>(record, Record_Flags);
                g_savedCount++;
            }
            entry = Field<uint8_t*>(entry, 4);
        }
    }

    void __cdecl BeginVisibilityGather(uint8_t* info, uint8_t* node)
    {
        g_savedInfo = info;
        std::memcpy(g_savedLists, info + Info_Lists, sizeof(g_savedLists));

        g_savedCount = 0;
        SaveRecords(Field<uint8_t*>(node, Node_Lights));

        uint8_t* actor = Field<uint8_t*>(info, Info_Actor);
        auto leafLights = Field<uint8_t**>(node, Node_LeafLights);
        if (actor && leafLights)
        {
            auto leaves = Field<int*>(actor, Actor_Leaves);
            const int count = Field<int>(actor, Actor_LeafCount);
            for (int i = 0; leaves && i < count; i++)
                SaveRecords(leafLights[leaves[i]]);
        }
    }

    // Undoes the normal gather's marks so the vision's gather starts as it would have
    void __cdecl EndVisibilityGather()
    {
        for (int i = g_savedCount - 1; i >= 0; i--)
            Field<uint32_t>(g_savedRecord[i], Record_Flags) = g_savedFlags[i];
        std::memcpy(g_savedInfo + Info_Lists, g_savedLists, sizeof(g_savedLists));
        g_keepVisibility = true;
    }

    // ECX = lighting record, EDX = scene node, EAX = view; stack: vision flag, two more; caller cleans up
    __declspec(naked) void Gather_Hook()
    {
        __asm
        {
            cmp  dword ptr [esp + 4], 0
            jne  vision
            jmp  dword ptr [g_gatherOriginal]

        vision:
            push eax
            push ecx
            push edx
            push edx
            push ecx
            call BeginVisibilityGather
            add  esp, 8

            push dword ptr [esp + 0x18]
            push dword ptr [esp + 0x18]
            push 0
            mov  edx, [esp + 0x0C]
            mov  ecx, [esp + 0x10]
            mov  eax, [esp + 0x14]
            call dword ptr [g_gatherOriginal]
            add  esp, 0x0C
            call EndVisibilityGather

            push dword ptr [esp + 0x18]
            push dword ptr [esp + 0x18]
            push dword ptr [esp + 0x18]
            mov  edx, [esp + 0x0C]
            mov  ecx, [esp + 0x10]
            mov  eax, [esp + 0x14]
            call dword ptr [g_gatherOriginal]
            add  esp, 0x0C
            mov  byte ptr [g_keepVisibility], 0

            add  esp, 0x0C
            ret
        }
    }

    void __fastcall SetLightInfo_Hook(uint8_t* pawn, void*, void* lights, void* ambient)
    {
        if (g_keepVisibility)
            return;
        g_setLightInfo.thiscall<void>(pawn, lights, ambient);
    }
}

FEATURE(PreInit, VisionVisibility)
{
    if (!bVisionVisibility)
        return;

    auto gather = hook::pattern("83 EC 1C 53 56 57 8B F9 33 C9 8B D8 8B 07 8B F2 89 8F A4 00 00 00 89 8F 90 00 00 00 89 8F 8C 00 00 00");
    auto setLightInfo = hook::pattern("8B 44 24 08 55 8B 6C 24 08 56 8B F1 8B 08 57 33 FF 89 8E 20 15 00 00 89 BE 28 15 00 00");
    if (gather.size() != 1 || setLightInfo.size() != 1)
    {
        spdlog::error("VisionVisibility: pattern not found, not installed");
        return;
    }

    g_setLightInfo = safetyhook::create_inline(setLightInfo.get_first(0), SetLightInfo_Hook);
    if (!g_setLightInfo)
    {
        spdlog::error("VisionVisibility: hook failed to install");
        return;
    }

    g_gather = safetyhook::create_inline(gather.get_first(0), &Gather_Hook);
    if (!g_gather)
    {
        g_setLightInfo = {};
        spdlog::error("VisionVisibility: hook failed to install");
        return;
    }
    g_gatherOriginal = reinterpret_cast<uintptr_t>(g_gather.original<void*>());

    spdlog::info("VisionVisibility: visibility in thermal and EMF vision uses the normal light list");
}

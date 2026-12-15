#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

// Debug.TraceObjectives (off by default): logs every objective a mission script adds (EPattern.AddObjectiveToMission,
// native 3333) with its id. Map tests (tools/mapedit) compare it between the stock and an edited map to check that the
// mission's objectives still fire.

namespace
{
    constexpr int       iNative_AddObjective = 3333;
    constexpr ptrdiff_t Frame_Object = 0x08;
    constexpr ptrdiff_t Frame_Code   = 0x0C;

    struct FString { wchar_t* Data; int32_t ArrayNum; int32_t ArrayMax; };

    using Native_t = void(__thiscall*)(void* object, void* stack, void* result);
    using Free_t   = void(__thiscall*)(void* self, void* ptr);

    Config::Value bTraceObjectives("Debug", "TraceObjectives", false);
    Native_t g_original = nullptr;
    Native_t g_remove = nullptr;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Native_t* Natives()
    {
        return reinterpret_cast<Native_t*>(&scct::GNatives);
    }

    void Step(void* stack, void* result)
    {
        auto& code = At<uint8_t*>(stack, Frame_Code);
        Natives()[*code++](At<void*>(stack, Frame_Object), stack, result);
    }

    void __fastcall execRemoveObjective(void* object, void*, void* stack, void* result)
    {
        // EX_StringConst followed by EX_ByteConst. Never evaluate script expressions twice.
        const auto code = At<const uint8_t*>(stack, Frame_Code);
        if (scct::IsReadable(code, 68) && code[0] == 0x1f)
        {
            auto text = reinterpret_cast<const char*>(code + 1);
            auto count = strnlen(text, 64);
            if (count < 64 && code[count + 2] == 0x24)
                spdlog::info("TraceObjectives: RemoveObjectiveFromMission id '{}' status={}", text, code[count + 3]);
        }
        g_remove(object, stack, result);
    }

    // Reads the four leading string parameters (package, section, key, id), then rewinds so the game's native
    // evaluates them again itself. They are literals in the mission scripts.
    void __fastcall execAddObjective(void* object, void*, void* stack, void* result)
    {
        auto& code = At<uint8_t*>(stack, Frame_Code);
        uint8_t* start = code;
        FString text[4]{};
        for (auto& s : text)
            Step(stack, &s);
        code = start;
        const auto narrow = [](const FString& s) {
            std::string out;
            for (int32_t i = 0; s.Data && i < s.ArrayNum && s.Data[i]; i++)
                out += static_cast<char>(s.Data[i] < 128 ? s.Data[i] : '?');
            return out;
        };
        spdlog::info("TraceObjectives: AddObjectiveToMission id '{}' ({} {})", narrow(text[3]), narrow(text[1]), narrow(text[2]));
        for (auto& s : text)
            if (s.Data)
                (*static_cast<Free_t**>(scct::GMalloc))[2](scct::GMalloc, s.Data);
        g_original(object, stack, result);
    }
}

FEATURE(PostInit, ObjectiveTrace)
{
    if (!bTraceObjectives)
        return;
    auto& slot = Natives()[iNative_AddObjective];
    if (!scct::IsExeCode(reinterpret_cast<uintptr_t>(slot)))
    {
        spdlog::error("ObjectiveTrace: native {} at {:08X} is not exe code, not installed", iNative_AddObjective,
                      reinterpret_cast<uintptr_t>(slot));
        return;
    }
    auto& remove = Natives()[2222];
    if (scct::IsExeCode(reinterpret_cast<uintptr_t>(remove)))
    {
        g_remove = remove;
        remove = reinterpret_cast<Native_t>(&execRemoveObjective);
    }
    g_original = slot;
    slot = reinterpret_cast<Native_t>(&execAddObjective);
    spdlog::info("ObjectiveTrace: AddObjectiveToMission (native {}) is logged", iNative_AddObjective);
}

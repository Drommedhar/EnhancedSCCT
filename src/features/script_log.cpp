#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// Restore UnrealScript Log(). The retail execLog still parses its parameters, but its
// debugf call was compiled out, preventing Log() messages from reaching the log file.

namespace
{
    constexpr int       iNative_Log    = 231;
    constexpr int32_t   NAME_ScriptLog = 0x302;     // the exe's own default Tag
    constexpr uint8_t   EX_DebugInfo   = 0x42;

    constexpr ptrdiff_t Frame_Object = 0x08;
    constexpr ptrdiff_t Frame_Code   = 0x0C;

    struct FString { wchar_t* Data; int32_t ArrayNum; int32_t ArrayMax; };

    using Native_t    = void(__thiscall*)(void* object, void* stack, void* result);
    using Serialize_t = void(__thiscall*)(void* device, const wchar_t* data, int32_t event);
    using Free_t      = void(__thiscall*)(void* self, void* ptr);

    SafetyHookInline g_execLog{};
    void**           g_log = nullptr;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Native_t* Natives()
    {
        return reinterpret_cast<Native_t*>(&scct::GNatives);
    }

    // P_GET_*, as execLog inlines FFrame::Step
    void Step(void* stack, void* result)
    {
        auto& code = At<uint8_t*>(stack, Frame_Code);
        Natives()[*code++](At<void*>(stack, Frame_Object), stack, result);
    }

    void __fastcall execLog(void*, void*, void* stack, void*)
    {
        FString s{};
        int32_t tag  = NAME_ScriptLog;
        int32_t flag = 0;

        Step(stack, &s);
        Step(stack, &tag);
        Step(stack, &flag);

        auto& code = At<uint8_t*>(stack, Frame_Code);
        if (*++code == EX_DebugInfo)
        {
            ++code;
            Natives()[EX_DebugInfo](At<void*>(stack, Frame_Object), stack, nullptr);
        }

        if (auto log = *g_log; log && s.Data)
            (*static_cast<Serialize_t**>(log))[0](log, s.Data, tag);

        if (s.Data)
            (*static_cast<Free_t**>(scct::GMalloc))[2](scct::GMalloc, s.Data);
    }
}

FEATURE(PostInit, ScriptLog)
{
    auto glogStore = hook::pattern("8B 4D 14 8B 55 18 8B 45 1C 89 0D ? ? ? ?"); // 10CD074C, appInit
    if (glogStore.size() != 1)
    {
        spdlog::error("ScriptLog: GLog not found, not installed");
        return;
    }

    g_log = *glogStore.get_first<void**>(0x0B);

    auto target = reinterpret_cast<uintptr_t>(Natives()[iNative_Log]);
    static constexpr uint8_t expected[] = { 0x83, 0xEC, 0x10, 0x56, 0x8B, 0x74, 0x24, 0x18, 0x8B, 0x46, 0x0C, 0x8B, 0x4E, 0x08, 0x57, 0x33, 0xFF };

    if (!scct::IsExeCode(target) || !std::equal(std::begin(expected), std::end(expected), reinterpret_cast<const uint8_t*>(target)))
    {
        spdlog::error("ScriptLog: execLog at {:08X} is not the expected code, not installed", target);
        return;
    }

    g_execLog = safetyhook::create_inline(reinterpret_cast<void*>(target), execLog);

    spdlog::info("ScriptLog: hook at {:08X} {}, GLog at {:08X}", target, g_execLog ? "installed" : "FAILED", reinterpret_cast<uintptr_t>(g_log));
}

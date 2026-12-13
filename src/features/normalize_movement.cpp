#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_addrs.h"
#include "session_attributes.hpp"

// PlayerInput.NormalizeMovement, declared native(4000) in UnrealScript. Determines whether diagonal movement
// is normalized so moving diagonally is no faster than moving in one direction.
// 
// Co-op uses the host's setting to prevent desyncs, as input is passed between both players' machines.

static Config::Value bNormalizeMovement("Input", "NormalizeMovement", true);

bool TimeDemoStockInput();   // fps_limit.cpp

namespace
{
    constexpr int       kNative        = 4000;         // 3973..4095 are unused by the exe and the script
    constexpr uint8_t   EX_DebugInfo   = 0x42;
    constexpr const wchar_t* SessionKey = L"ESCCT_NormalizeMovement";

    constexpr ptrdiff_t Frame_Object         = 0x08;
    constexpr ptrdiff_t Frame_Code           = 0x0C;
    constexpr ptrdiff_t Engine_bOnline       = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer  = 0xA8;
    constexpr ptrdiff_t Engine_bRecordReplay = 0xB8;

    using Native_t = void(__thiscall*)(void* object, void* stack, void* result);

    // The current net session's setting: the host's own when it publishes, the session's when a client reads it.
    // A session without the key comes from a host that does not normalize.
    bool g_sessionValue = false;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Native_t* Natives()
    {
        return reinterpret_cast<Native_t*>(&scct::GNatives);
    }

    bool IsNetSession()
    {
        auto engine = scct::GEngine;
        return engine && ((At<int>(engine, Engine_bMultiplayer) && At<int>(engine, Engine_bOnline)) || At<int>(engine, Engine_bRecordReplay));
    }

    std::wstring Provide()
    {
        g_sessionValue = bNormalizeMovement != 0;
        return g_sessionValue ? L"1" : L"0";
    }

    void Receive(const wchar_t* value)
    {
        g_sessionValue = value && wcscmp(value, L"0") != 0;
    }

    void __fastcall execNormalizeMovement(void* self, void*, void* stack, uint32_t* result)
    {
        // P_FINISH as the exe's own natives inline it
        auto& code = At<uint8_t*>(stack, Frame_Code);
        if (*++code == EX_DebugInfo)
        {
            ++code;
            Natives()[EX_DebugInfo](At<void*>(stack, Frame_Object), stack, nullptr);
        }

        // A timedemo replays keys the original game recorded, which did not normalize
        *result = IsNetSession() ? g_sessionValue : bNormalizeMovement != 0 && !TimeDemoStockInput();
    }
}

FEATURE(PostInit, NormalizeMovement)
{
    // execUndefined, what every unregistered slot holds
    auto execUndefined = hook::pattern("8B 44 24 04 8B 48 0C 0F B6 51 FF 52");
    if (execUndefined.size() != 1)
    {
        spdlog::error("NormalizeMovement: pattern not found; NormalizeMovement not registered");
        return;
    }

    auto& slot = Natives()[kNative];
    if (reinterpret_cast<void*>(slot) != execUndefined.get_first(0))
    {
        spdlog::error("NormalizeMovement: native {} holds {:08X}, not execUndefined; NormalizeMovement not registered",
            kNative, reinterpret_cast<uintptr_t>(slot));
        return;
    }

    slot = reinterpret_cast<Native_t>(&execNormalizeMovement);
    SessionAttributes_Register(SessionKey, Provide, Receive);
    spdlog::info("NormalizeMovement: PlayerInput.NormalizeMovement is native {}; {} solo, the host's setting in co-op",
        kNative, bNormalizeMovement ? "on" : "off");
}

#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"
#include "sdl_controller.hpp"

// EPlayerController.IsUsingController, declared native(4000) in UnrealScript. The exe fills its whole native table
// before WinMain, so a free slot written after appInit remains available for the function bound to it later.

namespace
{
    constexpr int       kNative        = 4000;          // 3973..4095 are unused by the exe and the script
    constexpr uint8_t   EX_DebugInfo   = 0x42;

    constexpr ptrdiff_t Frame_Object         = 0x08;
    constexpr ptrdiff_t Frame_Code           = 0x0C;
    constexpr ptrdiff_t Engine_bOnline       = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer  = 0xA8;
    constexpr ptrdiff_t Engine_bRecordReplay = 0xB8;

    using Native_t = void(__thiscall*)(void* object, void* stack, void* result);

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    Native_t* Natives()
    {
        return reinterpret_cast<Native_t*>(&scct::GNatives);
    }

    // Co-op replays each player's input on both machines, so an answer that only this machine knows would
    // send them down different branches.
    bool IsNetSession()
    {
        auto engine = scct::GEngine;
        return engine && ((At<int>(engine, Engine_bMultiplayer) && At<int>(engine, Engine_bOnline)) || At<int>(engine, Engine_bRecordReplay));
    }

    void __fastcall execIsUsingController(void* self, void*, void* stack, uint32_t* result)
    {
        // P_FINISH as the exe's own natives inline it
        auto& code = At<uint8_t*>(stack, Frame_Code);
        if (*++code == EX_DebugInfo)
        {
            ++code;
            Natives()[EX_DebugInfo](At<void*>(stack, Frame_Object), stack, nullptr);
        }

        *result = SDLController_InUse() && !IsNetSession();
    }
}

FEATURE(PostInit, ControllerInUse)
{
    // execUndefined, what every unregistered slot holds
    auto execUndefined = hook::pattern("8B 44 24 04 8B 48 0C 0F B6 51 FF 52"); // 10CED8F0
    if (execUndefined.size() != 1)
    {
        spdlog::error("ControllerInUse: pattern not found; IsUsingController not registered");
        return;
    }

    auto& slot = Natives()[kNative];
    if (reinterpret_cast<void*>(slot) != execUndefined.get_first(0))
    {
        spdlog::error("ControllerInUse: native {} holds {:08X}, not execUndefined; IsUsingController not registered",
            kNative, reinterpret_cast<uintptr_t>(slot));
        return;
    }

    slot = reinterpret_cast<Native_t>(&execIsUsingController);
    spdlog::info("ControllerInUse: EPlayerController.IsUsingController is native {}", kNative);
}

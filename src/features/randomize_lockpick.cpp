#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_addrs.h"
#include "session_attributes.hpp"
#include "randomize_lockpick.hpp"

// Locks are picked via EPickLockSystem::Init, which copies the lock's combination into the pick system.
// Each copied pin gets a new direction per entry, None stays None, preserving the pin count.
//
// Co-op is lockstep, so both machines must use the same directions. The host's setting is used,
// with directions based on synchronized level time.


static Config::Value bRandomizeLockpick("General", "RandomizeLockpick", true);

namespace
{
    constexpr const wchar_t* SessionKey = L"ESCCT_RandomizeLockpick";

    constexpr ptrdiff_t Actor_Level           = 0x78;
    constexpr ptrdiff_t Level_TimeSeconds     = 0x430;
    constexpr ptrdiff_t System_PickLockSetting = 0x418;   // stPickLockInfo, Combinaison[6] first
    constexpr size_t    Pins                  = 6;
    constexpr uint8_t   PL_None               = 4;        // PL_UpLeft, PL_UpRight, PL_DownLeft, PL_DownRight are 0..3

    constexpr ptrdiff_t Engine_bOnline       = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer  = 0xA8;
    constexpr ptrdiff_t Engine_bRecordReplay = 0xB8;

    SafetyHookInline g_init{};
    bool g_sessionValue = false;   // the host's setting in the current net session

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    bool IsNetSession()
    {
        auto engine = scct::GEngine;
        return engine && ((At<int>(engine, Engine_bMultiplayer) && At<int>(engine, Engine_bOnline)) || At<int>(engine, Engine_bRecordReplay));
    }

    uint32_t Mix(uint32_t x)
    {
        x ^= x >> 16;
        x *= 0x7FEB352D;
        x ^= x >> 15;
        x *= 0x846CA68B;
        x ^= x >> 16;
        return x;
    }

    void Randomize(uint8_t* system)
    {
        auto level = At<void*>(system, Actor_Level);
        if (!level)
            return;

        const uint32_t seed = std::bit_cast<uint32_t>(At<float>(level, Level_TimeSeconds));
        auto combination = system + System_PickLockSetting;
        for (size_t pin = 0; pin < Pins; ++pin)
            if (combination[pin] != PL_None)
                combination[pin] = static_cast<uint8_t>(Mix(seed + static_cast<uint32_t>(pin) * 0x9E3779B9) & 3);
    }

    void __fastcall Init_Hook(uint8_t* system, void*, void* instigator, void* object, void* info, uint32_t telemetric)
    {
        g_init.thiscall<void>(system, instigator, object, info, telemetric);

        if (IsNetSession() ? g_sessionValue : bRandomizeLockpick != 0)
            Randomize(system);
    }

    std::wstring Provide()
    {
        g_sessionValue = bRandomizeLockpick != 0;
        return g_sessionValue ? L"1" : L"0";
    }

    void Receive(const wchar_t* value)
    {
        g_sessionValue = value && wcscmp(value, L"0") != 0;
    }
}

bool RandomizeLockpick_Enabled()
{
    return bRandomizeLockpick;
}

void RandomizeLockpick_Set(bool randomize)
{
    bRandomizeLockpick.value = randomize ? 1.0f : 0.0f;
    Config::Write(bRandomizeLockpick);
}

FEATURE(PreInit, RandomizeLockpick)
{
    auto init = hook::pattern("8B 44 24 04 53 56 8B F1 8B 8E 84 02 00 00 89 86 14 04 00 00 89 88 84 02 00 00 8B 44 24 14 8B 08 8D 96 18 04 00 00 89 0A");
    if (init.size() != 1)
    {
        spdlog::error("RandomizeLockpick: pattern not found, not installed");
        return;
    }

    g_init = safetyhook::create_inline(init.get_first(0), reinterpret_cast<void*>(Init_Hook));
    if (!g_init)
    {
        spdlog::error("RandomizeLockpick: pick lock init hook FAILED, not installed");
        return;
    }

    SessionAttributes_Register(SessionKey, Provide, Receive);
    spdlog::info("RandomizeLockpick: pick lock init at {:08X}, {} solo, the host's setting in co-op",
        reinterpret_cast<uintptr_t>(init.get_first(0)), bRandomizeLockpick ? "on" : "off");
}

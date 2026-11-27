#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "coop_netsync.hpp"
#include "session_attributes.hpp"

static Config::Value nTickRate("Coop", "TickRate", 0);
static Config::Value nInputDelayFloorMs("Coop", "InputDelayFloorMs", 50);

int32_t CoopNetSync_TickRate()
{
    return nTickRate;
}

int32_t CoopNetSync_InputDelayFloorMs()
{
    return nInputDelayFloorMs;
}

void CoopNetSync_SetTickRate(int32_t rate)
{
    nTickRate.value = static_cast<float>(rate);
    Config::Write(nTickRate);
    spdlog::info("CoopNetSync: TickRate {} saved", rate);
}

void CoopNetSync_SetInputDelayFloorMs(int32_t floorMs)
{
    nInputDelayFloorMs.value = static_cast<float>(floorMs);
    Config::Write(nInputDelayFloorMs);
    spdlog::info("CoopNetSync: InputDelayFloorMs {} saved", floorMs);
}

namespace
{
    constexpr const char* Setters = "6A 32 E8 ? ? ? ? 8B 0D ? ? ? ? 6A 23 E8 ? ? ? ? 8B 0D ? ? ? ? 6A 1E"; // 1095F1A7
    constexpr ptrdiff_t   MinInputDelayImm = 0x01;
    constexpr ptrdiff_t   MaxTickRateImm   = 0x0E;

    // Both are written as PUSH imm8, which is sign-extended.
    constexpr int32_t     HighestTickRate = 127;
    constexpr int32_t     HighestInputDelayFloorMs = 127;

    // Below the real round trip a peer's input arrives after its frame is simulated, and the delay
    // settled at join is kept all mission.
    constexpr int32_t     StockInputDelayFloorMs = 50;
    constexpr int32_t     StockTickRate = 35;

    constexpr const wchar_t* TickRateKey = L"ESCCT_TickRate";
    constexpr const wchar_t* InputDelayFloorKey = L"ESCCT_InputDelayFloorMs";

    // Off: one late packet would latch the loss for the mission. Both sites must be patched together.
    static constexpr bool AllowZeroInputDelayFrames = false;

    // The netcode's delta is 1/rate but frames arrive every floor(1000/rate) ms, so game time ran fast.
    // This returns the real period, from the negotiated rate so both peers agree.
    static constexpr bool MatchDeltaToPeriod = true;

    const std::initializer_list<uint8_t> PeriodDelta = {
        0x51,                                       // PUSH ECX                  4 bytes of scratch
        0xE8, 0x00, 0x00, 0x00, 0x00,               // CALL session getter       displacement copied from the original
        0x8B, 0x80, 0x80, 0x00, 0x00, 0x00,         // MOV  EAX, [EAX+0x80]      negotiated rate, the minimum over peers
        0x8B, 0xC8,                                 // MOV  ECX, EAX
        0xB8, 0xE8, 0x03, 0x00, 0x00,               // MOV  EAX, 1000
        0x33, 0xD2,                                 // XOR  EDX, EDX
        0x85, 0xC9,                                 // TEST ECX, ECX
        0x74, 0x02,                                 // JZ   past the divide      rate 0 -> 1.0s, not 1/0
        0xF7, 0xF1,                                 // DIV  ECX                  EAX = 1000 / rate
        0x89, 0x04, 0x24,                           // MOV  [ESP], EAX
        0xDB, 0x04, 0x24,                           // FILD dword ptr [ESP]
        0xC7, 0x04, 0x24, 0xE8, 0x03, 0x00, 0x00,   // MOV  dword ptr [ESP], 1000
        0xDA, 0x34, 0x24,                           // FIDIV dword ptr [ESP]     ST0 = period_ms / 1000
        0x59,                                       // POP  ECX
        0xC3,                                       // RET
    };

    bool WriteBytes(uintptr_t at, const uint8_t* bytes, size_t size)
    {
        auto target = reinterpret_cast<void*>(at);

        DWORD previous = 0;
        if (!VirtualProtect(target, size, PAGE_EXECUTE_READWRITE, &previous))
            return false;

        std::copy(bytes, bytes + size, reinterpret_cast<uint8_t*>(at));

        VirtualProtect(target, size, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), target, size);
        return true;
    }

    bool WriteBytes(uintptr_t at, std::initializer_list<uint8_t> bytes)
    {
        return WriteBytes(at, bytes.begin(), bytes.size());
    }

    // The session setters' PUSHes, run at each mission start. A client rewrites them with the host's values
    // when it joins; hosting puts its own back.
    uintptr_t g_setters = 0;
    int32_t   g_tickRate = StockTickRate;
    int32_t   g_inputDelayFloorMs = StockInputDelayFloorMs;

    int32_t OwnTickRate()
    {
        const auto rate = static_cast<int32_t>(nTickRate);
        return rate >= 1 && rate <= HighestTickRate ? rate : StockTickRate;
    }

    int32_t OwnInputDelayFloorMs()
    {
        const auto floorMs = static_cast<int32_t>(nInputDelayFloorMs);
        return floorMs >= 0 && floorMs <= HighestInputDelayFloorMs ? floorMs : StockInputDelayFloorMs;
    }

    bool SetImm(int32_t& current, ptrdiff_t offset, int32_t value)
    {
        if (value == current)
            return true;

        const auto imm = g_setters + offset;
        if (!WriteBytes(imm, { static_cast<uint8_t>(value) }))
        {
            spdlog::error("CoopNetSync: could not write {:08X}", imm);
            return false;
        }

        current = value;
        return true;
    }

    bool SetTickRate(int32_t rate)
    {
        return SetImm(g_tickRate, MaxTickRateImm, rate);
    }

    bool SetInputDelayFloorMs(int32_t floorMs)
    {
        return SetImm(g_inputDelayFloorMs, MinInputDelayImm, floorMs);
    }

    // The host's value, or `own` when the host sent none (no EnhancedSCCT, or an older one) or an unusable one
    int32_t Parse(const wchar_t* value, int32_t lowest, int32_t highest, int32_t own)
    {
        if (!value || !*value)
            return own;

        wchar_t* end = nullptr;
        const long parsed = wcstol(value, &end, 10);
        return *end == L'\0' && parsed >= lowest && parsed <= highest ? static_cast<int32_t>(parsed) : own;
    }

    std::wstring ProvideTickRate()
    {
        SetTickRate(OwnTickRate());
        spdlog::info("CoopNetSync: hosting with ceiling {} Hz", g_tickRate);
        return std::to_wstring(g_tickRate);
    }

    std::wstring ProvideInputDelayFloorMs()
    {
        SetInputDelayFloorMs(OwnInputDelayFloorMs());
        spdlog::info("CoopNetSync: hosting with input delay floor {} ms", g_inputDelayFloorMs);
        return std::to_wstring(g_inputDelayFloorMs);
    }

    void ReceiveTickRate(const wchar_t* value)
    {
        const auto rate = Parse(value, 1, HighestTickRate, OwnTickRate());
        if (rate != g_tickRate && SetTickRate(rate))
            spdlog::info("CoopNetSync: ceiling {} Hz, {}", rate, value ? "the host's" : "own (the host sent none)");
    }

    void ReceiveInputDelayFloorMs(const wchar_t* value)
    {
        const auto floorMs = Parse(value, 0, HighestInputDelayFloorMs, OwnInputDelayFloorMs());
        if (floorMs != g_inputDelayFloorMs && SetInputDelayFloorMs(floorMs))
            spdlog::info("CoopNetSync: input delay floor {} ms, {}", floorMs, value ? "the host's" : "own (the host sent none)");
    }

    void PatchSetters()
    {
        auto setters = hook::pattern(Setters);
        if (setters.size() != 1)
        {
            spdlog::error("CoopNetSync: pattern not found, ceiling and floor left alone and not shared");
            return;
        }
        g_setters = reinterpret_cast<uintptr_t>(setters.get_first(0));

        if (const auto rate = static_cast<int32_t>(nTickRate); rate != 0 && rate != OwnTickRate())
            spdlog::error("CoopNetSync: TickRate {} is outside 1..{}, the game's 35 is used", rate, HighestTickRate);
        if (const auto floorMs = static_cast<int32_t>(nInputDelayFloorMs); floorMs != OwnInputDelayFloorMs())
            spdlog::error("CoopNetSync: InputDelayFloorMs {} is outside 0..{}, the game's 50 is used",
                floorMs, HighestInputDelayFloorMs);

        if (SetTickRate(OwnTickRate()) && g_tickRate != StockTickRate)
            spdlog::info("CoopNetSync: ceiling {} Hz, was 35; frames will arrive every {} ms", g_tickRate, 1000 / g_tickRate);
        if (SetInputDelayFloorMs(OwnInputDelayFloorMs()) && g_inputDelayFloorMs != StockInputDelayFloorMs)
            spdlog::info("CoopNetSync: input delay floor {} ms, was {}", g_inputDelayFloorMs, StockInputDelayFloorMs);

        SessionAttributes_Register(TickRateKey, ProvideTickRate, ReceiveTickRate);
        SessionAttributes_Register(InputDelayFloorKey, ProvideInputDelayFloorMs, ReceiveInputDelayFloorMs);
    }

    void PatchZeroInputDelayFrames()
    {
        if constexpr (!AllowZeroInputDelayFrames)
            return;

        auto atStart  = hook::pattern("B8 01 00 00 00 8B 56 5C 8D 44 02 01");
        auto perFrame = hook::pattern("B9 01 00 00 00 74 02 8B C8 8B 46 5C");
        if (atStart.size() != 1 || perFrame.size() != 1)
        {
            spdlog::error("CoopNetSync: pattern not found, one-frame minimum left alone");
            return;
        }

        if (!WriteBytes(reinterpret_cast<uintptr_t>(atStart.get_first(1)), { 0x00 }) ||
            !WriteBytes(reinterpret_cast<uintptr_t>(perFrame.get_first(1)), { 0x00 }))
        {
            spdlog::error("CoopNetSync: could not write the one-frame minimum; it may be half applied");
            return;
        }

        spdlog::info("CoopNetSync: input delay may now round down to zero frames");
    }

    void PatchDelta()
    {
        if constexpr (!MatchDeltaToPeriod)
            return;

        // GetNetDeltaTime, then the padding the replacement grows into
        auto pattern = hook::pattern("51 E8 ? ? ? ? 8B 40 7C 85 C0 89 04 24 DB 04 24 7D 06 D8 05 ? ? ? ? D8 3D ? ? ? ? 59 C3 CC CC CC CC CC CC CC CC CC CC CC CC");
        if (pattern.size() != 1)
        {
            spdlog::error("CoopNetSync: pattern not found, delta left alone");
            return;
        }

        auto delta = reinterpret_cast<uintptr_t>(pattern.get_first(0));
        std::vector<uint8_t> replacement(PeriodDelta);
        std::copy_n(reinterpret_cast<const uint8_t*>(delta) + 2, 4, replacement.begin() + 2);

        if (!WriteBytes(delta, replacement.data(), replacement.size()))
        {
            spdlog::error("CoopNetSync: could not write {:08X}, delta left alone", delta);
            return;
        }

        spdlog::info("CoopNetSync: delta at {:08X} now floor(1000/rate)/1000 off the negotiated rate", delta);
    }
}

// Both machines need the same values: the session runs at the lowest peer's rate, and different delay floors
// commit inputs on different frames. So the host's travel with the session and the client takes them.
FEATURE(PreInit, CoopNetSync)
{
    PatchSetters();
    PatchZeroInputDelayFrames();
    PatchDelta();
}

int32_t CoopNetSync_SessionTickRate()
{
    return g_tickRate;
}

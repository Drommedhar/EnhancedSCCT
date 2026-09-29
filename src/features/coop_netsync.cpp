#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"

static Config::Value nTickRate("Coop", "TickRate", 0);
static Config::Value nInputDelayFloorMs("Coop", "InputDelayFloorMs", 50);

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

    void PatchCeiling()
    {
        auto rate = static_cast<int32_t>(nTickRate);
        if (rate == 0)
            return;

        if (rate < 1 || rate > HighestTickRate)
        {
            spdlog::error("CoopNetSync: TickRate {} is outside 1..{}, ceiling left alone", rate, HighestTickRate);
            return;
        }

        auto setters = hook::pattern(Setters);
        if (setters.size() != 1)
        {
            spdlog::error("CoopNetSync: pattern not found, ceiling left alone");
            return;
        }

        auto imm = reinterpret_cast<uintptr_t>(setters.get_first(MaxTickRateImm));
        if (!WriteBytes(imm, { static_cast<uint8_t>(rate) }))
        {
            spdlog::error("CoopNetSync: could not write {:08X}, ceiling left alone", imm);
            return;
        }

        spdlog::info("CoopNetSync: ceiling {} Hz, was 35; frames will arrive every {} ms",
            rate, 1000 / rate);
    }

    void PatchInputDelayFloor()
    {
        auto floorMs = static_cast<int32_t>(nInputDelayFloorMs);
        if (floorMs == StockInputDelayFloorMs)
            return;

        if (floorMs < 0 || floorMs > HighestInputDelayFloorMs)
        {
            spdlog::error("CoopNetSync: InputDelayFloorMs {} is outside 0..{}, floor left alone",
                floorMs, HighestInputDelayFloorMs);
            return;
        }

        auto setters = hook::pattern(Setters);
        if (setters.size() != 1)
        {
            spdlog::error("CoopNetSync: pattern not found, floor left alone");
            return;
        }

        auto imm = reinterpret_cast<uintptr_t>(setters.get_first(MinInputDelayImm));
        if (!WriteBytes(imm, { static_cast<uint8_t>(floorMs) }))
        {
            spdlog::error("CoopNetSync: could not write {:08X}, floor left alone", imm);
            return;
        }

        spdlog::info("CoopNetSync: input delay floor {} ms, was {}", floorMs, StockInputDelayFloorMs);
    }

    void PatchZeroInputDelayFrames()
    {
        if constexpr (!AllowZeroInputDelayFrames)
            return;

        auto atStart  = hook::pattern("B8 01 00 00 00 8B 56 5C 8D 44 02 01"); // 10DF39C7
        auto perFrame = hook::pattern("B9 01 00 00 00 74 02 8B C8 8B 46 5C"); // 10DF405D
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
        auto pattern = hook::pattern("51 E8 ? ? ? ? 8B 40 7C 85 C0 89 04 24 DB 04 24 7D 06 D8 05 ? ? ? ? D8 3D ? ? ? ? 59 C3 CC CC CC CC CC CC CC CC CC CC CC CC"); // 1095CED0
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

// Both machines need the same values. The session runs at the lowest peer's rate, and different
// delay floors commit inputs on different frames.
FEATURE(PreInit, CoopNetSync)
{
    PatchCeiling();
    PatchInputDelayFloor();
    PatchZeroInputDelayFrames();
    PatchDelta();
}

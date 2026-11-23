#include "stdafx.h"
#include "feature.hpp"

// The retail game ends a co-op session the same way whatever the cause, so each trigger is logged here: the
// lockstep wait running out, a desync caught by Net-Z's checksums or checked values, the other player's net
// object going away, and a Net-Z connection going faulty.

namespace
{
    constexpr ULONGLONG LateInputLogMs = 1000;

    // SyncSim
    constexpr ptrdiff_t SyncSim_Frame = 0x5C;

    // PRUDP endpoint
    constexpr ptrdiff_t EndPoint_SilenceLimitMs = 0xE8;

    SafetyHookMid g_syncResult{};
    SafetyHookMid g_stallLimit{};
    SafetyHookMid g_peerLeft{};
    SafetyHookMid g_checksumMismatch{};
    SafetyHookMid g_checkedValueMismatch{};
    SafetyHookMid g_connectionFault{};

    const int32_t* g_netTicks = nullptr;
    float          g_stallLimitLate = 0.0f;
    float          g_stallLimitEarly = 0.0f;

    uint32_t  g_last = 0;
    ULONGLONG g_stallSince = 0;
    bool      g_mismatchLogged = false;

    const char* Describe(uint32_t result)
    {
        switch (result)
        {
        case 3: return "a station's simulation checksum differs from this machine's (desync), the session ends";
        case 5: return "playback divergence, the session ends";
        case 6: return "the simulation has stopped";
        default: return nullptr;
        }
    }

    void SyncResult(SafetyHookContext& ctx)
    {
        const uint32_t result = static_cast<uint32_t>(ctx.eax);
        if (result == 2)
        {
            if (!g_stallSince)
                g_stallSince = GetTickCount64();
            return;
        }

        if (result == 0 || result == 4)
        {
            if (g_stallSince)
            {
                const ULONGLONG late = GetTickCount64() - g_stallSince;
                if (late >= LateInputLogMs)
                    spdlog::info("CoopDisconnectReason: the peer's input was {} ms late", late);
                g_stallSince = 0;
            }
            g_mismatchLogged = false;
        }
        else if (result != 1)
        {
            g_stallSince = 0;
        }

        if (result == g_last)
            return;
        g_last = result;
        if (auto text = Describe(result))
            spdlog::info("CoopDisconnectReason: sync result {}, {}, frame {}", result, text,
                *reinterpret_cast<uint32_t*>(ctx.esi + SyncSim_Frame));
    }

    void StallLimit(SafetyHookContext&)
    {
        const float limit = *g_netTicks > 5 ? g_stallLimitLate : g_stallLimitEarly;
        spdlog::info("CoopDisconnectReason: no input from the peer for {} ms, past the {} s limit; the session ends",
            g_stallSince ? GetTickCount64() - g_stallSince : 0, limit);
        g_stallSince = 0;
    }

    void PeerLeft(SafetyHookContext&)
    {
        g_stallSince = 0;
        spdlog::info("CoopDisconnectReason: the other player's net object was removed during the mission "
                     "(Net-Z dropped its station); the session ends");
    }

    void ChecksumMismatch(SafetyHookContext& ctx)
    {
        if (g_mismatchLogged)
            return;
        g_mismatchLogged = true;
        spdlog::info("CoopDisconnectReason: a per-frame state checksum differs from the peer's, frame {}",
            *reinterpret_cast<uint32_t*>(ctx.eax + SyncSim_Frame));
    }

    void CheckedValueMismatch(SafetyHookContext& ctx)
    {
        if (g_mismatchLogged)
            return;
        g_mismatchLogged = true;
        spdlog::info("CoopDisconnectReason: a checked replicated value differs from the peer's (checker {:08X}), frame {}",
            *reinterpret_cast<uint32_t*>(ctx.esp), *reinterpret_cast<uint32_t*>(ctx.ecx + SyncSim_Frame));
    }

    void ConnectionFault(SafetyHookContext& ctx)
    {
        const uint32_t reason = *reinterpret_cast<uint32_t*>(ctx.esp + 4);
        if (reason == 2)
            spdlog::info("CoopDisconnectReason: a Net-Z connection went faulty, nothing received for over {} ms",
                *reinterpret_cast<uint32_t*>(ctx.ecx + EndPoint_SilenceLimitMs));
        else
            spdlog::info("CoopDisconnectReason: a Net-Z connection went faulty, reason {:08X}", reason);
    }
}

FEATURE(PreInit, CoopDisconnectReason)
{
    auto sync = hook::pattern("51 E8 ? ? ? ? 8B 50 04 8B 00 83 C4 04 52 50 8B CE E8 ? ? ? ? 83 F8 06 77 D2 FF 24 85 ? ? ? ? A1 ? ? ? ? 85 C0 74 C2 E8 ? ? ? ? 83 3D ? ? ? ? 05 7E 08 D9 05 ? ? ? ? EB 06 D9 05 ? ? ? ? D9 C9 DC 64 24 08 D9 C9 DE D9 DF E0 F6 C4 41 7A 95 A1 ? ? ? ? 85 C0 0F 84 B3 00 00 00 8B 40 44");
    auto peerLeft = hook::pattern("A1 ? ? ? ? 85 C0 74 13 83 78 68 03 75 0D 6A 01 68 ? ? ? ? FF 15 ? ? ? ? 8B 8C 24 94 09 00 00 5E");
    auto checksum = hook::pattern("E8 ? ? ? ? C6 80 91 0A 00 00 01 C6 86 A2 00 00 00 01");
    auto checked = hook::pattern("C6 81 91 0A 00 00 01 C3");
    auto fault = hook::pattern("56 8B F1 8B 06 FF 50 14 84 C0 75 1E 8B 16 8B CE FF 52 18 84 C0 75 13 83 7E 20 01 75 79");
    if (sync.size() != 1 || peerLeft.size() != 1 || checksum.size() != 1 || checked.size() != 1 || fault.size() != 1)
    {
        spdlog::error("CoopDisconnectReason: pattern not found (sync {}, peer left {}, checksum {}, checked value {}, fault {}), not installed",
            sync.size(), peerLeft.size(), checksum.size(), checked.size(), fault.size());
        return;
    }

    g_netTicks = *sync.get_first<const int32_t*>(0x33);
    g_stallLimitLate = **sync.get_first<const float*>(0x3C);
    g_stallLimitEarly = **sync.get_first<const float*>(0x44);

    g_syncResult = safetyhook::create_mid(sync.get_first(0x17), SyncResult);
    g_stallLimit = safetyhook::create_mid(sync.get_first(0x59), StallLimit);
    g_peerLeft = safetyhook::create_mid(peerLeft.get_first(0x0F), PeerLeft);
    g_checksumMismatch = safetyhook::create_mid(checksum.get_first(0x05), ChecksumMismatch);
    g_checkedValueMismatch = safetyhook::create_mid(checked.get_first(), CheckedValueMismatch);
    g_connectionFault = safetyhook::create_mid(fault.get_first(), ConnectionFault);
    if (!g_syncResult || !g_stallLimit || !g_peerLeft || !g_checksumMismatch || !g_checkedValueMismatch || !g_connectionFault)
    {
        spdlog::error("CoopDisconnectReason: a hook FAILED");
        return;
    }

    spdlog::info("CoopDisconnectReason: installed, lockstep wait limit {} s ({} s in the first network ticks)",
        g_stallLimitLate, g_stallLimitEarly);
}

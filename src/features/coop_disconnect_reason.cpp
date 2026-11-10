#include "stdafx.h"
#include "feature.hpp"

// The retail log reports all co-op disconnects as the same generic message, but the sync result
// identifies the actual cause, such as a checksum mismatch, a stalled peer, or a session error.

namespace
{
    SafetyHookMid g_syncResult{};
    uint32_t      g_last = 0;

    const char* Describe(uint32_t result)
    {
        switch (result)
        {
        case 2: return "peer stalled past the wait limit";
        case 3: return "session error";
        case 5: return "playback divergence (the two simulations no longer match)";
        case 6: return "session ended";
        default: return nullptr;
        }
    }

    void SyncResult(SafetyHookContext& ctx)
    {
        const uint32_t result = static_cast<uint32_t>(ctx.eax);
        if (result == g_last)
            return;
        g_last = result;
        if (auto text = Describe(result))
            spdlog::info("CoopDisconnectReason: sync result {}, {}", result, text);
    }
}

FEATURE(PreInit, CoopDisconnectReason)
{
    auto pattern = hook::pattern("51 E8 ? ? ? ? 8B 50 04 8B 00 83 C4 04 52 50 8B CE E8 ? ? ? ? 83 F8 06 77 D2");
    if (pattern.size() != 1)
    {
        spdlog::error("CoopDisconnectReason: pattern not found, not installed");
        return;
    }

    g_syncResult = safetyhook::create_mid(pattern.get_first(0x17), SyncResult);
    if (!g_syncResult)
        spdlog::error("CoopDisconnectReason: hook FAILED");
}

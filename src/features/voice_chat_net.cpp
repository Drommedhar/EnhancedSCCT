#include "stdafx.h"
#include "dvoice_abi.h"
#include "voice_chat.hpp"

#include <chrono>

namespace
{
    struct TalkerStats
    {
        std::chrono::steady_clock::time_point windowStart = std::chrono::steady_clock::now();
        int      packets = 0;
        int      bytes = 0;
        int      skipped = 0;
        int      late = 0;
        uint16_t lastSequence = 0;
        bool     heard = false;
    };

    std::mutex                    s_statsLock;
    std::map<DWORD, TalkerStats>  s_stats;

    void CountReceived(DWORD talker, uint16_t sequence, int bytes)
    {
        std::lock_guard lock(s_statsLock);
        TalkerStats& stats = s_stats[talker];
        if (stats.heard)
        {
            const uint16_t expected = static_cast<uint16_t>(stats.lastSequence + 1);
            const int16_t ahead = static_cast<int16_t>(sequence - expected);
            if (ahead > 0)
                stats.skipped += ahead;
            else if (ahead < 0)
                ++stats.late;
        }
        if (!stats.heard || static_cast<int16_t>(sequence - stats.lastSequence) > 0)
            stats.lastSequence = sequence;
        stats.heard = true;
        ++stats.packets;
        stats.bytes += bytes;

        const auto now = std::chrono::steady_clock::now();
        if (now - stats.windowStart >= std::chrono::seconds(1))
        {
            // Sends are unordered, so a sequence skipped over and then arrived late is reordering,
            // not loss. Only skipped minus late went missing.
            if constexpr (bVoiceChatStatsLog)
                spdlog::info("VoiceChat: from {:X}: {} packets, {} bytes, {} out of order, {} missing in the last second",
                    talker, stats.packets, stats.bytes, stats.late, std::max(0, stats.skipped - stats.late));
            stats.windowStart = now;
            stats.packets = 0;
            stats.bytes = 0;
            stats.skipped = 0;
            stats.late = 0;
        }
    }
}

bool VoiceChat_ReceivePacket(DWORD talker, const uint8_t* data, DWORD bytes)
{
    if (!data || bytes < sizeof(VoiceChatHeader))
        return false;

    VoiceChatHeader header;
    memcpy(&header, data, sizeof(header));
    if (memcmp(header.magic, VoiceChatMagic, sizeof(VoiceChatMagic)) != 0)
        return false;

    const DWORD payload = bytes - sizeof(VoiceChatHeader);
    if (header.version != VoiceChatVersion || header.kind != VoiceChatOpus || payload == 0 || payload > sizeof(VoiceChatFrameOut::data))
    {
        static bool warned = false;
        if (!std::exchange(warned, true))
            spdlog::warn("VoiceChat: voice packet from {:X} with version {}, kind {}, {} bytes, dropped - both ends need the same build",
                talker, header.version, header.kind, payload);
        return true;
    }

    VoiceChat_Receive(talker, header.sequence, data + sizeof(VoiceChatHeader), static_cast<int>(payload));
    CountReceived(talker, header.sequence, static_cast<int>(bytes));
    return true;
}

void VoiceChat_TalkerGone(DWORD talker)
{
    VoiceChat_DropTalker(talker);
    std::lock_guard lock(s_statsLock);
    s_stats.erase(talker);
}

HRESULT VoiceChat_SendFrame(dvoice::IDirectPlay8Peer* peer, uint16_t sequence, const uint8_t* payload, int bytes)
{
    uint8_t packet[sizeof(VoiceChatHeader) + sizeof(VoiceChatFrameOut::data)];
    bytes = std::clamp(bytes, 0, static_cast<int>(sizeof(VoiceChatFrameOut::data)));

    VoiceChatHeader header{};
    memcpy(header.magic, VoiceChatMagic, sizeof(VoiceChatMagic));
    header.version = VoiceChatVersion;
    header.kind = VoiceChatOpus;
    header.sequence = sequence;
    memcpy(packet, &header, sizeof(header));
    memcpy(packet + sizeof(header), payload, bytes);

    dvoice::DPN_BUFFER_DESC buffer{ static_cast<DWORD>(sizeof(header) + bytes), packet };
    dvoice::DPNHANDLE handle = 0;

    return peer->SendTo(dvoice::DPNID_ALL_PLAYERS_GROUP, &buffer, 1, 0, nullptr, &handle, 0);
}

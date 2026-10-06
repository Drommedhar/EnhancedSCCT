#include "stdafx.h"
#include "config.hpp"
#include "voice_chat.hpp"

#include <atomic>
#include <chrono>

#include <opus.h>
#include <SDL3/SDL.h>
#pragma comment(lib, "SDL3-static.lib")

static Config::Value iPeakScale("VoiceChat", "PeakScale", 100);
static Config::String sInputDevice("VoiceChat", "InputDevice", "");

namespace
{
    const SDL_AudioSpec VoiceSpec{ SDL_AUDIO_S16, 1, VoiceChatRate };

    constexpr int Bitrate    = 16000;
    constexpr int Complexity = 10;

    // Playback starts after TargetFrames are buffered. Gaps are concealed for at most
    // MaxConcealed frames. Queues deeper than MaxQueued drop the oldest frames.
    constexpr int TargetFrames = 2;    // 40 ms
    constexpr int MaxConcealed = 3;    // 60 ms
    constexpr int MaxQueued    = 10;   // 200 ms

    // Opened and closed on the game thread, read by the voice worker
    std::mutex       s_captureLock;
    SDL_AudioStream* s_capture = nullptr;
    OpusEncoder*     s_encoder = nullptr;

    struct Talker
    {
        DWORD            id = 0;
        SDL_AudioStream* stream = nullptr;
        OpusDecoder*     decoder = nullptr;

        // Fed from DirectPlay8's receive threads, drained from SDL's playback thread.
        std::mutex                                 lock;
        std::map<uint16_t, std::vector<uint8_t>>  queue;   // by sequence, wrapped
        bool     playing = false;
        uint16_t next = 0;
        int      concealed = 0;

        // Counted since the last report
        std::chrono::steady_clock::time_point reportStart = std::chrono::steady_clock::now();
        int played = 0, plc = 0, late = 0, skipped = 0, rebuffers = 0, depthSum = 0, depthMax = 0, pulls = 0;
    };

    // Opened and closed on the game thread. Talkers are added and dropped from DirectPlay8 threads.
    // Lock order is s_playbackLock, then a stream's lock, then a talker's.
    std::mutex                s_playbackLock;
    SDL_AudioDeviceID         s_playback = 0;
    std::map<DWORD, Talker*>  s_talkers;

    bool SequenceBefore(uint16_t a, uint16_t b)
    {
        return static_cast<int16_t>(a - b) < 0;
    }

    void Report(Talker& talker)
    {
        const auto now = std::chrono::steady_clock::now();
        if (now - talker.reportStart < std::chrono::seconds(10))
            return;

        if constexpr (bVoiceChatStatsLog)
            spdlog::info("VoiceChat: talker {:X} over 10 s: {} frames decoded, {} concealed, {} late, {} skipped, {} rebuffers, queue avg {:.1f} max {}",
                talker.id, talker.played, talker.plc, talker.late, talker.skipped, talker.rebuffers,
                talker.pulls ? static_cast<double>(talker.depthSum) / talker.pulls : 0.0, talker.depthMax);

        talker.reportStart = now;
        talker.played = talker.plc = talker.late = talker.skipped = talker.rebuffers = 0;
        talker.depthSum = talker.depthMax = talker.pulls = 0;
    }

    uint16_t OldestQueued(const Talker& talker)
    {
        uint16_t oldest = talker.queue.begin()->first;
        for (const auto& [sequence, packet] : talker.queue)
            if (SequenceBefore(sequence, oldest))
                oldest = sequence;
        return oldest;
    }

    // One 20 ms frame of this talker's voice, or false while they are silent.
    bool PullFrame(Talker& talker, int16_t (&pcm)[VoiceChatFrame])
    {
        std::lock_guard lock(talker.lock);

        const int depth = static_cast<int>(talker.queue.size());
        talker.depthSum += depth;
        talker.depthMax = std::max(talker.depthMax, depth);
        ++talker.pulls;
        Report(talker);

        if (!talker.playing)
        {
            if (depth < TargetFrames)
                return false;

            talker.playing = true;
            talker.next = OldestQueued(talker);
            talker.concealed = 0;
            ++talker.rebuffers;
        }

        while (static_cast<int>(talker.queue.size()) > MaxQueued)
        {
            const uint16_t oldest = OldestQueued(talker);
            talker.queue.erase(oldest);
            talker.next = static_cast<uint16_t>(oldest + 1);
            ++talker.skipped;
        }

        // A gap longer than concealment would cover is skipped rather than filled.
        if (!talker.queue.empty())
        {
            const uint16_t oldest = OldestQueued(talker);
            const int gap = static_cast<int16_t>(oldest - talker.next);
            if (gap > MaxConcealed)
            {
                talker.next = oldest;
                talker.skipped += gap;
            }
        }

        auto it = talker.queue.find(talker.next);
        if (it != talker.queue.end())
        {
            const int samples = opus_decode(talker.decoder, it->second.data(), static_cast<opus_int32>(it->second.size()), pcm, VoiceChatFrame, 0);
            talker.queue.erase(it);
            ++talker.next;
            talker.concealed = 0;
            ++talker.played;
            if (samples != VoiceChatFrame)
                std::fill(std::begin(pcm), std::end(pcm), int16_t{ 0 });
            return true;
        }

        if (talker.queue.empty() && talker.concealed >= MaxConcealed)
        {
            talker.playing = false;
            return false;
        }

        opus_decode(talker.decoder, nullptr, 0, pcm, VoiceChatFrame, 0);
        ++talker.next;
        ++talker.concealed;
        ++talker.plc;
        return true;
    }

    void SDLCALL FeedTalker(void* userdata, SDL_AudioStream* stream, int additional, int)
    {
        auto& talker = *static_cast<Talker*>(userdata);
        int16_t pcm[VoiceChatFrame];
        for (int fed = 0; fed < additional; fed += static_cast<int>(sizeof(pcm)))
        {
            if (!PullFrame(talker, pcm))
                return;
            SDL_PutAudioStreamData(stream, pcm, sizeof(pcm));
        }
    }

    void DestroyTalker(Talker* talker)
    {
        // Destroying the stream waits for a callback in progress, so nothing uses the talker after.
        SDL_DestroyAudioStream(talker->stream);
        opus_decoder_destroy(talker->decoder);
        delete talker;
    }
}

namespace
{
    // The named device if SDL lists it, else Windows' default recording device. SDL's audio must be started.
    SDL_AudioDeviceID FindRecordingDevice(const std::string& wanted)
    {
        if (wanted.empty())
            return SDL_AUDIO_DEVICE_DEFAULT_RECORDING;

        int count = 0;
        SDL_AudioDeviceID* devices = SDL_GetAudioRecordingDevices(&count);
        SDL_AudioDeviceID found = 0;
        for (int i = 0; devices && i < count && !found; ++i)
        {
            const char* name = SDL_GetAudioDeviceName(devices[i]);
            if (name && wanted == name)
                found = devices[i];
        }
        SDL_free(devices);

        if (!found)
            spdlog::warn("VoiceChat: recording device \"{}\" is not connected, using the Windows default", wanted);
        return found ? found : SDL_AUDIO_DEVICE_DEFAULT_RECORDING;
    }
}

std::vector<std::string> VoiceChat_RecordingDevices()
{
    std::vector<std::string> names;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        spdlog::error("VoiceChat: SDL audio did not start: {}", SDL_GetError());
        return names;
    }

    int count = 0;
    SDL_AudioDeviceID* devices = SDL_GetAudioRecordingDevices(&count);
    for (int i = 0; devices && i < count; ++i)
        if (const char* name = SDL_GetAudioDeviceName(devices[i]))
            names.emplace_back(name);
    SDL_free(devices);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return names;
}

std::string VoiceChat_InputDevice()
{
    return sInputDevice;
}

void VoiceChat_SetInputDevice(const std::string& name)
{
    if (name == sInputDevice.text)
        return;

    sInputDevice.text = name;
    Config::Write(sInputDevice);
    spdlog::info("VoiceChat: recording device set to {}", name.empty() ? "the Windows default" : name);

    bool recording = false;
    {
        std::lock_guard lock(s_captureLock);
        recording = s_capture != nullptr;
    }
    if (recording)
    {
        VoiceChat_CloseCapture();
        VoiceChat_OpenCapture();
    }
}

int VoiceChat_CountRecordingDevices()
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        spdlog::error("VoiceChat: SDL audio did not start: {}", SDL_GetError());
        return -1;
    }

    int count = 0;
    SDL_AudioDeviceID* devices = SDL_GetAudioRecordingDevices(&count);

    static bool listed = false;
    if (!listed)
    {
        listed = true;
        const char* driver = SDL_GetCurrentAudioDriver();
        spdlog::info("VoiceChat: SDL audio driver {}, {} recording device(s)", driver ? driver : "(none)", count);
        for (int i = 0; devices && i < count; ++i)
        {
            const char* name = SDL_GetAudioDeviceName(devices[i]);
            spdlog::info("VoiceChat:   {}: {}", i, name ? name : "(unnamed)");
        }
    }

    SDL_free(devices);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return count;
}

bool VoiceChat_OpenCapture()
{
    int error = OPUS_OK;
    OpusEncoder* encoder = opus_encoder_create(VoiceChatRate, 1, OPUS_APPLICATION_VOIP, &error);
    if (!encoder)
    {
        spdlog::error("VoiceChat: opus_encoder_create failed: {}", opus_strerror(error));
        return false;
    }
    opus_encoder_ctl(encoder, OPUS_SET_BITRATE(Bitrate));
    opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(Complexity));
    opus_encoder_ctl(encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));

    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        spdlog::error("VoiceChat: SDL audio did not start: {}", SDL_GetError());
        opus_encoder_destroy(encoder);
        return false;
    }

    SDL_AudioStream* stream = SDL_OpenAudioDeviceStream(FindRecordingDevice(sInputDevice), &VoiceSpec, nullptr, nullptr);
    if (!stream)
    {
        spdlog::error("VoiceChat: the recording device did not open: {}", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        opus_encoder_destroy(encoder);
        return false;
    }

    const SDL_AudioDeviceID device = SDL_GetAudioStreamDevice(stream);
    SDL_AudioSpec deviceSpec{};
    int deviceFrames = 0;
    SDL_GetAudioDeviceFormat(device, &deviceSpec, &deviceFrames);
    const char* name = SDL_GetAudioDeviceName(device);
    spdlog::info("VoiceChat: recording from {} ({} Hz, {} ch, {} frames per buffer), sent as {} at {} Hz mono, {} bit/s, PeakScale {}",
        name ? name : "(unnamed)", deviceSpec.freq, deviceSpec.channels, deviceFrames, opus_get_version_string(), VoiceChatRate,
        Bitrate, static_cast<int>(iPeakScale));

    SDL_ResumeAudioStreamDevice(stream);

    std::lock_guard lock(s_captureLock);
    s_capture = stream;
    s_encoder = encoder;
    return true;
}

void VoiceChat_CloseCapture()
{
    SDL_AudioStream* stream = nullptr;
    {
        std::lock_guard lock(s_captureLock);
        stream = std::exchange(s_capture, nullptr);
        if (stream)
            SDL_DestroyAudioStream(stream);
        if (OpusEncoder* encoder = std::exchange(s_encoder, nullptr))
            opus_encoder_destroy(encoder);
    }

    if (stream)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        spdlog::info("VoiceChat: recording stopped");
    }
}

bool VoiceChat_ReadFrame(VoiceChatFrameOut& out)
{
    std::lock_guard lock(s_captureLock);
    int16_t frame[VoiceChatFrame];
    if (!s_capture || !s_encoder || SDL_GetAudioStreamAvailable(s_capture) < static_cast<int>(sizeof(frame)))
        return false;

    if (SDL_GetAudioStreamData(s_capture, frame, sizeof(frame)) != static_cast<int>(sizeof(frame)))
        return false;

    int loudest = 0;
    for (int16_t s : frame)
        loudest = std::max(loudest, std::abs(static_cast<int>(s)));

    // DirectPlay Voice's own curve for dwPeakLevel is not documented beyond 0..99, and the game's
    // noise threshold was tuned against it, so a linear map with a scale knob stands in for it.
    const int64_t scaled = static_cast<int64_t>(loudest) * 99 * static_cast<int>(iPeakScale) / (32767 * 100);
    out.sample = loudest;
    out.level = static_cast<uint32_t>(std::clamp<int64_t>(scaled, 0, 99));

    // Every frame is encoded, sent or not, so the encoder never jumps.
    out.bytes = opus_encode(s_encoder, frame, VoiceChatFrame, out.data, static_cast<opus_int32>(sizeof(out.data)));
    return true;
}

bool VoiceChat_OpenPlayback()
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
    {
        spdlog::error("VoiceChat: SDL audio did not start: {}", SDL_GetError());
        return false;
    }

    const SDL_AudioDeviceID device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!device)
    {
        spdlog::error("VoiceChat: the default playback device did not open: {}", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    SDL_AudioSpec deviceSpec{};
    int deviceFrames = 0;
    SDL_GetAudioDeviceFormat(device, &deviceSpec, &deviceFrames);
    const char* name = SDL_GetAudioDeviceName(device);
    spdlog::info("VoiceChat: playing to {} ({} Hz, {} ch, {} frames per buffer), buffering {} ms",
        name ? name : "(unnamed)", deviceSpec.freq, deviceSpec.channels, deviceFrames, TargetFrames * 20);

    SDL_ResumeAudioDevice(device);

    std::lock_guard lock(s_playbackLock);
    s_playback = device;
    return true;
}

void VoiceChat_ClosePlayback()
{
    SDL_AudioDeviceID device = 0;
    {
        std::lock_guard lock(s_playbackLock);
        for (auto& [id, talker] : s_talkers)
            DestroyTalker(talker);
        s_talkers.clear();

        device = std::exchange(s_playback, 0);
        if (device)
            SDL_CloseAudioDevice(device);
    }

    if (device)
    {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        spdlog::info("VoiceChat: playback stopped");
    }
}

void VoiceChat_Receive(DWORD id, uint16_t sequence, const uint8_t* packet, int bytes)
{
    std::lock_guard lock(s_playbackLock);
    if (!s_playback || bytes <= 0)
        return;

    Talker*& talker = s_talkers[id];
    if (!talker)
    {
        auto created = std::make_unique<Talker>();
        created->id = id;

        int error = OPUS_OK;
        created->decoder = opus_decoder_create(VoiceChatRate, 1, &error);

        // Bound to the device, so SDL converts each talker to its format and mixes them.
        created->stream = created->decoder ? SDL_CreateAudioStream(&VoiceSpec, &VoiceSpec) : nullptr;
        if (!created->stream ||
            !SDL_SetAudioStreamGetCallback(created->stream, FeedTalker, created.get()) ||
            !SDL_BindAudioStream(s_playback, created->stream))
        {
            spdlog::error("VoiceChat: no playback for talker {:X}: {}", id,
                created->decoder ? SDL_GetError() : opus_strerror(error));
            if (created->stream)
                SDL_DestroyAudioStream(created->stream);
            if (created->decoder)
                opus_decoder_destroy(created->decoder);
            s_talkers.erase(id);
            return;
        }

        talker = created.release();
        spdlog::info("VoiceChat: talker {:X} added to playback", id);
    }

    std::lock_guard talkerLock(talker->lock);
    if (talker->playing && SequenceBefore(sequence, talker->next))
    {
        ++talker->late;
        return;
    }
    talker->queue[sequence].assign(packet, packet + bytes);
}

void VoiceChat_DropTalker(DWORD id)
{
    std::lock_guard lock(s_playbackLock);
    auto it = s_talkers.find(id);
    if (it == s_talkers.end())
        return;

    DestroyTalker(it->second);
    s_talkers.erase(it);
    spdlog::info("VoiceChat: talker {:X} removed from playback", id);
}

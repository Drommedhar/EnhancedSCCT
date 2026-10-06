#include "stdafx.h"
#include "dvoice_abi.h"
#include "voice_chat.hpp"

#include <chrono>
#include <condition_variable>
#include <thread>

namespace
{
    HRESULT NotImplemented(const char* method)
    {
        spdlog::warn("VoiceChat: {} called, not implemented", method);
        return E_NOTIMPL;
    }

    uintptr_t Addr(const void* p) { return reinterpret_cast<uintptr_t>(p); }

    class VoiceTest final : public ComObject<VoiceTest, dvoice::IDirectPlayVoiceTest>
    {
    public:
        static constexpr const GUID& Iid = dvoice::IID_IDirectPlayVoiceTest;

        // DirectPlay Voice answered this from the result its setup wizard stored per device. There is
        // nothing to store here, SDL opens the system default devices when voice starts, so the
        // answer is whether there is a microphone to open, and the wizard path is never asked for.
        HRESULT STDMETHODCALLTYPE CheckAudioSetup(const GUID*, const GUID*, HWND, DWORD flags) override
        {
            const auto start = std::chrono::steady_clock::now();
            const int devices = VoiceChat_CountRecordingDevices();
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

            const HRESULT hr = devices < 0  ? dvoice::DVERR_SOUNDINITFAILURE
                             : devices == 0 ? dvoice::DVERR_INVALIDDEVICE
                             :                dvoice::DV_FULLDUPLEX;

            spdlog::info("VoiceChat: CheckAudioSetup flags {:X}: {} recording device(s) in {} ms, returning {:08X}",
                flags, devices, ms, static_cast<uint32_t>(hr));
            return hr;
        }
    };

    class VoiceServer final : public ComObject<VoiceServer, dvoice::IDirectPlayVoiceServer>
    {
    public:
        static constexpr const GUID& Iid = dvoice::IID_IDirectPlayVoiceServer;

        ~VoiceServer()
        {
            if (m_transport)
                m_transport->Release();
        }

        HRESULT STDMETHODCALLTYPE Initialize(IUnknown* transport, dvoice::DVMESSAGEHANDLER handler, void* context, DWORD*, DWORD maskElements) override
        {
            if (transport)
                transport->AddRef();
            if (m_transport)
                m_transport->Release();
            m_transport = transport;

            spdlog::info("VoiceChat: server initialized on transport {:08X}, handler {:08X}, context {:08X}, {} mask element(s)",
                Addr(transport), Addr(reinterpret_cast<void*>(handler)), Addr(context), maskElements);
            return S_OK;
        }

        // In a peer session, every client sends to the others itself, so the host's server object only
        // has to exist.
        HRESULT STDMETHODCALLTYPE StartSession(dvoice::DVSESSIONDESC* desc, DWORD flags) override
        {
            if (!desc || desc->dwSize != sizeof(dvoice::DVSESSIONDESC))
            {
                spdlog::error("VoiceChat: StartSession with dwSize {:X}, refused", desc ? desc->dwSize : 0);
                return E_INVALIDARG;
            }

            spdlog::info("VoiceChat: StartSession flags {:X}: session flags {:X}, type {}, compression {}, quality {}, aggressiveness {}",
                flags, desc->dwFlags, desc->dwSessionType, VoiceChat_GuidName(desc->guidCT),
                desc->dwBufferQuality, desc->dwBufferAggressiveness);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE StopSession(DWORD flags) override
        {
            spdlog::info("VoiceChat: StopSession flags {:X}", flags);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetSessionDesc(dvoice::DVSESSIONDESC*) override                  { return NotImplemented("Server::GetSessionDesc"); }
        HRESULT STDMETHODCALLTYPE SetSessionDesc(dvoice::DVSESSIONDESC*) override                  { return NotImplemented("Server::SetSessionDesc"); }
        HRESULT STDMETHODCALLTYPE GetCaps(void*) override                                          { return NotImplemented("Server::GetCaps"); }
        HRESULT STDMETHODCALLTYPE GetCompressionTypes(void*, DWORD*, DWORD*, DWORD) override       { return NotImplemented("Server::GetCompressionTypes"); }
        HRESULT STDMETHODCALLTYPE SetTransmitTargets(dvoice::DVID, dvoice::DVID*, DWORD, DWORD) override   { return NotImplemented("Server::SetTransmitTargets"); }
        HRESULT STDMETHODCALLTYPE GetTransmitTargets(dvoice::DVID, dvoice::DVID*, DWORD*, DWORD) override  { return NotImplemented("Server::GetTransmitTargets"); }
        HRESULT STDMETHODCALLTYPE SetNotifyMask(DWORD*, DWORD) override                            { return NotImplemented("Server::SetNotifyMask"); }

    private:
        IUnknown* m_transport = nullptr;
    };

    // What the voice worker uses, shared with it so the client can go away while a post is in flight.
    struct VoiceWorker
    {
        dvoice::DVMESSAGEHANDLER  handler = nullptr;
        void*                     context = nullptr;
        DWORD                     periodMs = 0;
        dvoice::IDirectPlay8Peer* peer = nullptr;   // its own reference
        std::mutex                lock;
        std::condition_variable   wake;
        bool                      stop = false;
        bool                      finished = false;

        ~VoiceWorker()
        {
            if (peer)
                peer->Release();
        }
    };

    // Voice activation opens at 2% of raw microphone scale and stays open for 300 ms after the last loud frame
    // or push to talk release, so word endings are not cut off.
    constexpr int  ActivationSample = 655;
    constexpr auto ReleaseTime = std::chrono::milliseconds(300);

    // DirectPlay Voice's Connect is asynchronous, and input arrives each notify period. The handler only queues
    // a copy for the game thread, so it is safe to call from here.
    void RunVoiceWorker(std::shared_ptr<VoiceWorker> worker)
    {
        dvoice::DVMSG_CONNECTRESULT connected{ sizeof(connected), S_OK };
        worker->handler(worker->context, dvoice::DVMSGID_CONNECTRESULT, &connected);
        spdlog::info("VoiceChat: CONNECTRESULT posted");

        auto windowStart = std::chrono::steady_clock::now();
        auto lastLoud = windowStart - ReleaseTime;
        uint32_t loudestLevel = 0;
        int loudestSample = 0;
        int frames = 0;
        int posts = 0;
        int sent = 0;
        int sentBytes = 0;
        int failed = 0;
        HRESULT lastFailure = S_OK;
        uint16_t sequence = 0;

        std::unique_lock lock(worker->lock);
        const auto period = std::chrono::milliseconds(worker->periodMs ? worker->periodMs : 20);
        while (!worker->wake.wait_for(lock, period, [&] { return worker->stop; }))
        {
            lock.unlock();

            VoiceChatFrameOut frame;
            uint32_t tickLevel = 0;
            while (VoiceChat_ReadFrame(frame))
            {
                ++frames;
                loudestSample = std::max(loudestSample, frame.sample);

                const bool pushToTalk = VoiceChat_PushToTalkActive();
                const auto now = std::chrono::steady_clock::now();
                if (pushToTalk ? VoiceChat_PushToTalkHeld() : frame.sample >= ActivationSample)
                    lastLoud = now;
                const bool live = now - lastLoud < ReleaseTime;

                // Voice activation uses the raw microphone level, while push to talk uses only what is sent
                if (!pushToTalk || live)
                    tickLevel = std::max(tickLevel, frame.level);

                if (!live || !worker->peer || frame.bytes <= 0)
                    continue;

                const HRESULT hr = VoiceChat_SendFrame(worker->peer, sequence++, frame.data, frame.bytes);
                if (SUCCEEDED(hr))
                {
                    ++sent;
                    sentBytes += frame.bytes;
                }
                else
                {
                    ++failed;
                    lastFailure = hr;
                }
            }

            if (worker->periodMs)
            {
                dvoice::DVMSG_INPUTLEVEL input{ sizeof(input), tickLevel, 0, nullptr };
                worker->handler(worker->context, dvoice::DVMSGID_INPUTLEVEL, &input);
                ++posts;
            }
            loudestLevel = std::max(loudestLevel, tickLevel);

            const auto now = std::chrono::steady_clock::now();
            if (now - windowStart >= std::chrono::seconds(1))
            {
                if constexpr (bVoiceChatStatsLog)
                    spdlog::info("VoiceChat: peak {} (sample {}), {} INPUTLEVEL posts, {} frames recorded, {} sent ({} bytes of Opus), {} failed{}",
                        loudestLevel, loudestSample, posts, frames, sent, sentBytes, failed,
                        failed ? std::format(" (last {:08X})", static_cast<uint32_t>(lastFailure)) : "");
                windowStart = now;
                loudestLevel = 0;
                loudestSample = 0;
                frames = 0;
                posts = 0;
                sent = 0;
                sentBytes = 0;
                failed = 0;
            }

            lock.lock();
        }

        worker->finished = true;
        worker->wake.notify_all();
    }

    // The game can tear voice down from inside its message handler while holding the worker lock. If the worker
    // is caught there, waiting for it would deadlock, so it is detached after 200 ms and allowed to finish.
    void StopVoiceWorker(std::thread& thread, const std::shared_ptr<VoiceWorker>& worker)
    {
        if (!thread.joinable())
            return;

        {
            std::unique_lock lock(worker->lock);
            worker->stop = true;
            worker->wake.notify_all();
            if (worker->wake.wait_for(lock, std::chrono::milliseconds(200), [&] { return worker->finished; }))
            {
                lock.unlock();
                thread.join();
                return;
            }
        }

        spdlog::warn("VoiceChat: the voice worker is inside the game's handler, left to finish that post on its own");
        thread.detach();
    }

    class VoiceClient final : public ComObject<VoiceClient, dvoice::IDirectPlayVoiceClient>
    {
    public:
        static constexpr const GUID& Iid = dvoice::IID_IDirectPlayVoiceClient;

        ~VoiceClient()
        {
            Stop();
            if (m_peer)
                m_peer->Release();
        }

        HRESULT STDMETHODCALLTYPE Initialize(IUnknown* transport, dvoice::DVMESSAGEHANDLER handler, void* context, DWORD*, DWORD maskElements) override
        {
            if (m_peer)
                m_peer->Release();
            m_peer = nullptr;

            const HRESULT hr = transport
                ? transport->QueryInterface(dvoice::IID_IDirectPlay8Peer, reinterpret_cast<void**>(&m_peer))
                : E_POINTER;
            m_handler = handler;
            m_context = context;

            spdlog::info("VoiceChat: client initialized on transport {:08X}, handler {:08X}, context {:08X}, {} mask element(s); as IDirectPlay8Peer {:08X}{}",
                Addr(transport), Addr(reinterpret_cast<void*>(handler)), Addr(context), maskElements,
                Addr(m_peer), SUCCEEDED(hr) ? "" : std::format(" ({:08X}, nothing will be sent)", static_cast<uint32_t>(hr)));
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Connect(dvoice::DVSOUNDDEVICECONFIG* sound, dvoice::DVCLIENTCONFIG* client, DWORD flags) override
        {
            if (!m_handler)
                return dvoice::DVERR_NOTINITIALIZED;

            if (!sound || !client || sound->dwSize != sizeof(dvoice::DVSOUNDDEVICECONFIG) || client->dwSize != sizeof(dvoice::DVCLIENTCONFIG))
            {
                spdlog::error("VoiceChat: Connect with sound dwSize {:X}, client dwSize {:X}, refused",
                    sound ? sound->dwSize : 0, client ? client->dwSize : 0);
                return E_INVALIDARG;
            }

            if (m_thread.joinable())
            {
                spdlog::warn("VoiceChat: Connect while already connected, ignored");
                return S_OK;
            }

            m_sound = *sound;
            m_config = *client;

            spdlog::info("VoiceChat: Connect flags {:X}: sound flags {:X}, playback {}, capture {}, window {:08X}",
                flags, m_sound.dwFlags, VoiceChat_GuidName(m_sound.guidPlaybackDevice),
                VoiceChat_GuidName(m_sound.guidCaptureDevice), Addr(m_sound.hwndAppWindow));
            spdlog::info("VoiceChat: client flags {:X}, record volume {}, playback volume {}, threshold {}, quality {}, aggressiveness {}, notify {} ms",
                m_config.dwFlags, m_config.lRecordVolume, m_config.lPlaybackVolume, static_cast<int32_t>(m_config.dwThreshold),
                m_config.dwBufferQuality, m_config.dwBufferAggressiveness, m_config.dwNotifyPeriod);

            VoiceChat_ResolvePushToTalk();

            if (!VoiceChat_OpenCapture())
                return dvoice::DVERR_SOUNDINITFAILURE;

            if (!VoiceChat_OpenPlayback())
            {
                VoiceChat_CloseCapture();
                return dvoice::DVERR_SOUNDINITFAILURE;
            }

            m_worker = std::make_shared<VoiceWorker>();
            m_worker->handler = m_handler;
            m_worker->context = m_context;
            m_worker->periodMs = m_config.dwNotifyPeriod;
            if (m_peer)
            {
                m_peer->AddRef();
                m_worker->peer = m_peer;
            }
            m_thread = std::thread(RunVoiceWorker, m_worker);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Disconnect(DWORD flags) override
        {
            spdlog::info("VoiceChat: Disconnect flags {:X}", flags);
            Stop();
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE SetTransmitTargets(dvoice::DVID* targets, DWORD count, DWORD flags) override
        {
            m_targets.assign(targets, targets + (targets ? count : 0));

            std::string list;
            for (dvoice::DVID target : m_targets)
                list += std::format("{}{:X}", list.empty() ? "" : " ", target);

            spdlog::info("VoiceChat: SetTransmitTargets flags {:X}: {}", flags, list.empty() ? "none" : list);
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetSessionDesc(dvoice::DVSESSIONDESC*) override                 { return NotImplemented("Client::GetSessionDesc"); }
        HRESULT STDMETHODCALLTYPE GetClientConfig(dvoice::DVCLIENTCONFIG*) override               { return NotImplemented("Client::GetClientConfig"); }
        HRESULT STDMETHODCALLTYPE SetClientConfig(dvoice::DVCLIENTCONFIG*) override               { return NotImplemented("Client::SetClientConfig"); }
        HRESULT STDMETHODCALLTYPE GetCaps(void*) override                                         { return NotImplemented("Client::GetCaps"); }
        HRESULT STDMETHODCALLTYPE GetCompressionTypes(void*, DWORD*, DWORD*, DWORD) override      { return NotImplemented("Client::GetCompressionTypes"); }
        HRESULT STDMETHODCALLTYPE GetTransmitTargets(dvoice::DVID*, DWORD*, DWORD) override       { return NotImplemented("Client::GetTransmitTargets"); }
        HRESULT STDMETHODCALLTYPE Create3DSoundBuffer(dvoice::DVID, void*, DWORD, DWORD, void**) override { return NotImplemented("Client::Create3DSoundBuffer"); }
        HRESULT STDMETHODCALLTYPE Delete3DSoundBuffer(dvoice::DVID, void**) override              { return NotImplemented("Client::Delete3DSoundBuffer"); }
        HRESULT STDMETHODCALLTYPE SetNotifyMask(DWORD*, DWORD) override                           { return NotImplemented("Client::SetNotifyMask"); }
        HRESULT STDMETHODCALLTYPE GetSoundDeviceConfig(dvoice::DVSOUNDDEVICECONFIG*, DWORD*) override { return NotImplemented("Client::GetSoundDeviceConfig"); }

    private:
        void Stop()
        {
            StopVoiceWorker(m_thread, m_worker);
            m_worker.reset();
            VoiceChat_CloseCapture();
            VoiceChat_ClosePlayback();
        }

        dvoice::IDirectPlay8Peer*    m_peer = nullptr;
        dvoice::DVMESSAGEHANDLER     m_handler = nullptr;
        void*                        m_context = nullptr;
        dvoice::DVSOUNDDEVICECONFIG  m_sound{};
        dvoice::DVCLIENTCONFIG       m_config{};
        std::vector<dvoice::DVID>    m_targets;
        std::shared_ptr<VoiceWorker> m_worker;
        std::thread                  m_thread;
    };
}

HRESULT VoiceChat_CreateTest(REFIID iid, void** out)   { return VoiceTest::Create(iid, out); }
HRESULT VoiceChat_CreateServer(REFIID iid, void** out) { return VoiceServer::Create(iid, out); }
HRESULT VoiceChat_CreateClient(REFIID iid, void** out) { return VoiceClient::Create(iid, out); }

#include "stdafx.h"
#include "config.hpp"
#include "dvoice_abi.h"
#include "voice_chat.hpp"
#include "direct_connect.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <chrono>
#include <condition_variable>
#include <set>
#include <thread>

static Config::Value iVoicePort("Coop", "VoicePort", 9102);

namespace
{
    using namespace std::chrono_literals;
    using Clock = std::chrono::steady_clock;

    constexpr dvoice::DPNID HostId   = 1;
    constexpr dvoice::DPNID JoinerId = 2;

    constexpr dvoice::DPNHANDLE ConnectHandle = 1;

    constexpr auto HelloEvery     = 250ms;
    constexpr auto HelloFor       = 5s;
    constexpr auto KeepaliveEvery = 1s;
    constexpr auto SilentFor      = 10s;
    constexpr long PollUs         = 50000;

#pragma pack(push, 1)
    struct HelloBody
    {
        uint32_t token;
    };

    struct WelcomeBody
    {
        uint32_t token;
        uint32_t host;
        uint32_t joiner;
    };
#pragma pack(pop)

    HRESULT NotImplemented(const char* method)
    {
        static std::mutex lock;
        static std::set<std::string_view> logged;

        std::lock_guard guard(lock);
        if (logged.insert(method).second)
            spdlog::warn("VoiceChat: {} called, not implemented", method);
        return E_NOTIMPL;
    }

    std::string Endpoint(const sockaddr_in& address)
    {
        char ip[INET_ADDRSTRLEN] = "?";
        inet_ntop(AF_INET, &address.sin_addr, ip, sizeof(ip));
        return std::format("{}:{}", ip, ntohs(address.sin_port));
    }

    bool SameEndpoint(const sockaddr_in& a, const sockaddr_in& b)
    {
        return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
    }

    HRESULT LastSocketError()
    {
        return HRESULT_FROM_WIN32(WSAGetLastError());
    }

    struct Link
    {
        Link()
        {
            WSADATA data;
            started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
        }

        ~Link()
        {
            if (sock != INVALID_SOCKET)
                closesocket(sock);
            if (started)
                WSACleanup();
        }

        bool   started = false;
        bool   host = false;
        SOCKET sock = INVALID_SOCKET;

        // The joiner's Connect, answered from the thread.
        dvoice::DPNMESSAGEHANDLER handler = nullptr;
        void*                     context = nullptr;
        void*                     connectContext = nullptr;
        std::string               hostname;
        uint16_t                  port = 0;
        uint32_t                  token = 0;

        std::mutex              lock;
        std::condition_variable wake;
        bool                    stop = false;
        bool                    finished = false;
        bool                    connected = false;
        bool                    over = false;   // the joiner's session failed or was lost: nothing more is sent
        bool                    promote = false;
        sockaddr_in             remote{};
        Clock::time_point       heard{};

        // Under lock, so the thread cannot close the socket mid-send.
        bool Send(VoiceChatKind kind, const void* body, int size, const sockaddr_in& to)
        {
            uint8_t packet[sizeof(VoiceChatHeader) + sizeof(WelcomeBody)];
            size = std::clamp(size, 0, static_cast<int>(sizeof(WelcomeBody)));

            VoiceChatHeader header{};
            memcpy(header.magic, VoiceChatMagic, sizeof(VoiceChatMagic));
            header.version = VoiceChatVersion;
            header.kind = kind;
            memcpy(packet, &header, sizeof(header));
            if (size)
                memcpy(packet + sizeof(header), body, size);

            return sock != INVALID_SOCKET && sendto(sock, reinterpret_cast<const char*>(packet), static_cast<int>(sizeof(header)) + size, 0,
                reinterpret_cast<const sockaddr*>(&to), sizeof(to)) != SOCKET_ERROR;
        }

        // Under lock. Sent twice, since there is no answer to wait for.
        void Goodbye()
        {
            if (!connected)
                return;
            Send(VoiceChatBye, nullptr, 0, remote);
            Send(VoiceChatBye, nullptr, 0, remote);
            connected = false;
        }
    };

    HRESULT OpenSocket(Link& link, uint16_t port)
    {
        link.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (link.sock == INVALID_SOCKET)
            return LastSocketError();

        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_ANY);
        local.sin_port = htons(port);
        if (bind(link.sock, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == SOCKET_ERROR)
        {
            const HRESULT hr = LastSocketError();
            closesocket(link.sock);
            link.sock = INVALID_SOCKET;
            return hr;
        }
        return S_OK;
    }

    uint16_t LocalPort(SOCKET sock)
    {
        sockaddr_in local{};
        int size = sizeof(local);
        return getsockname(sock, reinterpret_cast<sockaddr*>(&local), &size) == 0 ? ntohs(local.sin_port) : 0;
    }

    // Called from the thread, like DirectPlay8's own worker threads called it. Never under the link's
    // lock: Close takes that lock on the game thread, possibly while holding the lock this handler waits on.
    void PostConnectComplete(Link& link, HRESULT result)
    {
        {
            std::lock_guard lock(link.lock);
            if (link.stop)
            {
                spdlog::info("VoiceChat: CONNECT_COMPLETE {:08X} not posted, the peer is closing", static_cast<uint32_t>(result));
                return;
            }
        }

        dvoice::DPNMSG_CONNECT_COMPLETE message{ sizeof(message), ConnectHandle, link.connectContext, result, nullptr, 0,
            SUCCEEDED(result) ? JoinerId : 0 };
        link.handler(link.context, dvoice::DPN_MSGID_CONNECT_COMPLETE, &message);
        spdlog::info("VoiceChat: CONNECT_COMPLETE posted: {:08X}", static_cast<uint32_t>(result));
    }

    void RunLink(std::shared_ptr<Link> link)
    {
        DWORD other = link->host ? JoinerId : HostId;
        const auto started = Clock::now();
        auto lastHello = started - HelloEvery;
        auto lastKeepalive = started;
        bool connecting = !link->host;
        int hellos = 0;
        bool ignoredForeign = false;
        bool ignoredVersion = false;
        sockaddr_in refused{};
        Clock::time_point lastBind{};
        int bindFailures = 0;

        if (!link->host)
        {
            addrinfo hints{};
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_DGRAM;
            hints.ai_protocol = IPPROTO_UDP;
            addrinfo* found = nullptr;
            const int error = getaddrinfo(link->hostname.c_str(), nullptr, &hints, &found);

            if (error != 0 || !found)
            {
                spdlog::error("VoiceChat: could not resolve the host {} ({}), no voice this session", link->hostname, error);
                connecting = false;
                {
                    std::lock_guard lock(link->lock);
                    link->over = true;
                }
                PostConnectComplete(*link, dvoice::DPNERR_INVALIDHOSTADDRESS);
            }
            else
            {
                std::lock_guard lock(link->lock);
                memcpy(&link->remote, found->ai_addr, sizeof(link->remote));
                link->remote.sin_port = htons(link->port);
                spdlog::info("VoiceChat: saying hello to {} from UDP {}", Endpoint(link->remote), LocalPort(link->sock));
            }

            if (found)
                freeaddrinfo(found);
        }

        uint8_t buffer[1500];

        for (;;)
        {
            bool demoted = false;
            {
                std::lock_guard lock(link->lock);
                if (link->stop)
                    break;

                if (std::exchange(link->promote, false))
                {
                    closesocket(link->sock);
                    link->sock = INVALID_SOCKET;
                    link->host = true;
                    link->connected = false;
                    link->over = false;
                    connecting = false;
                    other = JoinerId;
                    lastBind = {};
                    demoted = true;
                    spdlog::info("VoiceChat: promoted to host");
                }

                // The old host may still hold the port for a moment as it closes its session, and on one
                // PC it is the same port, so the bind is retried rather than given up.
                const auto now = Clock::now();
                if (link->host && link->sock == INVALID_SOCKET && now - lastBind >= 1s)
                {
                    lastBind = now;
                    const uint16_t port = VoiceChat_Port();
                    const HRESULT hr = OpenSocket(*link, port);
                    if (SUCCEEDED(hr))
                        spdlog::info("VoiceChat: voice now listens on UDP {}{}", port,
                            bindFailures ? std::format(" (after {} retries)", bindFailures) : "");
                    else if (bindFailures++ == 0)
                        spdlog::warn("VoiceChat: UDP {} is not free yet ({:08X}), retrying every second", port, static_cast<uint32_t>(hr));
                }
            }

            // The old host's goodbye went to the socket just closed.
            if (demoted)
                VoiceChat_TalkerGone(HostId);

            if (link->sock == INVALID_SOCKET)
            {
                Sleep(PollUs / 1000);
                continue;
            }

            fd_set readable;
            FD_ZERO(&readable);
            FD_SET(link->sock, &readable);
            timeval poll{ 0, PollUs };
            const int ready = select(0, &readable, nullptr, nullptr, &poll);
            if (ready == SOCKET_ERROR)
                Sleep(PollUs / 1000);

            sockaddr_in from{};
            int fromSize = sizeof(from);
            // On Windows, WSAECONNRESET from recvfrom means the peer's UDP port is unavailable
            const int bytes = ready > 0
                ? recvfrom(link->sock, reinterpret_cast<char*>(buffer), sizeof(buffer), 0, reinterpret_cast<sockaddr*>(&from), &fromSize)
                : SOCKET_ERROR;

            bool fresh = false;
            bool gone = false;
            bool welcomed = false;
            bool voice = false;
            bool timedOut = false;
            const auto now = Clock::now();

            VoiceChatHeader header{};
            if (bytes >= static_cast<int>(sizeof(header)))
                memcpy(&header, buffer, sizeof(header));
            const bool ours = bytes >= static_cast<int>(sizeof(header)) && memcmp(header.magic, VoiceChatMagic, sizeof(VoiceChatMagic)) == 0;

            if (bytes >= 0 && !ours)
            {
                if (!std::exchange(ignoredForeign, true))
                    spdlog::info("VoiceChat: ignored a {}-byte datagram from {} that is not voice chat's", bytes, Endpoint(from));
            }
            else if (ours && header.version != VoiceChatVersion)
            {
                if (!std::exchange(ignoredVersion, true))
                    spdlog::warn("VoiceChat: packet version {} from {}, dropped - both ends need the same build", header.version, Endpoint(from));
            }
            else if (ours)
            {
                const uint8_t* body = buffer + sizeof(header);
                const size_t size = bytes - sizeof(header);

                std::lock_guard lock(link->lock);
                const bool fromOther = link->connected && SameEndpoint(from, link->remote);

                switch (header.kind)
                {
                case VoiceChatHello:
                {
                    if (!link->host || size < sizeof(HelloBody))
                        break;

                    HelloBody hello;
                    memcpy(&hello, body, sizeof(hello));

                    const bool again = fromOther && hello.token == link->token;
                    if (!again && link->connected && !SameEndpoint(from, link->remote) && now - link->heard < SilentFor)
                    {
                        if (!SameEndpoint(from, std::exchange(refused, from)))
                            spdlog::warn("VoiceChat: hello from {} ignored, {} is already connected", Endpoint(from), Endpoint(link->remote));
                        break;
                    }

                    if (!again)
                    {
                        if (link->connected)
                            spdlog::info("VoiceChat: {} replaces {}", Endpoint(from), Endpoint(link->remote));
                        spdlog::info("VoiceChat: hello from {}, welcomed as player {}", Endpoint(from), JoinerId);
                        fresh = true;
                    }

                    link->connected = true;
                    link->remote = from;
                    link->token = hello.token;
                    link->heard = now;

                    const WelcomeBody welcome{ hello.token, HostId, JoinerId };
                    link->Send(VoiceChatWelcome, &welcome, sizeof(welcome), from);
                    break;
                }

                case VoiceChatWelcome:
                {
                    if (link->host || !connecting || link->over || size < sizeof(WelcomeBody))
                        break;

                    WelcomeBody welcome;
                    memcpy(&welcome, body, sizeof(welcome));
                    if (welcome.token != link->token)
                        break;

                    // Accept the host's response address as the endpoint for the session
                    if (!SameEndpoint(from, link->remote))
                        spdlog::info("VoiceChat: the host answered from {}, not {}", Endpoint(from), Endpoint(link->remote));

                    link->connected = true;
                    link->remote = from;
                    link->heard = now;
                    connecting = false;
                    welcomed = true;
                    fresh = true;
                    spdlog::info("VoiceChat: welcomed by host {} as player {} after {} hello(s), {} ms", Endpoint(from), welcome.joiner, hellos,
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - started).count());
                    break;
                }

                case VoiceChatKeepalive:
                    if (fromOther)
                        link->heard = now;
                    break;

                case VoiceChatBye:
                    if (fromOther)
                    {
                        link->connected = false;
                        link->over = !link->host;
                        gone = true;
                        spdlog::info("VoiceChat: {} said goodbye", Endpoint(from));
                    }
                    break;

                case VoiceChatOpus:
                    if (fromOther)
                    {
                        link->heard = now;
                        voice = true;
                    }
                    break;
                }
            }

            {
                std::lock_guard lock(link->lock);

                if (connecting && now - started >= HelloFor)
                {
                    connecting = false;
                    link->over = true;
                    timedOut = true;
                    spdlog::warn("VoiceChat: no answer from the host {} after {} hello(s), no voice this session", Endpoint(link->remote), hellos);
                }
                else if (connecting && now - lastHello >= HelloEvery)
                {
                    const HelloBody hello{ link->token };
                    link->Send(VoiceChatHello, &hello, sizeof(hello), link->remote);
                    lastHello = now;
                    ++hellos;
                }

                if (link->connected && now - link->heard >= SilentFor)
                {
                    link->connected = false;
                    link->over = !link->host;
                    gone = true;
                    spdlog::warn("VoiceChat: nothing from {} for {} s, dropped", Endpoint(link->remote),
                        std::chrono::duration_cast<std::chrono::seconds>(SilentFor).count());
                }
                else if (link->connected && now - lastKeepalive >= KeepaliveEvery)
                {
                    link->Send(VoiceChatKeepalive, nullptr, 0, link->remote);
                    lastKeepalive = now;
                }
            }

            if (voice)
                VoiceChat_ReceivePacket(other, buffer, static_cast<DWORD>(bytes));
            if (fresh || gone)
                VoiceChat_TalkerGone(other);
            if (welcomed)
                PostConnectComplete(*link, S_OK);
            if (timedOut)
                PostConnectComplete(*link, dvoice::DPNERR_TIMEDOUT);
        }

        std::lock_guard lock(link->lock);
        closesocket(link->sock);
        link->sock = INVALID_SOCKET;
        link->finished = true;
        link->wake.notify_all();
    }

    // Filled by the game on its own thread and read back by the Peer in Host and Connect
    class Address final : public ComObject<Address, dvoice::IDirectPlay8Address>
    {
    public:
        static constexpr const GUID& Iid = dvoice::IID_IDirectPlay8Address;

        HRESULT STDMETHODCALLTYPE SetSP(const GUID* sp) override
        {
            if (!sp)
                return E_POINTER;
            m_sp = *sp;
            m_hasSP = true;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetSP(GUID* sp) override
        {
            if (!sp)
                return E_POINTER;
            if (!m_hasSP)
                return dvoice::DPNERR_DOESNOTEXIST;
            *sp = m_sp;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Clear() override
        {
            m_components.clear();
            m_hasSP = false;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetNumComponents(DWORD* count) override
        {
            if (!count)
                return E_POINTER;
            *count = static_cast<DWORD>(m_components.size());
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE AddComponent(const WCHAR* name, const void* data, DWORD size, DWORD type) override
        {
            if (!name || (size && !data))
                return E_POINTER;

            const auto bytes = static_cast<const uint8_t*>(data);
            m_components[name] = { type, std::vector<uint8_t>(bytes, bytes + size) };
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetComponentByName(const WCHAR* name, void* data, DWORD* size, DWORD* type) override
        {
            if (!name || !size || !type)
                return E_POINTER;

            const auto it = m_components.find(name);
            if (it == m_components.end())
                return dvoice::DPNERR_DOESNOTEXIST;

            const DWORD needed = static_cast<DWORD>(it->second.data.size());
            *type = it->second.type;
            if (!data || *size < needed)
            {
                *size = needed;
                return dvoice::DPNERR_BUFFERTOOSMALL;
            }

            if (needed)
                memcpy(data, it->second.data.data(), needed);
            *size = needed;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE BuildFromURLW(WCHAR*) override                                    { return NotImplemented("Address::BuildFromURLW"); }
        HRESULT STDMETHODCALLTYPE BuildFromURLA(CHAR*) override                                     { return NotImplemented("Address::BuildFromURLA"); }
        HRESULT STDMETHODCALLTYPE Duplicate(dvoice::IDirectPlay8Address**) override                 { return NotImplemented("Address::Duplicate"); }
        HRESULT STDMETHODCALLTYPE SetEqual(dvoice::IDirectPlay8Address*) override                   { return NotImplemented("Address::SetEqual"); }
        HRESULT STDMETHODCALLTYPE IsEqual(dvoice::IDirectPlay8Address*) override                    { return NotImplemented("Address::IsEqual"); }
        HRESULT STDMETHODCALLTYPE GetURLW(WCHAR*, DWORD*) override                                  { return NotImplemented("Address::GetURLW"); }
        HRESULT STDMETHODCALLTYPE GetURLA(CHAR*, DWORD*) override                                   { return NotImplemented("Address::GetURLA"); }
        HRESULT STDMETHODCALLTYPE GetUserData(void*, DWORD*) override                               { return NotImplemented("Address::GetUserData"); }
        HRESULT STDMETHODCALLTYPE SetUserData(const void*, DWORD) override                          { return NotImplemented("Address::SetUserData"); }
        HRESULT STDMETHODCALLTYPE GetComponentByIndex(DWORD, WCHAR*, DWORD*, void*, DWORD*, DWORD*) override { return NotImplemented("Address::GetComponentByIndex"); }
        HRESULT STDMETHODCALLTYPE GetDevice(GUID*) override                                         { return NotImplemented("Address::GetDevice"); }
        HRESULT STDMETHODCALLTYPE SetDevice(const GUID*) override                                   { return NotImplemented("Address::SetDevice"); }
        HRESULT STDMETHODCALLTYPE BuildFromDirectPlay4Address(void*, DWORD) override                { return NotImplemented("Address::BuildFromDirectPlay4Address"); }

    private:
        struct Component
        {
            DWORD                type;
            std::vector<uint8_t> data;
        };

        std::map<std::wstring, Component> m_components;
        GUID m_sp{};
        bool m_hasSP = false;
    };

    std::string Hostname(dvoice::IDirectPlay8Address* address)
    {
        DWORD size = 0;
        DWORD type = 0;
        if (!address || address->GetComponentByName(L"hostname", nullptr, &size, &type) != dvoice::DPNERR_BUFFERTOOSMALL || size == 0)
            return {};

        std::vector<uint8_t> data(size);
        if (FAILED(address->GetComponentByName(L"hostname", data.data(), &size, &type)))
            return {};

        std::string name;
        if (type == dvoice::DPNA_DATATYPE_STRING)
        {
            std::wstring wide(reinterpret_cast<const wchar_t*>(data.data()), size / sizeof(wchar_t));
            wide.erase(std::find(wide.begin(), wide.end(), L'\0'), wide.end());
            const int length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
            name.resize(std::max(length, 0));
            WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), name.data(), length, nullptr, nullptr);
        }
        else if (type == dvoice::DPNA_DATATYPE_STRING_ANSI)
        {
            name.assign(reinterpret_cast<const char*>(data.data()), size);
            name.erase(std::find(name.begin(), name.end(), '\0'), name.end());
        }
        return name;
    }

    std::mutex         s_currentLock;
    std::weak_ptr<Link> s_current;

    class Peer final : public ComObject<Peer, dvoice::IDirectPlay8Peer>
    {
    public:
        static constexpr const GUID& Iid = dvoice::IID_IDirectPlay8Peer;

        ~Peer()
        {
            Stop();
        }

        HRESULT STDMETHODCALLTYPE Initialize(void* context, void* handler, DWORD flags) override
        {
            if (m_handler)
                return dvoice::DPNERR_ALREADYINITIALIZED;
            if (!handler)
                return E_POINTER;

            m_handler = reinterpret_cast<dvoice::DPNMESSAGEHANDLER>(handler);
            m_context = context;
            spdlog::info("VoiceChat: peer initialized, handler {:08X}, context {:08X}, flags {:X}",
                reinterpret_cast<uintptr_t>(handler), reinterpret_cast<uintptr_t>(context), flags);
            return S_OK;
        }

        // Synchronous, matching DirectPlay8
        HRESULT STDMETHODCALLTYPE Host(const dvoice::DPN_APPLICATION_DESC* desc, dvoice::IDirectPlay8Address**, DWORD deviceCount,
            const void*, const void*, void*, DWORD flags) override
        {
            if (!m_handler)
                return dvoice::DPNERR_UNINITIALIZED;
            if (Current())
                return dvoice::DPNERR_ALREADYCONNECTED;

            const auto start = Clock::now();
            auto link = std::make_shared<Link>();
            link->host = true;

            const uint16_t port = VoiceChat_Port();
            const HRESULT hr = OpenSocket(*link, port);
            if (FAILED(hr))
            {
                spdlog::error("VoiceChat: could not host voice on UDP {} ({:08X}); another program, or another copy of the game, may be using it",
                    port, static_cast<uint32_t>(hr));
                return hr;
            }

            Start(link);
            spdlog::info("VoiceChat: hosting voice on UDP {} (application desc size {:X}, flags {:X}, {} device address(es), Host flags {:X}) in {} ms",
                port, desc ? desc->dwSize : 0, desc ? desc->dwFlags : 0, deviceCount, flags,
                std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
            return S_OK;
        }

        // The device address is unused, so host and joiner can share a PC. Both use VoicePort since only the address is given.
        HRESULT STDMETHODCALLTYPE Connect(const dvoice::DPN_APPLICATION_DESC*, dvoice::IDirectPlay8Address* host, dvoice::IDirectPlay8Address*,
            const void*, const void*, const void*, DWORD, void*, void* asyncContext, dvoice::DPNHANDLE* handle, DWORD flags) override
        {
            if (!m_handler)
                return dvoice::DPNERR_UNINITIALIZED;
            if (Current())
                return dvoice::DPNERR_ALREADYCONNECTED;

            auto link = std::make_shared<Link>();
            link->hostname = Hostname(host);
            if (const std::string redirected = DirectConnect_Redirect(link->hostname); redirected != link->hostname)
            {
                spdlog::info("VoiceChat: {} is the address the DirectConnect host announced, using {}", link->hostname, redirected);
                link->hostname = redirected;
            }
            if (link->hostname.empty())
            {
                spdlog::error("VoiceChat: Connect without a hostname, refused");
                return dvoice::DPNERR_INVALIDHOSTADDRESS;
            }

            link->port = VoiceChat_Port();
            link->handler = m_handler;
            link->context = m_context;
            link->connectContext = asyncContext;
            link->token = static_cast<uint32_t>(Clock::now().time_since_epoch().count()) ^ (GetCurrentProcessId() << 16);

            const HRESULT hr = OpenSocket(*link, 0);
            if (FAILED(hr))
            {
                spdlog::error("VoiceChat: could not open a UDP socket to join voice ({:08X})", static_cast<uint32_t>(hr));
                return hr;
            }

            if (handle)
                *handle = ConnectHandle;
            spdlog::info("VoiceChat: connecting voice to {} on UDP {} (Connect flags {:X})", link->hostname, link->port, flags);
            Start(link);
            return dvoice::DPNSUCCESS_PENDING;
        }

        // Called from the voice worker, with the packet VoiceChat_SendFrame built.
        HRESULT STDMETHODCALLTYPE SendTo(dvoice::DPNID, const dvoice::DPN_BUFFER_DESC* buffers, DWORD bufferCount, DWORD, void*,
            dvoice::DPNHANDLE* handle, DWORD) override
        {
            if (handle)
                *handle = 0;

            uint8_t packet[sizeof(VoiceChatHeader) + sizeof(VoiceChatFrameOut::data)];
            size_t size = 0;
            for (DWORD i = 0; buffers && i < bufferCount; ++i)
            {
                if (buffers[i].dwBufferSize > sizeof(packet) - size || (buffers[i].dwBufferSize && !buffers[i].pBufferData))
                    return E_INVALIDARG;
                memcpy(packet + size, buffers[i].pBufferData, buffers[i].dwBufferSize);
                size += buffers[i].dwBufferSize;
            }

            const auto link = Current();
            if (!link)
                return dvoice::DPNERR_NOCONNECTION;

            // A host with nobody joined sends to an empty group, which is not an error.
            std::lock_guard lock(link->lock);
            if (!link->connected)
                return link->host ? S_OK : dvoice::DPNERR_NOCONNECTION;
            if (link->sock == INVALID_SOCKET)
                return dvoice::DPNERR_NOCONNECTION;

            if (sendto(link->sock, reinterpret_cast<const char*>(packet), static_cast<int>(size), 0,
                    reinterpret_cast<const sockaddr*>(&link->remote), sizeof(link->remote)) == SOCKET_ERROR)
                return LastSocketError();
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE Close(DWORD flags) override
        {
            const bool open = Current() != nullptr;
            Stop();
            m_handler = nullptr;
            m_context = nullptr;
            spdlog::info("VoiceChat: peer closed, flags {:X}{}", flags, open ? "" : " (nothing was open)");
            return S_OK;
        }

        // Ends the host session and notifies the peer if connected.
        HRESULT STDMETHODCALLTYPE TerminateSession(void*, DWORD size, DWORD flags) override
        {
            const auto link = Current();
            if (!link)
                return dvoice::DPNERR_NOTHOST;

            bool connected;
            {
                std::lock_guard lock(link->lock);
                if (!link->host)
                    return dvoice::DPNERR_NOTHOST;
                connected = link->connected;
                link->Goodbye();
            }
            spdlog::info("VoiceChat: session terminated, flags {:X}, {} byte(s) of data{}", flags, size, connected ? ", goodbye sent" : "");
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE EnumHosts(dvoice::DPN_APPLICATION_DESC*, dvoice::IDirectPlay8Address*, dvoice::IDirectPlay8Address*,
            void*, DWORD, DWORD, DWORD, DWORD, void*, dvoice::DPNHANDLE*, DWORD) override                  { return NotImplemented("Peer::EnumHosts"); }

        HRESULT STDMETHODCALLTYPE EnumServiceProviders(const GUID*, const GUID*, void*, DWORD*, DWORD*, DWORD) override     { return NotImplemented("Peer::EnumServiceProviders"); }
        HRESULT STDMETHODCALLTYPE CancelAsyncOperation(dvoice::DPNHANDLE, DWORD) override                                   { return NotImplemented("Peer::CancelAsyncOperation"); }
        HRESULT STDMETHODCALLTYPE GetSendQueueInfo(dvoice::DPNID, DWORD*, DWORD*, DWORD) override                           { return NotImplemented("Peer::GetSendQueueInfo"); }
        HRESULT STDMETHODCALLTYPE GetApplicationDesc(dvoice::DPN_APPLICATION_DESC*, DWORD*, DWORD) override                 { return NotImplemented("Peer::GetApplicationDesc"); }
        HRESULT STDMETHODCALLTYPE SetApplicationDesc(const dvoice::DPN_APPLICATION_DESC*, DWORD) override                   { return NotImplemented("Peer::SetApplicationDesc"); }
        HRESULT STDMETHODCALLTYPE CreateGroup(const void*, void*, void*, dvoice::DPNHANDLE*, DWORD) override                { return NotImplemented("Peer::CreateGroup"); }
        HRESULT STDMETHODCALLTYPE DestroyGroup(dvoice::DPNID, void*, dvoice::DPNHANDLE*, DWORD) override                    { return NotImplemented("Peer::DestroyGroup"); }
        HRESULT STDMETHODCALLTYPE AddPlayerToGroup(dvoice::DPNID, dvoice::DPNID, void*, dvoice::DPNHANDLE*, DWORD) override { return NotImplemented("Peer::AddPlayerToGroup"); }
        HRESULT STDMETHODCALLTYPE RemovePlayerFromGroup(dvoice::DPNID, dvoice::DPNID, void*, dvoice::DPNHANDLE*, DWORD) override { return NotImplemented("Peer::RemovePlayerFromGroup"); }
        HRESULT STDMETHODCALLTYPE SetGroupInfo(dvoice::DPNID, void*, void*, dvoice::DPNHANDLE*, DWORD) override             { return NotImplemented("Peer::SetGroupInfo"); }
        HRESULT STDMETHODCALLTYPE GetGroupInfo(dvoice::DPNID, void*, DWORD*, DWORD) override                                { return NotImplemented("Peer::GetGroupInfo"); }
        HRESULT STDMETHODCALLTYPE EnumPlayersAndGroups(dvoice::DPNID*, DWORD*, DWORD) override                              { return NotImplemented("Peer::EnumPlayersAndGroups"); }
        HRESULT STDMETHODCALLTYPE EnumGroupMembers(dvoice::DPNID, dvoice::DPNID*, DWORD*, DWORD) override                   { return NotImplemented("Peer::EnumGroupMembers"); }
        HRESULT STDMETHODCALLTYPE SetPeerInfo(const void*, void*, dvoice::DPNHANDLE*, DWORD) override                       { return NotImplemented("Peer::SetPeerInfo"); }
        HRESULT STDMETHODCALLTYPE GetPeerInfo(dvoice::DPNID, void*, DWORD*, DWORD) override                                 { return NotImplemented("Peer::GetPeerInfo"); }
        HRESULT STDMETHODCALLTYPE GetPeerAddress(dvoice::DPNID, dvoice::IDirectPlay8Address**, DWORD) override              { return NotImplemented("Peer::GetPeerAddress"); }
        HRESULT STDMETHODCALLTYPE GetLocalHostAddresses(dvoice::IDirectPlay8Address**, DWORD*, DWORD) override              { return NotImplemented("Peer::GetLocalHostAddresses"); }
        HRESULT STDMETHODCALLTYPE DestroyPeer(dvoice::DPNID, const void*, DWORD, DWORD) override                            { return NotImplemented("Peer::DestroyPeer"); }
        HRESULT STDMETHODCALLTYPE ReturnBuffer(dvoice::DPNHANDLE, DWORD) override                                           { return NotImplemented("Peer::ReturnBuffer"); }
        HRESULT STDMETHODCALLTYPE GetPlayerContext(dvoice::DPNID, void**, DWORD) override                                   { return NotImplemented("Peer::GetPlayerContext"); }
        HRESULT STDMETHODCALLTYPE GetGroupContext(dvoice::DPNID, void**, DWORD) override                                    { return NotImplemented("Peer::GetGroupContext"); }
        HRESULT STDMETHODCALLTYPE GetCaps(void*, DWORD) override                                                            { return NotImplemented("Peer::GetCaps"); }
        HRESULT STDMETHODCALLTYPE SetCaps(const void*, DWORD) override                                                      { return NotImplemented("Peer::SetCaps"); }
        HRESULT STDMETHODCALLTYPE SetSPCaps(const GUID*, const void*, DWORD) override                                       { return NotImplemented("Peer::SetSPCaps"); }
        HRESULT STDMETHODCALLTYPE GetSPCaps(const GUID*, void*, DWORD) override                                             { return NotImplemented("Peer::GetSPCaps"); }
        HRESULT STDMETHODCALLTYPE GetConnectionInfo(dvoice::DPNID, void*, DWORD) override                                   { return NotImplemented("Peer::GetConnectionInfo"); }
        HRESULT STDMETHODCALLTYPE RegisterLobby(dvoice::DPNHANDLE, void*, DWORD) override                                   { return NotImplemented("Peer::RegisterLobby"); }

    private:
        std::shared_ptr<Link> Current()
        {
            std::lock_guard lock(m_lock);
            return m_link;
        }

        void Start(const std::shared_ptr<Link>& link)
        {
            std::lock_guard lock(m_lock);
            m_link = link;
            m_thread = std::thread(RunLink, link);

            std::lock_guard current(s_currentLock);
            s_current = link;
        }

        void Stop()
        {
            std::shared_ptr<Link> link;
            {
                std::lock_guard lock(m_lock);
                link = std::exchange(m_link, nullptr);
            }
            if (!link)
                return;

            std::unique_lock lock(link->lock);
            link->Goodbye();
            link->stop = true;

            if (link->wake.wait_for(lock, 200ms, [&] { return link->finished; }))
            {
                lock.unlock();
                m_thread.join();
                return;
            }

            lock.unlock();
            spdlog::warn("VoiceChat: the peer thread is inside the game's handler, left to finish that post on its own");
            m_thread.detach();
        }

        dvoice::DPNMESSAGEHANDLER m_handler = nullptr;
        void*                     m_context = nullptr;
        std::mutex                m_lock;
        std::shared_ptr<Link>     m_link;
        std::thread               m_thread;
    };
}

uint16_t VoiceChat_Port()
{
    const int32_t port = iVoicePort;
    if (port >= 1 && port <= 65535)
        return static_cast<uint16_t>(port);

    spdlog::warn("VoiceChat: VoicePort {} is not a port, using 9102", port);
    return 9102;
}

bool VoiceChat_InstallPromotionHook()
{
    // Ends before 10964838, which UPnP hooks first
    auto pattern = hook::pattern("8B 0D ? ? ? ? 89 B9 B0 00 00 00 8D 8C 24 8C 00 00 00"); // 10964825
    if (pattern.size() != 1)
    {
        spdlog::error("VoiceChat: pattern not found, a promoted host will have no voice");
        return false;
    }

    auto promoted = reinterpret_cast<uintptr_t>(pattern.get_first(12));
    static SafetyHookMid hook = safetyhook::create_mid(reinterpret_cast<void*>(promoted), [](SafetyHookContext&)
    {
        std::shared_ptr<Link> link;
        {
            std::lock_guard current(s_currentLock);
            link = s_current.lock();
        }
        if (!link)
            return;

        std::lock_guard lock(link->lock);
        if (!link->host && !link->stop)
            link->promote = true;
    });
    spdlog::info("VoiceChat: promotion hook at {:08X} {}", promoted, hook ? "installed" : "FAILED");
    return static_cast<bool>(hook);
}

HRESULT VoiceChat_CreatePeer(REFIID iid, void** out)    { return Peer::Create(iid, out); }
HRESULT VoiceChat_CreateAddress(REFIID iid, void** out) { return Address::Create(iid, out); }

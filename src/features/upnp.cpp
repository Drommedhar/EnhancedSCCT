#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "upnp.hpp"
#include "voice_chat.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>

#include <chrono>
#include <condition_variable>
#include <thread>

#include <miniupnpc.h>
#include <upnpcommands.h>
#include <upnperrors.h>

// Internet co-op needs the game port, voice chat's port and the LAN search port forwarded to the host.
// They are added when this copy becomes host (session start, or a lone joiner promoted by the network
// tick) and removed at session end or UGameEngine::Destroy. Finding the router takes seconds, so it runs
// on a thread of its own.

static Config::Value bUPnP("Coop", "UPnP", true);

namespace
{
    using namespace std::chrono_literals;

    constexpr ptrdiff_t Engine_SessionRole = 0xB0;
    constexpr int       RoleHost = 1;

    // The network library's default port, which a hosted session binds; GamePort sets it at PostInit.
    const uint16_t* g_gamePort = nullptr;

    // The LAN search port, 9100, copied by the network library's discovery constructor 10DC3A40.
    const uint16_t* g_searchPort = nullptr;

    uint16_t GamePort()
    {
        return *g_gamePort;
    }

    uint16_t SearchPort()
    {
        return *g_searchPort;
    }

    // Leases run out on their own if the game dies without removing them, and are renewed well before.
    constexpr const char* Lease = "3600";
    constexpr auto RenewEvery = 30min;
    constexpr int DiscoverMs = 2000;
    constexpr auto ExitWait = 3s;

    // UPnP error 725: this router only takes forwards without an expiry.
    constexpr int OnlyPermanentLeases = 725;

    SafetyHookInline g_start;
    SafetyHookInline g_end;
    SafetyHookInline g_destroy;
    SafetyHookMid    g_promoted;

    std::mutex              s_lock;
    std::condition_variable s_wake;
    bool                    s_hosting = false;
    uint64_t                s_changes = 0;
    uint64_t                s_done = 0;
    bool                    s_started = false;

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    std::string Error(int code)
    {
        const char* text = strupnperror(code);
        return std::format("{} {}", code, text ? text : "");
    }

    struct Forward
    {
        uint16_t    port;
        const char* what;
    };

    struct Router
    {
        UPNPUrls urls{};
        IGDdatas data{};
        char     lan[64] = {};
        bool     found = false;

        ~Router()
        {
            if (found)
                FreeUPNPUrls(&urls);
        }

        bool Find()
        {
            int error = 0;
            UPNPDev* devices = upnpDiscover(DiscoverMs, nullptr, nullptr, UPNP_LOCAL_PORT_ANY, 0, 2, &error);
            if (!devices)
            {
                spdlog::warn("UPnP: no UPnP router answered ({}); forward the ports by hand to play over the internet", error);
                return false;
            }

            char wan[64] = {};
            const int status = UPNP_GetValidIGD(devices, &urls, &data, lan, sizeof(lan), wan, sizeof(wan));
            freeUPNPDevlist(devices);
            found = status > UPNP_NO_IGD;

            if (status == UPNP_UNKNOWN_DEVICE)
            {
                spdlog::warn("UPnP: only {} answered, which is not a router; is UPnP turned on in the router?", urls.rootdescURL);
                return false;
            }
            if (status != UPNP_CONNECTED_IGD && status != UPNP_PRIVATEIP_IGD)
            {
                spdlog::warn("UPnP: no usable internet gateway (status {}{}{})", status,
                    found ? ", " : "", found ? urls.rootdescURL : "");
                return false;
            }

            char external[64] = {};
            const int ip = UPNP_GetExternalIPAddress(urls.controlURL, data.first.servicetype, external);
            spdlog::info("UPnP: router {}, this PC {}, internet address {}", urls.rootdescURL, lan,
                ip == UPNPCOMMAND_SUCCESS ? external : Error(ip));

            if (status == UPNP_PRIVATEIP_IGD)
                spdlog::warn("UPnP: the router's own internet address is a private one, so there is another router in front of it; "
                    "forwards made here will not reach the internet on their own");
            return true;
        }

        bool Add(const Forward& forward)
        {
            const std::string port = std::to_string(forward.port);
            const std::string description = std::format("Splinter Cell Chaos Theory {}", forward.what);

            const char* lease = Lease;
            int result = UPNP_AddPortMapping(urls.controlURL, data.first.servicetype, port.c_str(), port.c_str(), lan,
                description.c_str(), "UDP", nullptr, lease);
            if (result == OnlyPermanentLeases)
            {
                lease = "0";
                result = UPNP_AddPortMapping(urls.controlURL, data.first.servicetype, port.c_str(), port.c_str(), lan,
                    description.c_str(), "UDP", nullptr, lease);
            }

            if (result == UPNPCOMMAND_SUCCESS)
                spdlog::info("UPnP: UDP {} ({}) forwarded to {}, lease {} s", forward.port, forward.what, lan, lease);
            else
                spdlog::warn("UPnP: UDP {} ({}) not forwarded: {}", forward.port, forward.what, Error(result));
            return result == UPNPCOMMAND_SUCCESS;
        }

        void Remove(const Forward& forward)
        {
            const std::string port = std::to_string(forward.port);
            const int result = UPNP_DeletePortMapping(urls.controlURL, data.first.servicetype, port.c_str(), "UDP", nullptr);
            spdlog::info("UPnP: UDP {} ({}) forward removed: {}", forward.port, forward.what,
                result == UPNPCOMMAND_SUCCESS ? "ok" : Error(result));
        }
    };

    void Run()
    {
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);

        std::unique_ptr<Router> router;
        std::vector<Forward> forwarded;
        uint64_t handled = 0;

        std::unique_lock lock(s_lock);
        for (;;)
        {
            const bool changed = s_wake.wait_for(lock, RenewEvery, [&] { return s_changes != handled; });
            handled = s_changes;
            const bool hosting = s_hosting;
            lock.unlock();

            if (!changed)
            {
                for (const Forward& forward : forwarded)
                    router->Add(forward);
            }
            else
            {
                for (const Forward& forward : forwarded)
                    router->Remove(forward);
                forwarded.clear();
                router.reset();

                if (hosting)
                {
                    std::vector<Forward> wanted{ { GamePort(), "game" } };
                    if (VoiceChat_Port() != GamePort())
                        wanted.push_back({ VoiceChat_Port(), "voice" });
                    if (SearchPort() != GamePort() && SearchPort() != VoiceChat_Port())
                        wanted.push_back({ SearchPort(), "search" });

                    router = std::make_unique<Router>();
                    if (router->Find())
                        for (const Forward& forward : wanted)
                            if (router->Add(forward))
                                forwarded.push_back(forward);
                }
            }

            lock.lock();
            s_done = handled;
            s_wake.notify_all();
        }
    }

    std::vector<HostingListener>& Listeners()
    {
        static std::vector<HostingListener> listeners;
        return listeners;
    }

    // Game thread only. False if nothing changed.
    bool SetHosting(bool hosting)
    {
        {
            std::lock_guard lock(s_lock);
            if (s_hosting == hosting)
                return false;

            s_hosting = hosting;
            if (bUPnP)
            {
                ++s_changes;
                if (!hosting)
                    spdlog::info("UPnP: no longer hosting, removing the forwards");
                if (!std::exchange(s_started, true))
                    std::thread(Run).detach();
                s_wake.notify_all();
            }
        }

        for (HostingListener listener : Listeners())
            listener(hosting);
        return true;
    }

    void Promoted_Hook(SafetyHookContext&)
    {
        if (SetHosting(true))
            spdlog::info("UPnP: promoted to host");
    }

    void __fastcall EngineDestroy_Hook(void* engine, void*)
    {
        SetHosting(false);
        {
            std::unique_lock lock(s_lock);
            if (s_started && !s_wake.wait_for(lock, ExitWait, [] { return s_done == s_changes; }))
                spdlog::warn("UPnP: the router did not answer in time; any forwards left run out with their lease");
        }
        g_destroy.thiscall<void>(engine);
    }

    int __fastcall SessionStart_Hook(void* engine, void*)
    {
        const int result = g_start.thiscall<int>(engine);

        const int role = *reinterpret_cast<const int*>(reinterpret_cast<uintptr_t>(engine) + Engine_SessionRole);
        spdlog::info("UPnP: co-op session started as {} ({})", role == RoleHost ? "host" : "joiner", role);
        SetHosting(role == RoleHost);
        return result;
    }

    int __fastcall SessionEnd_Hook(void* engine, void*, uintptr_t a, uintptr_t b)
    {
        SetHosting(false);
        return g_end.thiscall<int>(engine, a, b);
    }
}

void UPnP_AddHostingListener(HostingListener listener)
{
    Listeners().push_back(listener);
}

// The session hooks go in with UPnP off too, for the hosting listeners; only the router work follows the setting
FEATURE(PreInit, UPnP)
{
    auto sessionStart  = hook::pattern("56 8B F1 E8 ? ? ? ? F7 D8 1B C0 83 C0 02 89 86 B0 00 00 00");
    auto sessionEnd    = hook::pattern("A1 ? ? ? ? 56 8B F1 F6 40 30 01 74 0A");
    auto engineDestroy = hook::pattern("56 8B F1 E8 ? ? ? ? 85 C0 74 0F E8 ? ? ? ? 6A 01 E8 ? ? ? ? 83 C4 04 8B 06 8B CE FF 90 08 01 00 00");
    auto promoted      = hook::pattern("89 3D ? ? ? ? E8 ? ? ? ? 8D 8C 24 8C 00 00 00 E8 ? ? ? ? 8D 8C 24 8C 00 00 00 E8 ? ? ? ? 3B C7 75 17 8D 94 24 C8 00 00 00");
    auto portInit      = hook::pattern("B8 8F 23 00 00 68 ? ? ? ? B9 ? ? ? ? C7 05 ? ? ? ? ? ? ? ? 66 A3 ? ? ? ? 66 A3 ? ? ? ? C7 05 ? ? ? ? 00 00 00 00");
    auto searchPort    = hook::pattern("66 8B 0D ? ? ? ? 66 89 4E 18 A0 ? ? ? ? 84 C0 74 0C 8B CE E8 ? ? ? ? 89 46 1C EB 07 C7 46 1C 00 00 00 00");
    if (sessionStart.size() != 1 || sessionEnd.size() != 1 || engineDestroy.size() != 1 || promoted.size() != 1 ||
        portInit.size() != 1 || searchPort.size() != 1)
    {
        spdlog::error("UPnP: pattern not found, not installed");
        return;
    }

    // The promotion stores the new role just before
    auto promotedAt = reinterpret_cast<uintptr_t>(promoted.get_first(0));
    if (!BytesAre(promotedAt - 13, { 0x89, 0xB9, 0xB0, 0x00, 0x00, 0x00 }))
    {
        spdlog::error("UPnP: unexpected bytes at {:08X}, not installed", promotedAt - 13);
        return;
    }

    g_gamePort   = *portInit.get_first<const uint16_t*>(33);
    g_searchPort = *searchPort.get_first<const uint16_t*>(3);

    auto start   = reinterpret_cast<uintptr_t>(sessionStart.get_first(0));
    auto end     = reinterpret_cast<uintptr_t>(sessionEnd.get_first(0));
    auto destroy = reinterpret_cast<uintptr_t>(engineDestroy.get_first(0));   // UGameEngine::Destroy

    g_start = safetyhook::create_inline(reinterpret_cast<void*>(start), reinterpret_cast<void*>(SessionStart_Hook));
    g_end = safetyhook::create_inline(reinterpret_cast<void*>(end), reinterpret_cast<void*>(SessionEnd_Hook));
    g_destroy = safetyhook::create_inline(reinterpret_cast<void*>(destroy), reinterpret_cast<void*>(EngineDestroy_Hook));
    g_promoted = safetyhook::create_mid(reinterpret_cast<void*>(promotedAt), Promoted_Hook);
    spdlog::info("UPnP: session hooks at {:08X} / {:08X} / {:08X} / {:08X} {}", start, end, destroy, promotedAt,
        g_start && g_end && g_destroy && g_promoted ? "installed" : "FAILED");
}

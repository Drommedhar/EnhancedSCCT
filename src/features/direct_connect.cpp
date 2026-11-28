#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "direct_connect.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include <atomic>
#include <set>

#pragma comment(lib, "iphlpapi.lib")

static Config::String sDirectConnect("Coop", "DirectConnect", "");

namespace
{
    constexpr uint16_t  StockQueryPort = 9100;

    constexpr ptrdiff_t Session_Url = 0x4B8;
    constexpr size_t    Session_UrlChars = 0x200;

    using sendto_t = int (WSAAPI*)(SOCKET, const char*, int, int, const sockaddr*, int);
    using WSASendTo_t = int (WSAAPI*)(SOCKET, LPWSABUF, DWORD, LPDWORD, DWORD, const sockaddr*, int,
        LPWSAOVERLAPPED, LPWSAOVERLAPPED_COMPLETION_ROUTINE);
    using WSARecvFrom_t = int (WSAAPI*)(SOCKET, LPWSABUF, DWORD, LPDWORD, LPDWORD, sockaddr*, LPINT,
        LPWSAOVERLAPPED, LPWSAOVERLAPPED_COMPLETION_ROUTINE);
    using WSAGetOverlappedResult_t = BOOL (WSAAPI*)(SOCKET, LPWSAOVERLAPPED, LPDWORD, BOOL, LPDWORD);

    sendto_t                 s_sendto = nullptr;
    WSASendTo_t              s_WSASendTo = nullptr;
    WSARecvFrom_t            s_WSARecvFrom = nullptr;
    WSAGetOverlappedResult_t s_WSAGetOverlappedResult = nullptr;

    SafetyHookInline g_join{};

    uint16_t s_queryPort = StockQueryPort;

    std::atomic<bool>     s_installed = false;
    std::atomic<bool>     s_resolveIni = false;   // the ini's host is looked up at the first query, once Winsock is up
    std::atomic<uint32_t> s_targetAddress = 0;    // network order, 0 = none

    std::mutex         s_answersLock;
    std::set<uint32_t> s_localAnswers;
    std::atomic<bool>  s_targetAnswered = false;
    std::atomic<uint32_t> s_announced = 0;      // the private address the last redirected join replaced

    std::mutex            s_subnetLock;
    std::vector<uint32_t> s_subnets;                // network order; every up adapter's subnet broadcast but the default one's
    ULONGLONG             s_subnetsRead = 0;
    constexpr ULONGLONG   SubnetsMaxAgeMs = 5000;   // adapters come and go (VPNs), so the list is read again after this

    std::mutex                           s_pendingLock;
    std::map<LPWSAOVERLAPPED, sockaddr*> s_pending;   // an overlapped receive's source, filled in on completion

    template <typename Fn>
    bool PatchIat(const char* name, Fn detour, Fn& original)
    {
        auto exe = GetModuleHandleW(nullptr);
        auto expected = reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleA("ws2_32.dll"), name));
        auto entry = reinterpret_cast<Fn>(Memory::ReadIAT(exe, "WS2_32.dll", name));
        if (!expected || entry != expected)
        {
            spdlog::error("DirectConnect: the exe's {} import does not hold ws2_32 {} ({} / {}), not hooked",
                name, name, reinterpret_cast<void*>(entry), reinterpret_cast<void*>(expected));
            return false;
        }

        if (!Memory::WriteIAT(exe, "WS2_32.dll", name, reinterpret_cast<void*>(detour)))
            return false;

        original = entry;
        return true;
    }

    const sockaddr_in* AsInet(const sockaddr* address, int size)
    {
        if (!address || size < static_cast<int>(sizeof(sockaddr_in)) || address->sa_family != AF_INET)
            return nullptr;

        return reinterpret_cast<const sockaddr_in*>(address);
    }

    std::string Endpoint(const sockaddr_in& address)
    {
        char text[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &address.sin_addr, text, sizeof(text));
        return std::format("{}:{}", text, ntohs(address.sin_port));
    }

    bool IsBroadcast(const sockaddr_in& address)
    {
        return (ntohl(address.sin_addr.s_addr) & 0xFF) == 0xFF;
    }

    sockaddr_in Target()
    {
        sockaddr_in target{};
        target.sin_family = AF_INET;
        target.sin_port = htons(s_queryPort);
        target.sin_addr.s_addr = s_targetAddress;
        return target;
    }

    void NoteAnswer(const sockaddr_in& remote)
    {
        const uint32_t target = s_targetAddress;
        if (target && remote.sin_addr.s_addr == target)
        {
            if (!s_targetAnswered.exchange(true))
                spdlog::info("DirectConnect: {} answered", Endpoint(remote));
            return;
        }

        std::lock_guard lock(s_answersLock);
        s_localAnswers.insert(remote.sin_addr.s_addr);
    }

    void NoteReceive(const sockaddr* from)
    {
        const auto* remote = AsInet(from, sizeof(sockaddr_in));
        if (remote && ntohs(remote->sin_port) == s_queryPort)
            NoteAnswer(*remote);
    }

    // A name is looked up once, here; the answers seen so far were not from this host.
    bool Resolve(std::string host)
    {
        host.erase(0, host.find_first_not_of(" \t"));
        host.erase(host.find_last_not_of(" \t") + 1);
        if (host.empty())
            return false;

        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        addrinfo* found = nullptr;
        if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found)
        {
            spdlog::error("DirectConnect: cannot resolve '{}' ({})", host, WSAGetLastError());
            return false;
        }

        const uint32_t address = reinterpret_cast<const sockaddr_in*>(found->ai_addr)->sin_addr.s_addr;
        freeaddrinfo(found);
        s_targetAnswered = false;
        s_announced = 0;
        s_targetAddress = address;
        spdlog::info("DirectConnect: '{}' is {}", host, Endpoint(Target()));
        return true;
    }

    // An answer to a query sent straight to the host came from it, and the address it announced is not one
    // anybody on the LAN answered from.
    bool AnnouncedByTarget(uint32_t address)
    {
        if (!s_targetAnswered)
            return false;

        std::lock_guard lock(s_answersLock);
        return !s_localAnswers.count(address);
    }

    // One of this PC's own addresses: what a game hosted here announces
    bool IsOwnAddress(uint32_t address)
    {
        char name[256]{};
        addrinfo hints{};
        hints.ai_family = AF_INET;
        addrinfo* found = nullptr;
        if (gethostname(name, sizeof(name)) != 0 || getaddrinfo(name, nullptr, &hints, &found) != 0)
            return false;

        bool own = false;
        for (auto* at = found; at && !own; at = at->ai_next)
            own = reinterpret_cast<const sockaddr_in*>(at->ai_addr)->sin_addr.s_addr == address;
        freeaddrinfo(found);
        return own;
    }

    bool ParseAddress(const wchar_t* text, in_addr& address)
    {
        char narrow[INET_ADDRSTRLEN]{};
        for (size_t i = 0; text[i]; ++i)
        {
            if (i + 1 >= sizeof(narrow) || text[i] >= 0x80)
                return false;
            narrow[i] = static_cast<char>(text[i]);
        }
        return inet_pton(AF_INET, narrow, &address) == 1;
    }

    std::string AddressText(uint32_t address)
    {
        char text[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &address, text, sizeof(text));
        return text;
    }

    std::vector<uint32_t> ReadSubnets()
    {
        // The adapter a limited broadcast leaves by already reaches its own subnet
        DWORD defaultIndex = 0;
        GetBestInterface(INADDR_BROADCAST, &defaultIndex);

        ULONG size = 16 * 1024;
        std::vector<uint8_t> buffer;
        ULONG result = ERROR_BUFFER_OVERFLOW;
        for (int tries = 0; tries < 3 && result == ERROR_BUFFER_OVERFLOW; ++tries)
        {
            buffer.resize(size);
            result = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
        }

        std::vector<uint32_t> subnets;
        if (result != NO_ERROR)
            return subnets;

        for (auto adapter = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()); adapter; adapter = adapter->Next)
        {
            if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK || adapter->IfIndex == defaultIndex)
                continue;

            for (auto unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next)
            {
                const auto* address = AsInet(unicast->Address.lpSockaddr, unicast->Address.iSockaddrLength);
                const UINT8 prefix = unicast->OnLinkPrefixLength;
                if (!address || prefix == 0 || prefix >= 31)
                    continue;

                const uint32_t mask = htonl(~0u << (32 - prefix));
                const uint32_t broadcast = (address->sin_addr.s_addr & mask) | ~mask;
                if (std::find(subnets.begin(), subnets.end(), broadcast) == subnets.end())
                    subnets.push_back(broadcast);
            }
        }
        return subnets;
    }

    std::vector<uint32_t> Subnets()
    {
        std::lock_guard lock(s_subnetLock);
        const ULONGLONG now = GetTickCount64();
        if (s_subnetsRead && now - s_subnetsRead < SubnetsMaxAgeMs)
            return s_subnets;

        auto subnets = ReadSubnets();
        s_subnetsRead = now;
        if (subnets != s_subnets)
        {
            std::string list;
            for (uint32_t subnet : subnets)
                list += (list.empty() ? "" : ", ") + AddressText(subnet);
            spdlog::info("DirectConnect: LAN queries also go to {}", list.empty() ? "no other adapter" : list);
            s_subnets = std::move(subnets);
        }
        return s_subnets;
    }

    int WSAAPI WSASendTo_Hook(SOCKET sock, LPWSABUF buffers, DWORD count, LPDWORD sent, DWORD flags, const sockaddr* to,
        int toSize, LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine)
    {
        const auto* remote = AsInet(to, toSize);
        if (!remote || ntohs(remote->sin_port) != s_queryPort || !IsBroadcast(*remote) || !buffers || count != 1)
            return s_WSASendTo(sock, buffers, count, sent, flags, to, toSize, overlapped, routine);

        if (s_resolveIni.exchange(false))
            Resolve(sDirectConnect);

        if (const sockaddr_in target = Target(); target.sin_addr.s_addr)
            s_sendto(sock, buffers[0].buf, static_cast<int>(buffers[0].len), 0, reinterpret_cast<const sockaddr*>(&target), sizeof(target));

        for (uint32_t subnet : Subnets())
        {
            sockaddr_in subnetAddress = *remote;
            subnetAddress.sin_addr.s_addr = subnet;
            if (subnet != remote->sin_addr.s_addr)
                s_sendto(sock, buffers[0].buf, static_cast<int>(buffers[0].len), 0, reinterpret_cast<const sockaddr*>(&subnetAddress), sizeof(subnetAddress));
        }

        return s_WSASendTo(sock, buffers, count, sent, flags, to, toSize, overlapped, routine);
    }

    int WSAAPI WSARecvFrom_Hook(SOCKET sock, LPWSABUF buffers, DWORD count, LPDWORD received, LPDWORD flags, sockaddr* from,
        LPINT fromSize, LPWSAOVERLAPPED overlapped, LPWSAOVERLAPPED_COMPLETION_ROUTINE routine)
    {
        const int result = s_WSARecvFrom(sock, buffers, count, received, flags, from, fromSize, overlapped, routine);
        const int error = WSAGetLastError();

        if (buffers && count)
        {
            if (result == 0 && received)
            {
                NoteReceive(from);
            }
            else if (result == SOCKET_ERROR && error == WSA_IO_PENDING && overlapped)
            {
                std::lock_guard lock(s_pendingLock);
                s_pending[overlapped] = from;
            }
        }

        WSASetLastError(error);
        return result;
    }

    BOOL WSAAPI WSAGetOverlappedResult_Hook(SOCKET sock, LPWSAOVERLAPPED overlapped, LPDWORD transferred, BOOL wait, LPDWORD flags)
    {
        const BOOL done = s_WSAGetOverlappedResult(sock, overlapped, transferred, wait, flags);
        const int error = WSAGetLastError();

        if (done || error != WSA_IO_INCOMPLETE)
        {
            sockaddr* from = nullptr;
            {
                std::lock_guard lock(s_pendingLock);
                if (auto it = s_pending.find(overlapped); it != s_pending.end())
                {
                    from = it->second;
                    s_pending.erase(it);
                }
            }

            if (from && done)
                NoteReceive(from);
        }

        WSASetLastError(error);
        return done;
    }

    // The joining address, if it is neither the DirectConnect host nor one that answered on the local network.
    void RedirectJoin(uint8_t* record)
    {
        const sockaddr_in target = Target();
        if (!target.sin_addr.s_addr || !s_targetAnswered)
            return;

        auto* url = reinterpret_cast<wchar_t*>(record + Session_Url);
        char text[INET_ADDRSTRLEN]{};
        size_t length = 0;
        for (; length < Session_UrlChars && url[length]; ++length)
        {
            if (length + 1 >= sizeof(text) || url[length] >= 0x80)
                return;
            text[length] = static_cast<char>(url[length]);
        }

        in_addr address{};
        if (inet_pton(AF_INET, text, &address) != 1 || address.s_addr == target.sin_addr.s_addr ||
            !AnnouncedByTarget(address.s_addr))
            return;

        char targetText[INET_ADDRSTRLEN]{};
        inet_ntop(AF_INET, &target.sin_addr, targetText, sizeof(targetText));
        size_t i = 0;
        for (; targetText[i] && i + 1 < Session_UrlChars; ++i)
            url[i] = static_cast<wchar_t>(targetText[i]);
        url[i] = L'\0';
        s_announced = address.s_addr;
        spdlog::info("DirectConnect: the host announced {}, joining {} instead", text, targetText);
    }

    char __cdecl Join_Hook(uint8_t* record)
    {
        if (record)
            RedirectJoin(record);

        return g_join.ccall<char>(record);
    }
}

std::string DirectConnect_Redirect(const std::string& host)
{
    in_addr address{};
    const uint32_t announced = s_announced;
    const sockaddr_in target = Target();
    if (!announced || !target.sin_addr.s_addr || inet_pton(AF_INET, host.c_str(), &address) != 1 || address.s_addr != announced)
        return host;

    char text[INET_ADDRSTRLEN]{};
    inet_ntop(AF_INET, &target.sin_addr, text, sizeof(text));
    return text;
}

bool DirectConnect_SetTarget(const std::string& host, bool save)
{
    if (!s_installed)
    {
        spdlog::error("DirectConnect: not installed, '{}' cannot be the host", host);
        return false;
    }

    s_resolveIni = false;
    if (!Resolve(host))
        return false;

    if (save)
    {
        sDirectConnect.text = host;
        Config::Write(sDirectConnect);
    }
    return true;
}

std::string DirectConnect_Host()
{
    return sDirectConnect;
}

bool DirectConnect_IsTarget(const wchar_t* address)
{
    in_addr parsed{};
    const uint32_t target = s_targetAddress;
    if (!address || !target || !ParseAddress(address, parsed))
        return false;

    // A host on this PC reached as 127.0.0.1 announces this PC's LAN address
    const bool loopback = (ntohl(target) >> 24) == 127;
    return parsed.s_addr == target || AnnouncedByTarget(parsed.s_addr) || (loopback && s_targetAnswered && IsOwnAddress(parsed.s_addr));
}

FEATURE(PreInit, DirectConnect)
{
    const std::string& target = sDirectConnect;
    // The LAN query port, 9100, as the network library's discovery constructor 10DC3A40 reads it
    auto queryPort = hook::pattern("66 8B 0D ? ? ? ? 66 89 4E 18 A0 ? ? ? ? 84 C0 74 0C 8B CE E8 ? ? ? ? 89 46 1C EB 07 C7 46 1C 00 00 00 00");
    auto joinSession = hook::pattern("55 8B EC 83 E4 F8 81 EC 14 02 00 00 A1 ? ? ? ? 8B 0D ? ? ? ? 53 56 8B 75 08 89 84 24 18 02 00 00");
    if (queryPort.size() != 1)
    {
        spdlog::error("DirectConnect: pattern not found, not installed");
        return;
    }

    auto queryPortWord = *queryPort.get_first<const uint16_t*>(3);
    s_queryPort = *queryPortWord;
    if (s_queryPort != StockQueryPort)
    {
        spdlog::error("DirectConnect: LAN query port reads {} at {:08X}, expected {}, not installed", s_queryPort,
            reinterpret_cast<uintptr_t>(queryPortWord), StockQueryPort);
        return;
    }

    if (!GetModuleHandleA("ws2_32.dll"))
    {
        spdlog::error("DirectConnect: ws2_32.dll is not loaded, not installed");
        return;
    }

    // Our own copies go out through the real sendto
    s_sendto = reinterpret_cast<sendto_t>(GetProcAddress(GetModuleHandleA("ws2_32.dll"), "sendto"));

    const bool hooked =
        PatchIat("WSASendTo", &WSASendTo_Hook, s_WSASendTo) &
        PatchIat("WSARecvFrom", &WSARecvFrom_Hook, s_WSARecvFrom) &
        PatchIat("WSAGetOverlappedResult", &WSAGetOverlappedResult_Hook, s_WSAGetOverlappedResult);

    if (joinSession.size() == 1)
        g_join = safetyhook::create_inline(joinSession.get_first(0), reinterpret_cast<void*>(&Join_Hook));
    else
        spdlog::error("DirectConnect: pattern not found, joins are not redirected");

    s_installed = hooked;
    s_resolveIni = target.find_first_not_of(" \t") != std::string::npos;
    if (s_resolveIni)
        spdlog::info("DirectConnect: LAN queries on UDP {} also go to '{}'{}", s_queryPort, target, hooked ? "" : " (partly hooked)");
    else
        spdlog::info("DirectConnect: installed{}; no host until IP JOIN names one", hooked ? "" : " (partly hooked)");
}

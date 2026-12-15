#pragma once
// The SCCTEd link transport (ee_scctedit_protocol.h): the Phase 5 shared mapping and rings, header only and without
// exceptions, so the engine editor (x64), the test stub (x86) and the mod's plugin inside SCCTEd (x86) share one copy.
// The mod vendors this file and the two protocol headers unchanged.
//
// The backend creates the mapping and publishes on "updates"; the editor connects, checks the backend's identity and
// publishes on "controls". Each ring is single producer, single consumer, with full-barrier Interlocked counters.
#include "ee_scctedit_protocol.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <string_view>

namespace ee::sced {
using Packet = std::array<std::uint8_t, EE_SIM_MESSAGE_BYTES>;

// Local\EnhancedEngine.scctedit.NAME, or empty for an invalid name (1-80 of A-Z a-z 0-9 _ -).
inline std::wstring channelBase(std::wstring_view name)
{
    constexpr std::wstring_view allowed = L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
    if (name.empty() || name.size() > 80 || name.find_first_not_of(allowed) != name.npos)
        return {};
    return L"Local\\EnhancedEngine.scctedit." + std::wstring(name);
}

inline std::uint64_t creationTime(HANDLE process)
{
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(process, &creation, &exit, &kernel, &user))
        return 0;
    return (std::uint64_t(creation.dwHighDateTime) << 32) | creation.dwLowDateTime;
}

inline std::uint32_t acquire(std::uint32_t& word)
{
    static_assert(sizeof(LONG) == sizeof(std::uint32_t));
    return std::uint32_t(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(&word), 0, 0));
}

inline void release(std::uint32_t& word, std::uint32_t value)
{
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&word), LONG(value));
}

// A whole message: the header is stamped by Link::send.
template <class T> Packet pack(const T& message)
{
    static_assert(sizeof(T) <= EE_SIM_MESSAGE_BYTES);
    Packet packet{};
    std::memcpy(packet.data(), &message, sizeof message);
    return packet;
}

// The validated header of a received packet, or a header with magic 0.
inline ee_sced_header headerOf(const Packet& packet)
{
    ee_sced_header h{};
    std::memcpy(&h, packet.data(), sizeof h);
    if (h.magic != EE_SCED_MAGIC || h.major != EE_SCED_MAJOR || h.size < sizeof h || h.size > packet.size())
        h.magic = 0;
    return h;
}

// The known prefix of a message; fields the sender did not write stay zero.
template <class T> T read(const Packet& packet)
{
    T value{};
    auto h = headerOf(packet);
    std::memcpy(&value, packet.data(), (std::min<size_t>)(sizeof value, h.magic ? h.size : 0));
    return value;
}

template <size_t N> void copyText(char (&to)[N], std::string_view text)
{
    auto n = (std::min)(text.size(), N - 1);
    std::memcpy(to, text.data(), n);
    std::memset(to + n, 0, N - n);
}

template <size_t N> std::string text(const char (&from)[N])
{
    return std::string(from, strnlen(from, N));
}

class Link {
    HANDLE map_ = nullptr, updates_ = nullptr, controls_ = nullptr, peer_ = nullptr;
    ee_sim_shared* shared_ = nullptr;
    bool backend_ = false;
    std::uint64_t sequence_ = 0, identity_ = 0;

    static void closeHandle(HANDLE& handle)
    {
        if (handle)
            CloseHandle(handle);
        handle = nullptr;
    }

    static bool push(ee_sim_ring& ring, HANDLE event, const Packet& packet)
    {
        auto write = acquire(ring.write_sequence);
        if (write - acquire(ring.read_sequence) >= EE_SIM_RING_SLOTS)
            return false;
        std::memcpy(ring.slots[write % EE_SIM_RING_SLOTS], packet.data(), packet.size());
        release(ring.write_sequence, write + 1);
        SetEvent(event);
        return true;
    }

    static bool pop(ee_sim_ring& ring, Packet& packet)
    {
        auto sequence = acquire(ring.read_sequence);
        auto pending = acquire(ring.write_sequence) - sequence;
        if (!pending || pending > EE_SIM_RING_SLOTS)
            return false;
        std::memcpy(packet.data(), ring.slots[sequence % EE_SIM_RING_SLOTS], packet.size());
        release(ring.read_sequence, sequence + 1);
        return true;
    }

public:
    Link() = default;
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;
    ~Link() { close(); }

    void close()
    {
        if (shared_)
            UnmapViewOfFile(shared_);
        shared_ = nullptr;
        closeHandle(map_);
        closeHandle(updates_);
        closeHandle(controls_);
        closeHandle(peer_);
        sequence_ = identity_ = 0;
    }

    bool open() const { return shared_ != nullptr; }
    bool backend() const { return backend_; }
    HANDLE updateEvent() const { return updates_; }
    HANDLE controlEvent() const { return controls_; }
    std::uint32_t backendPid() const { return shared_ ? shared_->producer_pid : 0; }

    // Backend: creates the mapping. False when the name is invalid or a previous mapping still exists.
    bool create(std::wstring_view name)
    {
        close();
        auto base = channelBase(name);
        if (base.empty())
            return false;
        map_ = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(ee_sim_shared), (base + L".map").c_str());
        if (!map_ || GetLastError() == ERROR_ALREADY_EXISTS)
        {
            close();
            return false;
        }
        updates_ = CreateEventW(nullptr, FALSE, FALSE, (base + L".updates").c_str());
        controls_ = CreateEventW(nullptr, FALSE, FALSE, (base + L".controls").c_str());
        shared_ = static_cast<ee_sim_shared*>(MapViewOfFile(map_, FILE_MAP_WRITE, 0, 0, sizeof(ee_sim_shared)));
        if (!updates_ || !controls_ || !shared_)
        {
            close();
            return false;
        }
        backend_ = true;
        shared_->producer_pid = GetCurrentProcessId();
        shared_->producer_creation_time = creationTime(GetCurrentProcess());
        shared_->transport_version = EE_SIM_TRANSPORT_VERSION;
        release(shared_->ready, EE_SIM_READY);
        return true;
    }

    // Editor: connects to a backend's mapping and checks that its process is the one that created it. expectedPid 0
    // accepts any backend process.
    bool connect(std::wstring_view name, std::uint32_t expectedPid = 0)
    {
        close();
        auto base = channelBase(name);
        if (base.empty())
            return false;
        map_ = OpenFileMappingW(FILE_MAP_WRITE, FALSE, (base + L".map").c_str());
        if (!map_)
            return false;
        shared_ = static_cast<ee_sim_shared*>(MapViewOfFile(map_, FILE_MAP_WRITE, 0, 0, sizeof(ee_sim_shared)));
        if (shared_ && acquire(shared_->ready) == EE_SIM_READY && shared_->transport_version == EE_SIM_TRANSPORT_VERSION
            && (!expectedPid || shared_->producer_pid == expectedPid))
        {
            peer_ = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, shared_->producer_pid);
            updates_ = OpenEventW(SYNCHRONIZE, FALSE, (base + L".updates").c_str());
            controls_ = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, (base + L".controls").c_str());
            if (peer_)
                identity_ = creationTime(peer_);
            if (identity_ && identity_ == shared_->producer_creation_time && updates_ && controls_ && alive())
            {
                backend_ = false;
                return true;
            }
        }
        close();
        return false;
    }

    // Editor: the backend process still runs.
    bool alive() const { return peer_ && WaitForSingleObject(peer_, 0) == WAIT_TIMEOUT; }

    // Stamps the header (magic, version, type, size, sequence, time) and publishes in this side's direction.
    template <class T> bool send(T message, std::uint16_t type)
    {
        if (!shared_)
            return false;
        message.header = ee_sced_header{EE_SCED_MAGIC, EE_SCED_MAJOR, EE_SCED_MINOR, type, 0, sizeof(T), sequence_ + 1,
            GetTickCount64() * 1000};
        auto packet = pack(message);
        bool sent = backend_ ? push(shared_->updates, updates_, packet) : push(shared_->controls, controls_, packet);
        if (sent)
            ++sequence_;
        return sent;
    }

    // Publishes a packed message whose header already holds its type and size; stamps the rest of the header.
    bool sendPacket(Packet packet)
    {
        ee_sced_header h{};
        std::memcpy(&h, packet.data(), sizeof h);
        if (!shared_ || h.size < sizeof h || h.size > packet.size())
            return false;
        h = ee_sced_header{EE_SCED_MAGIC, EE_SCED_MAJOR, EE_SCED_MINOR, h.type, 0, h.size, sequence_ + 1, GetTickCount64() * 1000};
        std::memcpy(packet.data(), &h, sizeof h);
        bool sent = backend_ ? push(shared_->updates, updates_, packet) : push(shared_->controls, controls_, packet);
        if (sent)
            ++sequence_;
        return sent;
    }

    // Receives the other side's next message.
    bool receive(Packet& packet)
    {
        if (!shared_)
            return false;
        return backend_ ? pop(shared_->controls, packet) : pop(shared_->updates, packet);
    }

    // Free slots in this side's outgoing ring.
    std::uint32_t room() const
    {
        if (!shared_)
            return 0;
        auto& ring = backend_ ? shared_->updates : shared_->controls;
        return EE_SIM_RING_SLOTS - (acquire(ring.write_sequence) - acquire(ring.read_sequence));
    }
};
}

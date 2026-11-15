#include "stdafx.h"
#include "feature.hpp"
#include "version.h"

// Every session description carries a version number. The LAN server list grays out and refuses to join
// games with a different number. Retail never set it, so every copy compared 0 with 0. Enhanced
// will now set this to prevent incompatible versions from joining each other's games.

constexpr bool bNetVersion = true;

namespace
{
    SafetyHookMid g_descCtor{};

    void DescCtor(SafetyHookContext& ctx)
    {
        *reinterpret_cast<uint32_t*>(ctx.esi + 0x0C) = NET_VERSION;
    }

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }
}

FEATURE(PreInit, NetVersion)
{
    if (!bNetVersion || NET_VERSION == 0)
        return;

    auto descCtor = hook::pattern("89 46 14 89 46 18 89 46 0C 89 46 20 89 46 30 89 46 34 5F 8B C6 5E C3");
    auto join     = hook::pattern("85 FF 74 23 E8 ? ? ? ? 3B 87 4C 04 00 00 75 16 8B CE E8");
    if (descCtor.size() != 1 || join.size() != 1)
    {
        spdlog::error("NetVersion: pattern not found (description {}, join {}), not installed", descCtor.size(), join.size());
        return;
    }

    const auto ownVersion = injector::GetBranchDestination(join.get_first(4)).as_int();
    if (!BytesAre(ownVersion, { 0xA1 }) || !BytesAre(ownVersion + 0x05, { 0x85, 0xC0, 0x74, 0x12, 0xE8 }) ||
        !BytesAre(ownVersion + 0x17, { 0x8B, 0x40, 0x0C, 0xC3 }))
    {
        spdlog::error("NetVersion: own-version getter not as expected, not installed");
        return;
    }

    // After the constructor has zeroed the field; a received description's own value then replaces ours
    g_descCtor = safetyhook::create_mid(descCtor.get_first(9), DescCtor);
    if (!g_descCtor)
    {
        spdlog::error("NetVersion: description hook failed, not installed");
        return;
    }

    // The client's own number comes from its local description, which it may not have while browsing
    injector::WriteMemory<uint8_t>(ownVersion, 0xB8, true);
    injector::WriteMemory<uint32_t>(ownVersion + 1, NET_VERSION, true);
    injector::WriteMemory<uint8_t>(ownVersion + 5, 0xC3, true);

    spdlog::info("NetVersion: co-op version {}", NET_VERSION);
}

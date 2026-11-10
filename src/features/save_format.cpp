#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"
#include "scct_globals.hpp"

// Enhanced uses separate profile (.enp) and save files to prevent either game from deleting the other's saves
// when loading a profile. The stock game removes save records whose files are missing. Incompatible save changes
// only require a new SaveExtension, allowing old records to be discarded while profile progress carries over.
//
// Save records store the map identity in one byte, which is insufficient for custom maps. This extends it to
// 24 bits using the existing byte at +0xC and two unused bytes at +0xE.

namespace
{
    constexpr wchar_t SaveExtension[]  = L".en0";
    constexpr wchar_t AutoSaveFormat[] = L"%s\\AutoSave.en0";
    constexpr wchar_t ProfileFormat[]  = L"%s\\%s.enp";
    constexpr uint8_t ProfileVersion   = 0x0E;
    constexpr size_t  ProfileHeader    = 2 + 30 * 4;   // version, a byte, 30 dwords; then the arrays
    constexpr ptrdiff_t Save_Map       = 0x0C;         // low byte; +0xD is the difficulty
    constexpr ptrdiff_t Save_MapHigh   = 0x0E;
    constexpr ptrdiff_t Map_Identity   = 0x34;
    constexpr size_t    Malloc_Free    = 2;

    struct FStringLayout
    {
        wchar_t* data;
        int32_t  count;
        int32_t  max;
    };

    using ProfilePath_t = FStringLayout*(__cdecl*)(FStringLayout* out, FStringLayout* name);

    SafetyHookInline g_profileExists{};
    SafetyHookMid    g_writeMap{};
    SafetyHookMid    g_readMap[4]{};
    ProfilePath_t    g_profilePath = nullptr;

    uint32_t SaveMap(uintptr_t save)
    {
        auto bytes = reinterpret_cast<const uint8_t*>(save);
        return bytes[Save_Map] | (*reinterpret_cast<const uint16_t*>(bytes + Save_MapHigh) << 8);
    }

    // FCompactIndex: sign and continue in the first byte with 6 value bits, then 7 value bits per byte.
    bool ReadCompactIndex(const std::vector<uint8_t>& data, size_t& at, int32_t& value)
    {
        if (at >= data.size())
            return false;
        uint8_t b = data[at++];
        const bool negative = b & 0x80;
        uint32_t v = b & 0x3F;
        for (int shift = 6; b & (shift == 6 ? 0x40 : 0x80); shift += 7)
        {
            if (at >= data.size() || shift > 27)
                return false;
            b = data[at++];
            v |= (b & 0x7F) << shift;
        }
        value = negative ? -static_cast<int32_t>(v) : static_cast<int32_t>(v);
        return true;
    }

    // The stock profile without its save list: missions, co-op missions and the two stats arrays are kept.
    bool StockProfileWithoutSaves(const std::filesystem::path& file, std::vector<uint8_t>& out)
    {
        std::ifstream in(file, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (data.size() < ProfileHeader || data[0] != ProfileVersion)
            return false;

        size_t at = ProfileHeader;
        for (size_t elementSize : { 8u, 8u, 0x38u, 0x38u })
        {
            int32_t count = 0;
            if (!ReadCompactIndex(data, at, count) || count < 0 || at + count * elementSize > data.size())
                return false;
            at += count * elementSize;
        }

        out.assign(data.begin(), data.begin() + at);
        out.push_back(0);   // an empty save list
        return true;
    }

    void CopyStockProfile(FStringLayout* name)
    {
        FStringLayout path{};
        g_profilePath(&path, name);
        if (!path.count)
            return;

        const std::filesystem::path enhanced = path.data;
        auto gmalloc = scct::GMalloc;
        reinterpret_cast<void(__thiscall*)(void*, void*)>((*reinterpret_cast<uintptr_t**>(gmalloc))[Malloc_Free])(gmalloc, path.data);

        auto stock = enhanced;
        stock.replace_extension(L".dat");
        std::error_code error;
        if (std::filesystem::exists(enhanced, error) || !std::filesystem::exists(stock, error))
            return;

        std::vector<uint8_t> profile;
        if (!StockProfileWithoutSaves(stock, profile))
        {
            spdlog::error("SaveFormat: {} is not a profile this version reads, not copied", stock.string());
            return;
        }
        std::ofstream(enhanced, std::ios::binary).write(reinterpret_cast<const char*>(profile.data()), profile.size());
        spdlog::info("SaveFormat: {} created from the stock profile, progress kept, saves not carried over", enhanced.string());
    }

    int __fastcall ProfileExists_Hook(void* profiles, void*, FStringLayout* name)
    {
        CopyStockProfile(name);
        return g_profileExists.thiscall<int>(profiles, name);
    }

    bool PointsTo(uintptr_t at, const wchar_t* text)
    {
        auto string = *reinterpret_cast<const wchar_t* const*>(at);
        const size_t size = (wcslen(text) + 1) * sizeof(wchar_t);
        return scct::IsReadable(string, size) && memcmp(string, text, size) == 0;
    }
}

FEATURE(PreInit, SaveFormat)
{
    auto profileFormat = hook::pattern("8B 48 04 83 C4 08 85 C9 74 04 8B 00 EB 05 B8 ? ? ? ? 56 8B 74 24 18 50 68");
    auto saveExtension = hook::pattern("8B 15 ? ? ? ? 52 8D 4C 24 08 E8 ? ? ? ? 8B 74 24 14 8D 44 24 04 50 8B CE E8");
    auto autoSave      = hook::pattern("8D 0C 24 51 8D 94 24 04 02 00 00 68 ? ? ? ? 52 E8 ? ? ? ? 8B 8C 24 14 04 00 00 83 C4 0C");
    auto profileExists = hook::pattern("A1 ? ? ? ? 83 EC 18 85 C0 56 8B F1 75 09 33 C0 5E 83 C4 18 C2 04 00 57 8B 7C 24 24");
    auto serialize     = hook::pattern("83 C4 08 8B F8 8B 17 6A 01 8D 46 0C 50 8B CF FF 52 04 8B 17 6A 01 83 C6 0D 56 8B CF FF 52 04");
    auto deserialize   = hook::pattern("83 C4 08 8B F0 8B 06 6A 01 8D 4F 0C 51 8B CE FF 50 04 8B 16 6A 01 83 C7 0D 57 8B CE FF 52 04");
    auto copyRecord    = hook::pattern("8A 4F 0C 88 4B 0C 8A 57 0D 88 53 0D");
    auto addRecord     = hook::pattern("8A 4F 0C 88 4E 0C 8A 57 0D 88 56 0D");
    auto assignRecord  = hook::pattern("8A 47 0C 88 46 0C 8A 4F 0D 88 4E 0D");
    auto sortRecord    = hook::pattern("56 8B CF E8 ? ? ? ? 8A 4E 0C 88 4F 0C 8A 56 0D 88 57 0D");
    auto writeMap      = hook::pattern("85 C0 74 08 8A 50 34 88 56 0C EB 04 C6 46 0C 00 8B 07 8B 88 7C 01 00 00");
    auto readMap0      = hook::pattern("8B 89 AC 00 00 00 C1 E0 04 0F B6 54 01 0C 89 54 24 04");
    auto readMap1      = hook::pattern("8B 44 24 04 85 C0 75 33 0F B6 46 0C 50 B9");
    auto readMap2      = hook::pattern("85 C0 74 49 0F B6 46 0C 50 B9");
    auto readMap3      = hook::pattern("E8 ? ? ? ? 0F B6 46 0C 50 8B CF E8");
    if (profileFormat.size() != 2 || saveExtension.size() != 1 || autoSave.size() != 1 || profileExists.size() != 1 || serialize.size() != 1 ||
        deserialize.size() != 1 || copyRecord.size() != 2 || addRecord.size() != 1 || assignRecord.size() != 1 ||
        sortRecord.size() != 1 || writeMap.size() != 1 ||
        readMap0.size() != 1 || readMap1.size() != 1 || readMap2.size() != 1 || readMap3.size() != 1)
    {
        spdlog::error("SaveFormat: pattern not found, not installed");
        return;
    }

    // The profile and .ini path builders are byte-identical apart from their format string
    uintptr_t profileFormatAt = 0;
    profileFormat.for_each_result([&](hook::pattern_match match)
    {
        if (PointsTo(reinterpret_cast<uintptr_t>(match.get<void>(0x1A)), L"%s\\%s.dat"))
            profileFormatAt = reinterpret_cast<uintptr_t>(match.get<void>(0x1A));
    });
    const auto saveExtensionAt = *saveExtension.get_first<uintptr_t>(2);
    const auto autoSaveAt      = reinterpret_cast<uintptr_t>(autoSave.get_first(0x0C));
    if (!profileFormatAt || !PointsTo(saveExtensionAt, L".sav") || !PointsTo(autoSaveAt, L"%s\\AutoSave.sav"))
    {
        spdlog::error("SaveFormat: file names not as expected, not installed");
        return;
    }

    g_profilePath = reinterpret_cast<ProfilePath_t>(injector::GetBranchDestination(profileExists.get_first(0x23)).as_int());
    g_profileExists = safetyhook::create_inline(profileExists.get_first(0), reinterpret_cast<void*>(ProfileExists_Hook));
    if (!g_profileExists)
    {
        spdlog::error("SaveFormat: profile hook FAILED, not installed");
        return;
    }

    injector::WriteMemory(profileFormatAt, ProfileFormat, true);
    injector::WriteMemory(saveExtensionAt, SaveExtension, true);
    injector::WriteMemory(autoSaveAt, AutoSaveFormat, true);

    // Map and difficulty move as one dword, so +0xE..0xF travel with +0xC
    injector::WriteMemory<uint8_t>(serialize.get_first(0x08), 4, true);
    injector::WriteMemory<uint8_t>(serialize.get_first(0x15), 0, true);
    injector::WriteMemory<uint8_t>(deserialize.get_first(0x08), 4, true);
    injector::WriteMemory<uint8_t>(deserialize.get_first(0x15), 0, true);
    auto widenCopy = [](hook::pattern_match match)
    {
        injector::WriteMemory<uint8_t>(match.get<void>(0), 0x8B, true);   // MOV r8 -> MOV r32
        injector::WriteMemory<uint8_t>(match.get<void>(3), 0x89, true);
    };
    copyRecord.for_each_result(widenCopy);
    addRecord.for_each_result(widenCopy);
    assignRecord.for_each_result(widenCopy);
    injector::WriteMemory<uint8_t>(sortRecord.get_first(0x08), 0x8B, true);
    injector::WriteMemory<uint8_t>(sortRecord.get_first(0x0B), 0x89, true);

    // EAX is the map, or null when the level is not registered
    g_writeMap = safetyhook::create_mid(writeMap.get_first(0x10), [](SafetyHookContext& ctx)
    {
        const int32_t identity = ctx.eax ? *reinterpret_cast<int32_t*>(ctx.eax + Map_Identity) : 0;
        *reinterpret_cast<uint16_t*>(ctx.esi + Save_MapHigh) = static_cast<uint16_t>(identity >> 8);
    });
    g_readMap[0] = safetyhook::create_mid(readMap0.get_first(0x0E), [](SafetyHookContext& ctx) { ctx.edx = SaveMap(ctx.ecx + ctx.eax); });
    g_readMap[1] = safetyhook::create_mid(readMap1.get_first(0x0C), [](SafetyHookContext& ctx) { ctx.eax = SaveMap(ctx.esi); });
    g_readMap[2] = safetyhook::create_mid(readMap2.get_first(0x08), [](SafetyHookContext& ctx) { ctx.eax = SaveMap(ctx.esi); });
    g_readMap[3] = safetyhook::create_mid(readMap3.get_first(0x09), [](SafetyHookContext& ctx) { ctx.eax = SaveMap(ctx.esi); });
    if (!g_writeMap || !g_readMap[0] || !g_readMap[1] || !g_readMap[2] || !g_readMap[3])
        spdlog::error("SaveFormat: save map hooks FAILED, custom map saves may not load");

    spdlog::info("SaveFormat: profiles .enp, saves .en0");
}

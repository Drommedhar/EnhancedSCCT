#include "stdafx.h"
#include "feature.hpp"

// A loose file is read in place of its copy in dynamic-pc.umd. The UMD's Lookup reports a miss for any name the
// plain file manager can open, and both of its callers then hand the request to the plain manager.

constexpr bool bUmdLooseFirst = true;

namespace
{
    // FFileManagerArc
    constexpr ptrdiff_t Arc_FileManager = 0x04;   // FFileManager*, the plain manager the UMD forwards misses to

    using FileSize_t = int(__thiscall*)(void* self, const wchar_t* filename);
    constexpr size_t FileManager_FileSize = 4;

    SafetyHookInline g_lookup{};

    void* __fastcall Lookup_Hook(void* self, void*, const wchar_t* filename)
    {
        auto plain = *reinterpret_cast<void**>(static_cast<uint8_t*>(self) + Arc_FileManager);
        if (plain && filename && (*static_cast<FileSize_t**>(plain))[FileManager_FileSize](plain, filename) >= 0)
            return nullptr;

        return g_lookup.thiscall<void*>(self, filename);
    }
}

FEATURE(PreInit, UmdLooseFirst)
{
    if (!bUmdLooseFirst)
        return;

    auto pattern = hook::pattern("83 EC 10 8B 44 24 14 53 55 56 57 8B F1 50 8D 4C 24 18 33 ED 51 89 6C 24 18 E8 ? ? ? ? 8B 46 24 83 C4 08 33 FF 3B C5 7E 44");
    if (pattern.size() != 1)
    {
        spdlog::error("UmdLooseFirst: pattern not found, not installed");
        return;
    }

    auto lookup = pattern.get_first(0);
    g_lookup = safetyhook::create_inline(lookup, Lookup_Hook);
    spdlog::info("UmdLooseFirst: Lookup hook at {:08X} {}", reinterpret_cast<uintptr_t>(lookup), g_lookup ? "installed" : "FAILED");
}

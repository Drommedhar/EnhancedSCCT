#include "stdafx.h"
#include "feature.hpp"

// Loading screen text normally comes from Localization\LoadingScreens.int, which is shared by all maps.
// Custom maps can override it with a [LoadingScreens] section in their own localization file, with the
// shared file remaining the fallback for any missing keys.

namespace
{
    constexpr ptrdiff_t Map_LocalizationFile = 0x4C;   // FString

    using Localize_t = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                const wchar_t* language, int optional, int unknown);
    using FindMap_t  = uint8_t*(__thiscall*)(void* registry, const wchar_t* name);

    Localize_t g_localize = nullptr;
    FindMap_t  g_findMap = nullptr;
    void*      g_registry = nullptr;

    // Called in place of Localize by the loading screen only; section is the map name
    const wchar_t* __cdecl LoadingScreenText(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                             const wchar_t* language, int optional, int unknown)
    {
        std::wstring name;
        if (section && key)
        {
            // Continuing a save names the map with its file extension, which the stock text lookup does not strip
            if (auto dot = wcschr(section, L'.'))
            {
                name.assign(section, dot);
                section = name.c_str();
            }
            if (auto map = g_findMap(g_registry, section))
            {
                auto file = *reinterpret_cast<const wchar_t**>(map + Map_LocalizationFile);
                if (file && *file)
                {
                    auto text = g_localize(L"LoadingScreens", key, file, language, 1, unknown);
                    if (text && *text)
                        return text;
                }
            }
        }
        return g_localize(section, key, package, language, optional, unknown);
    }
}

FEATURE(PreInit, LoadingScreens)
{
    auto location = hook::pattern("8B 0D ? ? ? ? 56 57 6A 01 6A 01 53 51 68 ? ? ? ? 50 E8 ? ? ? ? 83 C4 18 50 8D 4C 24 18 E8");
    auto overview = hook::pattern("8B 0D ? ? ? ? 6A 01 6A 01 53 51 68 ? ? ? ? 50 E8 ? ? ? ? 83 C4 18 50 8D 4C 24 18 E8");
    auto tip      = hook::pattern("8B 15 ? ? ? ? 6A 01 6A 01 53 52 51 50 E8 ? ? ? ? 83 C4 18 50 8D 4C 24 18 E8");
    auto findMap  = hook::pattern("50 B9 ? ? ? ? E8 ? ? ? ? 85 C0 74 08 8A 50 34 88 56 0C");
    if (location.size() != 1 || overview.size() != 1 || tip.size() != 1 || findMap.size() != 1)
    {
        spdlog::error("LoadingScreens: pattern not found, not installed");
        return;
    }

    void* calls[] = { location.get_first(0x14), overview.get_first(0x12), tip.get_first(0x0E) };
    g_localize = reinterpret_cast<Localize_t>(injector::GetBranchDestination(calls[0]).as_int());
    for (auto call : calls)
    {
        if (injector::GetBranchDestination(call).as_int() != reinterpret_cast<uintptr_t>(g_localize))
        {
            spdlog::error("LoadingScreens: the loading screen's calls do not all reach Localize, not installed");
            return;
        }
    }

    g_registry = *findMap.get_first<void*>(2);
    g_findMap  = reinterpret_cast<FindMap_t>(injector::GetBranchDestination(findMap.get_first(6)).as_int());
    for (auto call : calls)
        injector::MakeCALL(call, LoadingScreenText, true);
    spdlog::info("LoadingScreens: a map's own [LoadingScreens] section is read before LoadingScreens.int");
}

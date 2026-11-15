#include "stdafx.h"
#include "feature.hpp"
#include "version.h"

// The Game Mode page shows Settings.ini's DisplayedVersion when it is set, or the exe's own version string
// as a fallback. Only this page's read is redirected, because the exe reads that string elsewhere too.

constexpr bool bMenuVersion = true;

namespace
{
    // The page copies up to the second '.', so the text may hold one
    constexpr const wchar_t* Displayed = L"Enhanced v" APP_STRING;
}

FEATURE(PreInit, MenuVersion)
{
    if (!bMenuVersion)
        return;

    auto pattern = hook::pattern("8B 3D ? ? ? ? 66 8B 07 33 C9 32 D2 66 3B C3 74 34 81 F9 FF 00 00 00");
    if (pattern.size() != 1)
    {
        spdlog::error("MenuVersion: pattern not found, not installed");
        return;
    }

    const auto at = reinterpret_cast<uintptr_t>(pattern.get_first(0));
    injector::WriteMemory<uint8_t>(at, 0xBF, true);
    injector::WriteMemory<uint32_t>(at + 1, reinterpret_cast<uint32_t>(Displayed), true);
    injector::WriteMemory<uint8_t>(at + 5, 0x90, true);

    spdlog::info("MenuVersion: Game Mode shows \"Enhanced v{}\"", APP_STRING);
}

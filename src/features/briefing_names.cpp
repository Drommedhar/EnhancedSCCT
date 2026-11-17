#include "stdafx.h"
#include "feature.hpp"

// A custom map should avoid adding character names to the stock PreGameMenus file, as this replaces the original.
// Instead, it checks its own localization file first ([GENERAL] PersoName_<NAME>),
// then falls back to PreGameMenus as before.

namespace
{
    using Localize_t = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                const wchar_t* language, int, int);

    SafetyHookMid g_name{};
    Localize_t    g_localize = nullptr;

    // The hook runs before the arguments are popped. [ESP+4] holds the upper-cased name,
    // while [ESP+0x40] and [ESP+0x44] hold the map localization file's FString data and count.
    void Name(SafetyHookContext& ctx)
    {
        auto name = *reinterpret_cast<const wchar_t**>(ctx.esp + 0x04);
        auto file = *reinterpret_cast<const wchar_t**>(ctx.esp + 0x40);
        if (!name || !file || !*reinterpret_cast<int32_t*>(ctx.esp + 0x44))
            return;

        const std::wstring key = std::wstring(L"PersoName_") + name;
        auto text = g_localize(L"GENERAL", key.c_str(), file, nullptr, 0, 1);
        if (text && *text && wcsncmp(text, L"<?", 2) != 0)
            ctx.eax = reinterpret_cast<uintptr_t>(text);
    }
}

FEATURE(PreInit, BriefingNames)
{
    auto name = hook::pattern("8D 4C 24 4C 51 8B CE E8 ? ? ? ? 8B 48 04 85 C9 74 04 8B 00 EB 05 B8 ? ? ? ? 6A 01 6A 00 6A 00 68 ? ? ? ? 50 68 ? ? ? ? E8 ? ? ? ? 83 C4 18 50 8D 4C 24 38 E8");
    if (name.size() != 1)
    {
        spdlog::error("BriefingNames: pattern not found, not installed");
        return;
    }

    g_localize = reinterpret_cast<Localize_t>(injector::GetBranchDestination(name.get_first(0x2D)).as_int());
    g_name = safetyhook::create_mid(name.get_first(0x32), Name);
    if (!g_name)
    {
        spdlog::error("BriefingNames: hook FAILED, not installed");
        return;
    }
    spdlog::info("BriefingNames: installed");
}

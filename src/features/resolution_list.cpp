#include "stdafx.h"
#include "feature.hpp"

// Video menu resolution list is limited to 640x480 through 2048x1536.
// The list becomes a minimum of 640x480, sorted by width then height; the adapter's own order is not.

constexpr bool bResolutionList = true;

namespace
{
    constexpr int MinWidth  = 640;
    constexpr int MinHeight = 480;

    // FString: TArray<TCHAR>, Data then Num
    struct FString { const wchar_t* Data; int32_t Num; int32_t Max; };
    constexpr ptrdiff_t Stack_Height = 0x30;

    // The Display handler's mode list, which the menu shows in this order
    constexpr ptrdiff_t Handler_Modes    = 0x74;
    constexpr ptrdiff_t Handler_ModeNum  = 0x78;

    struct Mode
    {
        int32_t width;
        int32_t height;
        void*   refreshRates;   // TArray<INT>: Data, Num, Max
        int32_t refreshNum;
        int32_t refreshMax;
    };
    static_assert(sizeof(Mode) == 0x14);

    SafetyHookMid g_whitelist{};
    SafetyHookMid g_sort{};
    uintptr_t g_accept = 0;
    uintptr_t g_skip = 0;

    int ToInt(const FString& text)
    {
        return text.Num && text.Data ? _wtoi(text.Data) : 0;
    }

    void Whitelist_Hook(SafetyHookContext& ctx)
    {
        FString width{ reinterpret_cast<const wchar_t*>(ctx.esi), static_cast<int32_t>(ctx.edi), 0 };
        auto&   height = *reinterpret_cast<const FString*>(ctx.esp + Stack_Height);

        ctx.eip = ToInt(width) >= MinWidth && ToInt(height) >= MinHeight ? g_accept : g_skip;
    }

    // ESI is the Display handler, right after the list is built and before its rows are added
    void Sort_Hook(SafetyHookContext& ctx)
    {
        auto handler = reinterpret_cast<uint8_t*>(ctx.esi);
        auto modes = *reinterpret_cast<Mode**>(handler + Handler_Modes);
        int32_t count = *reinterpret_cast<int32_t*>(handler + Handler_ModeNum);
        if (!modes || count < 2)
            return;

        std::stable_sort(modes, modes + count, [](const Mode& a, const Mode& b)
        {
            return a.width != b.width ? a.width < b.width : a.height < b.height;
        });
    }
}

FEATURE(PreInit, ResolutionList)
{
    if (!bResolutionList)
        return;

    auto whitelist = hook::pattern("8B 7C 24 40 3B FD 8B 74 24 3C 8B C6 75 05 B8 ? ? ? ? 68 ? ? ? ? 50 E8 ? ? ? ? 8B 5C 24 3C 83 C4 08 85 C0");
    auto accept    = hook::pattern("8B 5C 24 18 8B 43 78 3B C5 89 44 24 20");
    auto skip      = hook::pattern("89 AC 24 84 00 00 00 8B 0D ? ? ? ? 8B 54 24 54 8B 01 68 ? ? ? ? 55 52 89 6C 24 64 89 6C 24 68");
    auto sort      = hook::pattern("8D 44 24 14 50 8B CE E8 ? ? ? ? 8B 46 78 3B C7 7F 2B 8B 4C 24 18 51 57");
    if (whitelist.size() != 1 || accept.size() != 1 || skip.size() != 1 || sort.size() != 1)
    {
        spdlog::error("ResolutionList: pattern not found, the menu keeps its own list");
        return;
    }

    g_accept = reinterpret_cast<uintptr_t>(accept.get_first(0));
    g_skip   = reinterpret_cast<uintptr_t>(skip.get_first(7));
    g_whitelist = safetyhook::create_mid(whitelist.get_first(12), Whitelist_Hook);
    g_sort      = safetyhook::create_mid(sort.get_first(12), Sort_Hook);
    spdlog::info("ResolutionList: every adapter mode from {}x{} up is offered in the video menu, by width then height{}",
        MinWidth, MinHeight, g_sort ? "" : " (sort FAILED, adapter order)");
}

#include "stdafx.h"
#include "feature.hpp"

namespace
{
    // Bink decodes the whole video into a fixed 640x480 texture, so a larger video overruns it.
    // The draw's 1/640 and 1/480 constants are shared with other draws, so its FMULs get our own.
    constexpr uint32_t MaxVideoWidth  = 3840;
    constexpr uint32_t MaxVideoHeight = 2160;

    constexpr size_t    RenderPaths   = 3;   // each creates a dynamic and a managed movie texture
    constexpr ptrdiff_t DynamicHeight = 10;
    constexpr ptrdiff_t DynamicWidth  = 15;
    constexpr ptrdiff_t ManagedHeight = 7;
    constexpr ptrdiff_t ManagedWidth  = 12;

    constexpr ptrdiff_t ScaleOperand = 2;

    const float InvMaxVideoWidth  = 1.0f / MaxVideoWidth;
    const float InvMaxVideoHeight = 1.0f / MaxVideoHeight;

    bool WriteDword(uintptr_t at, uint32_t value)
    {
        auto target = reinterpret_cast<void*>(at);

        DWORD previous = 0;
        if (!VirtualProtect(target, sizeof(value), PAGE_EXECUTE_READWRITE, &previous))
            return false;

        *reinterpret_cast<uint32_t*>(at) = value;

        VirtualProtect(target, sizeof(value), previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), target, sizeof(value));
        return true;
    }
}

FEATURE(PreInit, BinkResolution)
{
    auto dynamicCreate = hook::pattern("6A 16 68 00 02 00 00 6A 01 68 E0 01 00 00 68 80 02 00 00"); // 10C861F7, 10C8C00C, 10CA412B
    auto managedCreate = hook::pattern("6A 15 6A 00 6A 01 68 E0 01 00 00 68 80 02 00 00"); // 10C86214, 10C8C029, 10CA4148
    auto scale = hook::pattern("D8 0D ? ? ? ? 8B 0E 83 EC 08 85 C9 D9 5C 24 04 DB 06 7D 06 D8 05 ? ? ? ? D8 0D ? ? ? ? 8B 54 24 18 8B 44 24 24 8D 4C 24 30 D9 1C 24"); // 10C86498
    if (dynamicCreate.size() != RenderPaths || managedCreate.size() != RenderPaths || scale.size() != 1)
    {
        spdlog::error("BinkResolution: pattern not found, not installed");
        return;
    }

    // The draw's FMULs by 1/480, then by 1/640
    auto heightScale = reinterpret_cast<uintptr_t>(scale.get_first(0));
    auto widthScale  = reinterpret_cast<uintptr_t>(scale.get_first(0x1B));
    if (**reinterpret_cast<const float**>(heightScale + ScaleOperand) != 1.0f / 480 ||
        **reinterpret_cast<const float**>(widthScale + ScaleOperand) != 1.0f / 640)
    {
        spdlog::error("BinkResolution: unexpected constants at {:08X} / {:08X}, not installed", heightScale, widthScale);
        return;
    }

    bool written = true;
    for (size_t i = 0; i < RenderPaths; ++i)
    {
        auto dynamic = reinterpret_cast<uintptr_t>(dynamicCreate.get(i).get<void>());
        auto managed = reinterpret_cast<uintptr_t>(managedCreate.get(i).get<void>());
        written = written && WriteDword(dynamic + DynamicWidth, MaxVideoWidth) && WriteDword(dynamic + DynamicHeight, MaxVideoHeight);
        written = written && WriteDword(managed + ManagedWidth, MaxVideoWidth) && WriteDword(managed + ManagedHeight, MaxVideoHeight);
    }
    written = written &&
        WriteDword(heightScale + ScaleOperand, reinterpret_cast<uintptr_t>(&InvMaxVideoHeight)) &&
        WriteDword(widthScale + ScaleOperand, reinterpret_cast<uintptr_t>(&InvMaxVideoWidth));

    if (!written)
    {
        spdlog::error("BinkResolution: could not write the movie texture patch; it may be half applied");
        return;
    }

    spdlog::info("BinkResolution: movie texture {}x{}, was 640x480", MaxVideoWidth, MaxVideoHeight);
}

#include "stdafx.h"
#include "feature.hpp"

#include <bit>
#include <d3d9.h>

// Adds 4096, 8192 and 16384 shadow resolutions above the stock High level.
// The shadow buffer uses the selected resolution, capped by the device's maximum texture dimensions.
// The SM3 soft-shadow target scales to one eighth of the shadow resolution and is capped at 2048.

namespace
{
    constexpr int32_t HighLevel = 2;
    constexpr int32_t MaxLevel  = 5;
    constexpr int32_t HighSize  = 2048;
    constexpr int32_t LowSize   = 512;    // level 0; each level doubles it

    struct SoftSizePair { const char* pattern; ptrdiff_t first; ptrdiff_t second; };
    constexpr SoftSizePair SoftSizePairs[] = {
        { "8B 10 6A 01 6A 01 68 00 01 00 00 68 00 01 00 00", 0x06, 0x0B },
        { "89 44 24 28 FF 92 2C 01 00 00 8B 44 24 24 8B 4C 24 2C 8B 54 24 20 50 51 68 00 01 00 00 68 00 01 00 00", 0x18, 0x1D },
        { "68 00 01 00 00 8D 84 24 A0 00 00 00 68 00 01 00 00", 0x00, 0x0C },
        { "8B 88 8C 00 00 00 68 00 01 00 00 68 00 01 00 00", 0x06, 0x0B },
        { "8B CE FF 92 2C 01 00 00 8B 44 24 24 8B 4C 24 2C 8B 54 24 20 50 51 68 00 01 00 00 68 00 01 00 00", 0x16, 0x1B },
        { "68 00 01 00 00 8D 84 24 9C 00 00 00 68 00 01 00 00", 0x00, 0x0C },
    };

    // SM3 without HDR half-texel offset uses 0.5/256 and 1 + 0.5/256
    constexpr const char* SoftHalfTexel = "C7 44 24 74 00 00 00 3B C7 44 24 78 00 40 80 3F";

    // Engine.LevelInfo.SM3S_DiskRadius multiplied by 1/256
    constexpr const char* SoftDisk[] = {
        "D8 0D ? ? ? ? 8B 87 C0 07 00 00 D9 05 ? ? ? ? 6A 04 89 54 24 24 D8 C9",
        "D8 0D ? ? ? ? D9 5C 24 10 FF 92 20 01 00 00",
        "D8 0D ? ? ? ? 8B 87 C0 07 00 00 D9 05 ? ? ? ? 89 54 24 20 89 44 24 24",
    };

    constexpr int32_t StockSoftSize = 256;
    constexpr int32_t MaxSoftSize   = 2048;

    // UD3DRenderDevice
    constexpr ptrdiff_t ShadowColor    = 0x4C78;
    constexpr ptrdiff_t ShadowWidth    = 0x4CBC;
    constexpr ptrdiff_t ShadowHeight   = 0x4CC0;
    constexpr ptrdiff_t Direct3DDevice = 0x4D3C;

    SafetyHookInline shSetSize{};
    SafetyHookInline shCreate{};
    SafetyHookInline shApplyLevel{};

    int32_t pendingLevel = -1;   // while the menu's level function runs
    int32_t requested    = 0;
    int32_t softSize     = StockSoftSize;
    bool    bSoftSites   = false;
    UINT    logged       = 0;
    float   softTexel    = 1.0f / StockSoftSize;

    uintptr_t softSizeAt[std::size(SoftSizePairs) * 2]{};
    uintptr_t softDiskAt[std::size(SoftDisk)]{};
    uintptr_t softHalfTexelAt = 0;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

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

    uint32_t Bits(float value)
    {
        return std::bit_cast<uint32_t>(value);
    }

    bool FindSoftShadowSites()
    {
        for (size_t i = 0; i < std::size(SoftSizePairs); ++i)
        {
            auto pattern = hook::pattern(SoftSizePairs[i].pattern);
            if (pattern.size() != 1)
                return false;
            softSizeAt[i * 2]     = reinterpret_cast<uintptr_t>(pattern.get_first(SoftSizePairs[i].first));
            softSizeAt[i * 2 + 1] = reinterpret_cast<uintptr_t>(pattern.get_first(SoftSizePairs[i].second));
        }

        for (size_t i = 0; i < std::size(SoftDisk); ++i)
        {
            auto pattern = hook::pattern(SoftDisk[i]);
            if (pattern.size() != 1 || **pattern.get_first<const float*>(2) != 1.0f / StockSoftSize)
                return false;
            softDiskAt[i] = reinterpret_cast<uintptr_t>(pattern.get_first(0));
        }

        auto halfTexel = hook::pattern(SoftHalfTexel);
        if (halfTexel.size() != 1)
            return false;
        softHalfTexelAt = reinterpret_cast<uintptr_t>(halfTexel.get_first(0));
        return true;
    }

    bool PatchSoftShadowSize(int32_t softSize)
    {
        softTexel = 1.0f / static_cast<float>(softSize);

        bool written = true;
        for (auto at : softSizeAt)
            written = written && WriteDword(at + 1, static_cast<uint32_t>(softSize));
        for (auto at : softDiskAt)
            written = written && WriteDword(at + 2, reinterpret_cast<uintptr_t>(&softTexel));
        written = written &&
            WriteDword(softHalfTexelAt + 4, Bits(0.5f * softTexel)) &&
            WriteDword(softHalfTexelAt + 8 + 4, Bits(1.0f + 0.5f * softTexel));
        return written;
    }

    void SetSoftShadowSize(int32_t wanted)
    {
        if (wanted == softSize)
            return;

        if (!bSoftSites)
        {
            spdlog::error("ShadowResolution: unexpected bytes at the soft-shadow target's sites, left at 256");
            return;
        }

        if (!PatchSoftShadowSize(wanted))
        {
            spdlog::error("ShadowResolution: could not write the soft-shadow target's size; it may be half applied");
            return;
        }

        softSize = wanted;
        spdlog::info("ShadowResolution: Shader Model 3.0 soft-shadow target {}x{}", softSize, softSize);
    }

    void __fastcall ApplyShadowLevel(void* handler, void*, int level)
    {
        pendingLevel = level;
        shApplyLevel.thiscall<void>(handler, level > HighLevel && level <= MaxLevel ? HighLevel : level);
        pendingLevel = -1;
    }

    void __fastcall SetShadowBufferSize(uint8_t* renderDevice, void*, int width, int)
    {
        int32_t size = width;
        if (pendingLevel > HighLevel && pendingLevel <= MaxLevel && width == HighSize)
            size = LowSize << pendingLevel;
        requested = size;

        D3DCAPS9 caps{};
        auto device = Field<IDirect3DDevice9*>(renderDevice, Direct3DDevice);
        if (device && SUCCEEDED(device->GetDeviceCaps(&caps)))
            size = std::min({ size, static_cast<int32_t>(caps.MaxTextureWidth), static_cast<int32_t>(caps.MaxTextureHeight) });

        SetSoftShadowSize(std::clamp(size / 8, StockSoftSize, MaxSoftSize));
        shSetSize.thiscall<void>(renderDevice, size, size);
    }

    void __fastcall CreateShadowBuffer(uint8_t* renderDevice, void*)
    {
        shCreate.thiscall<void>(renderDevice);

        D3DSURFACE_DESC desc{};
        auto color = Field<IDirect3DTexture9*>(renderDevice, ShadowColor);
        if (!color || FAILED(color->GetLevelDesc(0, &desc)))
        {
            spdlog::error("ShadowResolution: no shadow buffer after creating it at {}x{}",
                Field<int32_t>(renderDevice, ShadowWidth), Field<int32_t>(renderDevice, ShadowHeight));
            return;
        }

        if (desc.Width != logged)
        {
            logged = desc.Width;
            spdlog::info("ShadowResolution: shadow buffer {}x{} (asked {})", desc.Width, desc.Height, requested);
        }
    }
}

FEATURE(PreInit, ShadowResolution)
{
    auto setSize    = hook::pattern("8B 44 24 04 8B 54 24 08 89 81 BC 4C 00 00 89 91 C0 4C 00 00"); // 10C7F590, thiscall(W, H)
    auto create     = hook::pattern("56 8B F1 8A 86 62 4C 00 00 84 C0 8B 86 3C 4D 00 00"); // 10C818B0, thiscall()
    auto applyLevel = hook::pattern("53 8B D9 8B 43 14 8B 48 04 85 C9 56"); // 10B607D0, thiscall(handler, level), RET 4
    if (setSize.size() != 1 || create.size() != 1 || applyLevel.size() != 1)
    {
        spdlog::error("ShadowResolution: pattern not found, not installed");
        return;
    }

    bSoftSites = FindSoftShadowSites();

    shSetSize    = safetyhook::create_inline(setSize.get_first(0), SetShadowBufferSize);
    shCreate     = safetyhook::create_inline(create.get_first(0), CreateShadowBuffer);
    shApplyLevel = safetyhook::create_inline(applyLevel.get_first(0), ApplyShadowLevel);

    if (!shSetSize || !shCreate || !shApplyLevel)
    {
        spdlog::error("ShadowResolution: a hook failed to install, none installed");
        shSetSize    = {};
        shCreate     = {};
        shApplyLevel = {};
        return;
    }

    spdlog::info("ShadowResolution: video menu levels 3-5 = 4096 / 8192 / 16384{}",
        bSoftSites ? "" : "; soft-shadow sites not as expected, target stays 256");
}

#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// SM3 shader caching is spread over seven render calls, and pausing in between left the saving screen
// up over a pause menu that took no input. The first six calls are held back and the seventh runs every
// step at once. Co-op caches over five frames and is left alone.

constexpr bool bShaderCache = true;

namespace
{
    constexpr int WaitSteps = 5;
    constexpr int HeldCalls = WaitSteps + 1;

    // UD3DRenderDevice
    constexpr ptrdiff_t CachePending = 0x4CC8;   // byte
    constexpr ptrdiff_t CacheActive  = 0x4CC9;   // byte
    constexpr ptrdiff_t CacheStep    = 0x4CCC;
    constexpr ptrdiff_t ShaderTier   = 0x4D48;   // 4 = Shader Model 3.0

    // UGameEngine. The function takes the co-op path when both are non-zero.
    constexpr ptrdiff_t Engine_CoopA4 = 0xA4;
    constexpr ptrdiff_t Engine_CoopA8 = 0xA8;

    SafetyHookInline g_cacheShaders{};
    int g_heldCalls = 0;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    bool IsCoop()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        return engine && Field<int32_t>(engine, Engine_CoopA8) && Field<int32_t>(engine, Engine_CoopA4);
    }

    void __fastcall CacheShaders_Hook(uint8_t* renderDevice, void*)
    {
        const bool stepZero = !scct::GIsEditor && Field<uint8_t>(renderDevice, CachePending) &&
            Field<uint32_t>(renderDevice, CacheStep) == 0 && Field<int32_t>(renderDevice, ShaderTier) >= 4 && !IsCoop();

        if (!stepZero)
        {
            g_heldCalls = 0;
            g_cacheShaders.thiscall<void>(renderDevice);
            return;
        }

        if (g_heldCalls < HeldCalls)
        {
            ++g_heldCalls;
            return;
        }

        g_heldCalls = 0;
        g_cacheShaders.thiscall<void>(renderDevice);

        for (int i = 0; i <= WaitSteps; ++i)
        {
            if (!Field<uint8_t>(renderDevice, CachePending) || Field<uint32_t>(renderDevice, CacheStep) == 0)
                break;

            g_cacheShaders.thiscall<void>(renderDevice);
        }

        if (!Field<uint8_t>(renderDevice, CachePending) && Field<uint8_t>(renderDevice, CacheActive))
            g_cacheShaders.thiscall<void>(renderDevice);
    }
}

FEATURE(PreInit, ShaderCache)
{
    if (!bShaderCache)
        return;

    auto cacheShaders = hook::pattern("A1 ? ? ? ? 81 EC C8 00 00 00 53 55");
    auto waitSteps    = hook::pattern("8D 0C 8D 01 00 00 00 3B C1 76 DC 39 BD D0 4C 00 00");
    if (cacheShaders.size() != 1 || waitSteps.size() != 1)
    {
        spdlog::error("ShaderCache: pattern not found, not installed");
        return;
    }

    auto cache = reinterpret_cast<uintptr_t>(cacheShaders.get_first(0));
    g_cacheShaders = safetyhook::create_inline(reinterpret_cast<void*>(cache), reinterpret_cast<void*>(CacheShaders_Hook));
    spdlog::info("ShaderCache: hook at {:08X} {}", cache, g_cacheShaders ? "installed" : "FAILED");
}

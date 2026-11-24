#include "stdafx.h"
#include "feature.hpp"

#include <d3d9.h>

// With HDR, the scene's alpha is each pixel's glow strength for the bloom. Glass writes color only, so glass in
// front of something glowing kept that glow and bloomed with the glass color. The glass base pass now also fades
// the glow under it by its own coverage.

constexpr bool bHdrGlassGlow = true;

namespace
{
    // FD3DRenderInterface
    constexpr ptrdiff_t RenderDevice = 0x1A4;

    // UD3DRenderDevice
    constexpr ptrdiff_t HdrScene    = 0x4BF0;   // the A16B16G16R16F scene texture, set only on the HDR path
    constexpr ptrdiff_t StateDirty  = 0x4D6C;   // head of the render-state cache's dirty list
    constexpr ptrdiff_t StateCache  = 0x4D78;   // {value, next} per engine state index

    // Engine state indices
    constexpr int ColorWriteEnable         = 2;
    constexpr int SeparateAlphaBlendEnable = 15;
    constexpr int SrcBlendAlpha            = 16;
    constexpr int DestBlendAlpha           = 17;

    using BasePassFn = void(__cdecl*)(uint8_t* renderInterface, void* mesh, void* params);
    BasePassFn g_basePass = nullptr;

    struct CachedState
    {
        DWORD         value;
        CachedState*  next;
    };

    CachedState& State(uint8_t* renderDevice, int index)
    {
        return *reinterpret_cast<CachedState*>(renderDevice + StateCache + index * sizeof(CachedState));
    }

    void SetState(uint8_t* renderDevice, int index, DWORD value)
    {
        CachedState& state = State(renderDevice, index);
        state.value = value;
        if (!state.next)
        {
            auto& dirty = *reinterpret_cast<CachedState**>(renderDevice + StateDirty);
            state.next = dirty;
            dirty = &state;
        }
    }

    void __cdecl BasePass_Hook(uint8_t* renderInterface, void* mesh, void* params)
    {
        uint8_t* renderDevice = *reinterpret_cast<uint8_t**>(renderInterface + RenderDevice);
        if (!*reinterpret_cast<void**>(renderDevice + HdrScene))
        {
            g_basePass(renderInterface, mesh, params);
            return;
        }

        const DWORD colorWrite = State(renderDevice, ColorWriteEnable).value;
        const DWORD srcAlpha   = State(renderDevice, SrcBlendAlpha).value;
        const DWORD destAlpha  = State(renderDevice, DestBlendAlpha).value;

        SetState(renderDevice, ColorWriteEnable, 0xF);
        SetState(renderDevice, SeparateAlphaBlendEnable, TRUE);
        SetState(renderDevice, SrcBlendAlpha, D3DBLEND_ZERO);
        SetState(renderDevice, DestBlendAlpha, D3DBLEND_INVSRCALPHA);

        g_basePass(renderInterface, mesh, params);

        SetState(renderDevice, SeparateAlphaBlendEnable, FALSE);
        SetState(renderDevice, SrcBlendAlpha, srcAlpha);
        SetState(renderDevice, DestBlendAlpha, destAlpha);
        SetState(renderDevice, ColorWriteEnable, colorWrite);
    }

    bool BytesAre(const uint8_t* at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), at);
    }
}

FEATURE(PreInit, HdrGlassGlow)
{
    if (!bHdrGlassGlow)
        return;

    // The SM3.0 HDR glass body's call to the base pass, the SM2.0/3.0 body has the same bytes but pushes EDI
    auto basePass = hook::pattern("51 55 C6 84 24 88 00 00 00 01 C6 84 24 89 00 00 00 01 89 94 24 90 00 00 00 C6 84 24 94 00 00 00 01 E8 ? ? ? ? 8B 94 24 04 01 00 00 8B 42 4C");
    if (basePass.size() != 1)
    {
        spdlog::error("HdrGlassGlow: pattern not found, not installed");
        return;
    }

    uint8_t* call = basePass.get_first<uint8_t>(33);
    auto target = reinterpret_cast<uint8_t*>(injector::GetBranchDestination(call).as_int());
    if (!BytesAre(target, { 0x8B, 0x4C, 0x24, 0x08, 0x8B, 0x41, 0x04, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00 }))
    {
        spdlog::error("HdrGlassGlow: the call is not the base pass, not installed");
        return;
    }

    g_basePass = reinterpret_cast<BasePassFn>(target);
    injector::MakeCALL(call, reinterpret_cast<void*>(&BasePass_Hook), true);

    spdlog::info("HdrGlassGlow: glass fades the HDR glow under it");
}

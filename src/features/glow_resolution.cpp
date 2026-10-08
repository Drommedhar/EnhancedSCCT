#include "stdafx.h"
#include "feature.hpp"

#include <d3d9.h>

// The glow pass uses four downsampled levels and sums them back over the screen.
// At high resolutions, the stock 256 -> 128 -> 64 -> 32 chain becomes visibly blocky,
// so the chain starts at the power of two at or above 0.4x the screen width, with a
// minimum of 256 and a maximum of 2048. Each level preserves the stock screen-space
// blur radius and softness by adding same-size passes to compensate for the larger
// chain.

constexpr bool bGlowResolution = true;

namespace
{
    constexpr UINT StockSize = 256;
    constexpr UINT MaxSize   = 2048;
    constexpr float StockWidthRatio = 256.0f / 640.0f;
    constexpr int Levels = 4;

    // Stock weights of the 256 / 128 / 64 / 32 levels in the sum
    constexpr float Weights[Levels][4] =
    {
        { 0.10f, 0.10f, 0.10f, 0.10f },
        { 0.40f, 0.40f, 0.40f, 0.40f },
        { 0.35f, 0.35f, 0.35f, 0.35f },
        { 0.15f, 0.15f, 0.15f, 0.15f },
    };

    // FD3DRenderInterface
    constexpr ptrdiff_t RenderDevice = 0x1A4;
    constexpr ptrdiff_t ViewportX    = 0x1C0;   // as last set, x y w h
    constexpr ptrdiff_t ViewportY    = 0x1C4;
    constexpr ptrdiff_t ViewportW    = 0x1C8;
    constexpr ptrdiff_t ViewportH    = 0x1CC;

    // UD3DRenderDevice
    constexpr ptrdiff_t GlowWidth      = 0x4B9C;   // GlowTexture is the scene size, its viewport part is the glow
    constexpr ptrdiff_t GlowHeight     = 0x4BA0;
    constexpr ptrdiff_t GlowTexture    = 0x4BA4;
    constexpr ptrdiff_t Direct3DDevice = 0x4D3C;
    constexpr ptrdiff_t AverageShader  = 0x7298;   // ps_1_1, the mean of four taps
    constexpr ptrdiff_t SumShader      = 0x7334;   // ps_1_1, four levels weighted by c0..c3

    using CompositeFn = void(__fastcall*)(uint8_t* renderInterface, void*);
    CompositeFn   g_composite = nullptr;
    SafetyHookMid g_releaseTargets{};

    // Level 0 at the chain size; each smaller level has a second texture to blur back and forth
    IDirect3DTexture9*    g_level0 = nullptr;
    IDirect3DTexture9*    g_ping[Levels - 1] = {};
    IDirect3DTexture9*    g_pong[Levels - 1] = {};
    IDirect3DStateBlock9* g_stateBlock = nullptr;
    UINT g_size = 0;
    UINT g_maxSize = 0;
    UINT g_loggedSize = 0;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template <typename T>
    void Drop(T*& object)
    {
        if (object)
            object->Release();
        object = nullptr;
    }

    void ReleaseAll()
    {
        Drop(g_level0);
        for (auto& texture : g_ping) Drop(texture);
        for (auto& texture : g_pong) Drop(texture);
        Drop(g_stateBlock);
        g_size = 0;
    }

    UINT ChainSize(IDirect3DDevice9* device, int width)
    {
        if (g_maxSize == 0)
        {
            D3DCAPS9 caps{};
            g_maxSize = SUCCEEDED(device->GetDeviceCaps(&caps)) ? std::min<UINT>({ MaxSize, caps.MaxTextureWidth, caps.MaxTextureHeight }) : StockSize;
        }

        UINT size = StockSize;
        while (size < width * StockWidthRatio && size * 2 <= g_maxSize)
            size *= 2;
        return size;
    }

    bool CreateTarget(IDirect3DDevice9* device, UINT size, IDirect3DTexture9*& texture)
    {
        return SUCCEEDED(device->CreateTexture(size, size, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &texture, nullptr));
    }

    bool EnsureResources(IDirect3DDevice9* device, UINT size)
    {
        if (g_size == size)
            return true;

        ReleaseAll();
        bool ok = CreateTarget(device, size, g_level0);
        for (int i = 0; ok && i < Levels - 1; i++)
            ok = CreateTarget(device, size >> (i + 1), g_ping[i]) && CreateTarget(device, size >> (i + 1), g_pong[i]);
        ok = ok && SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &g_stateBlock));
        if (!ok)
        {
            ReleaseAll();
            return false;
        }

        g_size = size;
        if (g_loggedSize != size)
        {
            spdlog::info("GlowResolution: glow chain {} -> {} (stock 256 -> 32)", size, size >> (Levels - 1));
            g_loggedSize = size;
        }
        return true;
    }

    void SetInvariantState(IDirect3DDevice9* device)
    {
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0000000F);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, 0);

        for (DWORD s = 0; s < 4; s++)
        {
            device->SetRenderState(static_cast<D3DRENDERSTATETYPE>(D3DRS_WRAP0 + s), 0);
            device->SetSamplerState(s, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            device->SetSamplerState(s, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            device->SetSamplerState(s, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetSamplerState(s, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(s, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetSamplerState(s, D3DSAMP_SRGBTEXTURE, 0);
        }

        device->SetVertexShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX4);
    }

    struct Vertex
    {
        float x, y, z, rhw;
        float uv[4][2];
    };

    // Pre-transformed quad over a pixel rectangle; pixel centers sample the matching point of the uv rectangle,
    // each texture coordinate set moved by its tap offset
    void DrawQuad(IDirect3DDevice9* device, float x, float y, float w, float h,
        float u0, float v0, float u1, float v1, const float (&taps)[4][2])
    {
        const float corner[4][4] =
        {
            { x - 0.5f,     y - 0.5f,     u0, v0 },
            { x + w - 0.5f, y - 0.5f,     u1, v0 },
            { x - 0.5f,     y + h - 0.5f, u0, v1 },
            { x + w - 0.5f, y + h - 0.5f, u1, v1 },
        };

        Vertex quad[4]{};
        for (int c = 0; c < 4; c++)
        {
            quad[c] = { corner[c][0], corner[c][1], 0.0f, 1.0f };
            for (int t = 0; t < 4; t++)
            {
                quad[c].uv[t][0] = corner[c][2] + taps[t][0];
                quad[c].uv[t][1] = corner[c][3] + taps[t][1];
            }
        }
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
    }

    // The mean of four diagonal taps dx, dy apart from each pixel's point in the source
    void Average(IDirect3DDevice9* device, IDirect3DTexture9* target, UINT size, IDirect3DTexture9* source,
        float u0, float v0, float u1, float v1, float dx, float dy)
    {
        IDirect3DSurface9* surface = nullptr;
        if (FAILED(target->GetSurfaceLevel(0, &surface)))
            return;
        device->SetRenderTarget(0, surface);
        surface->Release();

        for (DWORD s = 0; s < 4; s++)
            device->SetTexture(s, source);

        const float taps[4][2] = { { -dx, -dy }, { dx, -dy }, { -dx, dy }, { dx, dy } };
        DrawQuad(device, 0.0f, 0.0f, static_cast<float>(size), static_cast<float>(size), u0, v0, u1, v1, taps);
    }

    // Preserve the stock screen-space blur radius when the chain is larger than stock.
    // The downsample provides the initial blur, same-size passes increase the radius to
    // match the stock level at the larger texture size.
    bool Run(uint8_t* renderInterface)
    {
        uint8_t* renderDevice = Field<uint8_t*>(renderInterface, RenderDevice);
        auto device = Field<IDirect3DDevice9*>(renderDevice, Direct3DDevice);
        auto glow = Field<IDirect3DTexture9*>(renderDevice, GlowTexture);
        auto average = Field<IDirect3DPixelShader9*>(renderDevice, AverageShader);
        auto sum = Field<IDirect3DPixelShader9*>(renderDevice, SumShader);
        const int glowWidth = Field<int>(renderDevice, GlowWidth);
        const int glowHeight = Field<int>(renderDevice, GlowHeight);
        const int x = Field<int>(renderInterface, ViewportX);
        const int y = Field<int>(renderInterface, ViewportY);
        const int w = Field<int>(renderInterface, ViewportW);
        const int h = Field<int>(renderInterface, ViewportH);

        if (!device || !glow || !average || !sum || glowWidth <= 0 || glowHeight <= 0 || w <= 0 || h <= 0)
            return false;

        const UINT size = ChainSize(device, w);
        if (size <= StockSize || device->TestCooperativeLevel() != D3D_OK || !EnsureResources(device, size))
            return false;

        IDirect3DSurface9* savedTarget = nullptr;
        IDirect3DSurface9* savedDepth = nullptr;
        if (FAILED(device->GetRenderTarget(0, &savedTarget)) || !savedTarget)
            return false;
        device->GetDepthStencilSurface(&savedDepth);
        g_stateBlock->Capture();

        device->SetDepthStencilSurface(nullptr);
        SetInvariantState(device);
        device->SetPixelShader(average);

        Average(device, g_level0, size, glow,
            static_cast<float>(x) / glowWidth, static_cast<float>(y) / glowHeight,
            static_cast<float>(x + w) / glowWidth, static_cast<float>(y + h) / glowHeight,
            1.0f / glowWidth, 1.0f / glowHeight);

        IDirect3DTexture9* levels[Levels] = { g_level0 };
        const UINT scale = size / StockSize;
        for (int i = 1; i < Levels; i++)
        {
            const UINT above = size >> (i - 1);
            const UINT level = size >> i;
            IDirect3DTexture9* current = g_ping[i - 1];
            IDirect3DTexture9* spare = g_pong[i - 1];

            Average(device, current, level, levels[i - 1], 0.0f, 0.0f, 1.0f, 1.0f, 1.0f / above, 1.0f / above);
            for (UINT d = 1; d < scale; d *= 2)
            {
                const float step = static_cast<float>(d) / level;
                Average(device, spare, level, current, 0.0f, 0.0f, 1.0f, 1.0f, step, step);
                std::swap(current, spare);
            }
            levels[i] = current;
        }

        device->SetRenderTarget(0, savedTarget);
        device->SetPixelShader(sum);
        device->SetPixelShaderConstantF(0, &Weights[0][0], Levels);
        for (DWORD s = 0; s < Levels; s++)
            device->SetTexture(s, levels[s]);
        const float none[4][2] = {};
        DrawQuad(device, static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h),
            0.0f, 0.0f, 1.0f, 1.0f, none);

        // Render target first, since it resets the viewport, then the game's remaining state
        device->SetRenderTarget(0, savedTarget);
        device->SetDepthStencilSurface(savedDepth);
        g_stateBlock->Apply();
        Drop(savedTarget);
        Drop(savedDepth);
        return true;
    }

    // In place of the glow pass's call to thiscall(FD3DRenderInterface*), which sums the chain into the current
    // render target and viewport
    void __fastcall Composite_Hook(uint8_t* renderInterface, void* edx)
    {
        if (!Run(renderInterface))
            g_composite(renderInterface, edx);
    }

    // The device is reset or released after its render targets, ours go with them
    void ReleaseTargets_Hook(SafetyHookContext&)
    {
        ReleaseAll();
    }
}

bool EditorLaunchRequested();

FEATURE(PreInit, GlowResolution)
{
    if (!bGlowResolution)
        return;

    if (EditorLaunchRequested())
    {
        spdlog::info("GlowResolution: off under the editor");
        return;
    }

    // The glow pass (FD3DRenderInterface slot 124) and the chain sum it calls. The sum has other callers whose
    // chains and targets differ, so only this call is redirected.
    auto glowPass = hook::pattern("8B CE E8 ? ? ? ? 8B B6 A4 01 00 00 8B 8E 1C 4E 00 00 85 C9");
    auto composite = hook::pattern("83 EC 50 8B 81 A4 01 00 00 8B 90 A8 4B 00 00 89 14 24 8B 90 AC 4B 00 00");
    auto releaseTargets = hook::pattern("8B 86 A4 4B 00 00 3B C7 89 BE 94 4C 00 00 74 0C");
    if (glowPass.size() != 1 || composite.size() != 1 || releaseTargets.size() != 1)
    {
        spdlog::error("GlowResolution: pattern not found, not installed");
        return;
    }

    uint8_t* call = glowPass.get_first<uint8_t>(2);
    if (call + 5 + *reinterpret_cast<int32_t*>(call + 1) != composite.get_first<uint8_t>())
    {
        spdlog::error("GlowResolution: the glow pass does not call the chain sum, not installed");
        return;
    }

    g_releaseTargets = safetyhook::create_mid(releaseTargets.get_first(0), ReleaseTargets_Hook);
    if (!g_releaseTargets)
    {
        spdlog::error("GlowResolution: hook failed to install");
        return;
    }
    g_composite = reinterpret_cast<CompositeFn>(composite.get_first(0));
    injector::MakeCALL(call, reinterpret_cast<void*>(&Composite_Hook), true);

    spdlog::info("GlowResolution: the glow chain follows the screen width");
}

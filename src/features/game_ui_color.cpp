#include "stdafx.h"
#include "config.hpp"
#include "display_mode.hpp"
#include "game_ui_color.hpp"
#include <d3d9.h>
#include <wrl/client.h>

namespace GameUI
{
    namespace
    {
        using Microsoft::WRL::ComPtr;
        Config::Value lift("Graphics", "BorderlessBrightness", 50);
        Config::Value contrast("Graphics", "BorderlessContrast", 50);
        ComPtr<IDirect3DPixelShader9> shader;
        bool reported = false;

        // ps_2_0. c0.x is contrast, c0.y is the offset around mid-gray plus brightness.
        constexpr DWORD correction[] = {
            0xffff0200,
            0x0200001f, 0x80000000, 0xb0030000,              // dcl t0.xy
            0x0200001f, 0x90000000, 0xa00f0800,              // dcl_2d s0
            0x03000042, 0x800f0000, 0xb0e40000, 0xa0e40800,  // texld r0, t0, s0
            0x04000004, 0x80070000, 0x80e40000, 0xa0000000, 0xa0550000, // mad r0.rgb, r0, c0.x, c0.y
            0x02000001, 0x800f0800, 0x80e40000,              // mov oC0, r0
            0x0000ffff
        };

        bool Draw(IDirect3DDevice9* device, IDirect3DTexture9* image, float gain, float offset)
        {
            D3DSURFACE_DESC desc{};
            if (FAILED(image->GetLevelDesc(0, &desc))) return false;
            const float right = desc.Width - .5f, bottom = desc.Height - .5f;
            struct Vertex { float x, y, z, rhw, u, v; };
            const Vertex quad[] = {
                {-.5f, -.5f, 0, 1, 0, 0}, {right, -.5f, 0, 1, 1, 0},
                {-.5f, bottom, 0, 1, 0, 1}, {right, bottom, 0, 1, 1, 1}
            };
            for (auto state : {D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_ALPHATESTENABLE,
                D3DRS_STENCILENABLE, D3DRS_SCISSORTESTENABLE, D3DRS_FOGENABLE, D3DRS_LIGHTING,
                D3DRS_CLIPPLANEENABLE, D3DRS_SRGBWRITEENABLE, D3DRS_WRAP0})
                device->SetRenderState(state, 0);
            device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
            device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            const float factors[] = {gain, offset, 0, 0};
            return SUCCEEDED(device->SetVertexShader(nullptr)) &&
                SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1)) &&
                SUCCEEDED(device->SetTexture(0, image)) &&
                SUCCEEDED(device->SetPixelShader(shader.Get())) &&
                SUCCEEDED(device->SetPixelShaderConstantF(0, factors, 1)) &&
                SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex)));
        }

        bool Apply(IDirect3DDevice9* device, IDirect3DTexture9* image, IDirect3DSurface9* back, float gain, float offset)
        {
            if (!shader && FAILED(device->CreatePixelShader(correction, &shader))) return false;
            ComPtr<IDirect3DStateBlock9> saved;
            ComPtr<IDirect3DSurface9> target, depth;
            if (FAILED(device->GetRenderTarget(0, &target)) ||
                FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved))) return false;
            auto result = device->GetDepthStencilSurface(&depth);
            if (FAILED(result) && result != D3DERR_NOTFOUND) return false;
            if (FAILED(device->BeginScene())) return false;
            bool drawn = SUCCEEDED(device->SetDepthStencilSurface(nullptr)) &&
                SUCCEEDED(device->SetRenderTarget(0, back)) && Draw(device, image, gain, offset);
            device->EndScene();
            device->SetRenderTarget(0, target.Get());
            device->SetDepthStencilSurface(depth.Get());
            saved->Apply();
            return drawn;
        }
    }

    int WorldColor(bool brightness)
    {
        return std::clamp(int(brightness ? lift : contrast), 0, 100);
    }

    bool SetWorldColor(bool brightness, int value)
    {
        auto& setting = brightness ? lift : contrast;
        auto previous = std::exchange(setting.value, float(value));
        if (Config::Write(setting)) return true;
        setting.value = previous;
        return false;
    }

    void ReleaseWorldColor()
    {
        shader.Reset();
        reported = false;
    }

    bool DrawWorldColor(IDirect3DDevice9* device, IDirect3DTexture9* image, IDirect3DSurface9* back)
    {
        if (DisplayMode_Current() != 1) return false;
        int b = WorldColor(true), c = WorldColor(false);
        if (b == 50 && c == 50) return false;
        float gain = c * .02f;
        bool ok = Apply(device, image, back, gain, (b - 50) * .01f + .5f * (1 - gain));
        if (!ok && !reported) spdlog::warn("GameUI: borderless world correction failed, displaying unadjusted scene");
        reported = !ok;
        return ok;
    }
}

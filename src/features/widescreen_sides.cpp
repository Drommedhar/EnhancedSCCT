#include "stdafx.h"
#include "feature.hpp"
#include "widescreen_sides.hpp"

#include <d3d9.h>
#include <fstream>

// A 4:3 menu, credits or training movie on a screen wider than 4:3 is drawn unstretched at full height in the
// middle of an 854x480 area, and a still image of its sides is blended over the rest, fading into the picture's edges the way the
// PS3 widened its menu video. The sides of these videos never move, so the original file plays untouched.
// The training movies' key prompt panel comes and goes with a divider line that runs into the sides, so their
// sides image follows the line in each decoded frame.

constexpr bool bWidescreenSides = true;

namespace
{
    constexpr float PictureW = 640.0f, PictureH = 480.0f, CompositeW = 854.0f;
    constexpr float PadLeft  = 107.0f;   // (854 - 640) / 2, the right pad is the same

    // The left image is composite columns 0-131 (the side and its fade), the right one 731-853, both 512 tall
    // with the picture's rows at the top, like the stock video_back_left/right pair they continue
    constexpr UINT  TextureH = 512;
    constexpr UINT  LeftW = 132, RightW = 123;
    constexpr float RightX = 731.0f;

    constexpr ptrdiff_t RenDev_Direct3D = 0x4D3C;

    // FUN_10C86280's locals while it copies the frame and works out where to draw it
    constexpr ptrdiff_t Copy_Pitch    = 0x28;
    constexpr ptrdiff_t Copy_Bits     = 0x2C;
    constexpr ptrdiff_t Draw_InsetY   = 0x10;
    constexpr ptrdiff_t Draw_ScreenW  = 0x14;
    constexpr ptrdiff_t Draw_ScreenH  = 0x18;
    constexpr ptrdiff_t Draw_InsetX   = 0x1C;

    // Picture row the divider is drawn on, and the rows just clear of it, sampled inside both fades
    constexpr int DividerTop = 277, DividerBottom = 279, ClearAbove = 272, ClearBelow = 284;
    constexpr int DividerContrast = 32;

    struct Bink { uint32_t width, height, frames, frameNum; };

    enum class Kind { None, Menu, Coop, Training };

    struct Side
    {
        const char*        left;
        const char*        right;
        IDirect3DTexture9* textures[2] = {};
        bool               failed      = false;
    };

    Side g_menu{ "..\\Data\\Magma\\DataPC\\Textures\\video_back_left_widescreen.tga",
                 "..\\Data\\Magma\\DataPC\\Textures\\video_back_right_widescreen.tga" };
    Side g_coop{ "..\\Data\\Magma\\DataPC\\Textures\\video_back_left_widescreen_coop.tga",
                 "..\\Data\\Magma\\DataPC\\Textures\\video_back_right_widescreen_coop.tga" };
    Side g_training{ "..\\Data\\Magma\\DataPC\\Textures\\video_back_left_widescreen_training.tga",
                     "..\\Data\\Magma\\DataPC\\Textures\\video_back_right_widescreen_training.tga" };
    Side g_trainingNoPrompts{ "..\\Data\\Magma\\DataPC\\Textures\\video_back_left_widescreen_training_noprompts.tga",
                              "..\\Data\\Magma\\DataPC\\Textures\\video_back_right_widescreen_training_noprompts.tga" };

    const Bink* g_bink    = nullptr;
    Kind        g_kind    = Kind::None;
    bool        g_divider = true;
    bool        g_logged  = false;

    struct Pending
    {
        Side* side = nullptr;
        float screenW = 0, left = 0, top = 0, scale = 0;
    } g_draw;

    SafetyHookMid g_copied{};
    SafetyHookMid g_insets{};
    SafetyHookMid g_overlay{};

    IDirect3DTexture9* Load(IDirect3DDevice9* device, const char* path, UINT width)
    {
        std::ifstream file(path, std::ios::binary);
        uint8_t header[18]{};
        if (!file.read(reinterpret_cast<char*>(header), sizeof(header)))
            return nullptr;

        UINT w = header[12] | (header[13] << 8);
        UINT h = header[14] | (header[15] << 8);
        if (header[2] != 2 || header[16] != 32 || !(header[17] & 0x20) || w != width || h != TextureH)
            return nullptr;

        std::vector<uint8_t> pixels(size_t(width) * TextureH * 4);
        file.seekg(sizeof(header) + header[0]);
        if (!file.read(reinterpret_cast<char*>(pixels.data()), pixels.size()))
            return nullptr;

        IDirect3DTexture9* texture = nullptr;
        D3DLOCKED_RECT locked{};
        if (FAILED(device->CreateTexture(width, TextureH, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture, nullptr)))
            return nullptr;
        if (FAILED(texture->LockRect(0, &locked, nullptr, 0)))
        {
            texture->Release();
            return nullptr;
        }
        for (UINT y = 0; y < TextureH; ++y)
            memcpy(static_cast<uint8_t*>(locked.pBits) + y * locked.Pitch, &pixels[size_t(y) * width * 4], width * 4);
        texture->UnlockRect(0);
        return texture;
    }

    void Release(Side& side)
    {
        for (auto& texture : side.textures)
        {
            if (texture)
                texture->Release();
            texture = nullptr;
        }
    }

    bool Textures(IDirect3DDevice9* device, Side& side)
    {
        if (side.textures[0])
        {
            IDirect3DDevice9* owner = nullptr;
            side.textures[0]->GetDevice(&owner);
            if (owner)
                owner->Release();
            if (owner == device)
                return true;

            Release(side);
            side.failed = false;
        }

        if (side.failed)
            return false;
        side.textures[0] = Load(device, side.left, LeftW);
        side.textures[1] = Load(device, side.right, RightW);
        if (!side.textures[0] || !side.textures[1])
        {
            Release(side);
            side.failed = true;
            spdlog::error("WidescreenSides: {} or {} is missing or not a {}x{} / {}x{} 32-bit top-down TGA, the movie stays stretched",
                side.left, side.right, LeftW, TextureH, RightW, TextureH);
            return false;
        }
        return true;
    }

    bool DividerShown(const uint8_t* bits, int32_t pitch)
    {
        auto rowMean = [&](int row)
        {
            int sum = 0, count = 0;
            auto line = bits + row * pitch;
            for (int x : { 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 626, 627, 628, 629, 630, 631 })
            {
                sum += line[x * 4] + line[x * 4 + 1] + line[x * 4 + 2];
                count += 3;
            }
            return sum / count;
        };

        int line = 0;
        for (int row = DividerTop; row <= DividerBottom; ++row)
            line = (std::max)(line, rowMean(row));
        return line - (std::max)(rowMean(ClearAbove), rowMean(ClearBelow)) > DividerContrast;
    }

    // The frame has just been copied into the locked movie texture
    void Copied(SafetyHookContext& ctx)
    {
        if (!g_bink || g_kind != Kind::Training || ctx.esi != reinterpret_cast<uintptr_t>(g_bink))
            return;

        auto bits = *reinterpret_cast<const uint8_t**>(ctx.esp + Copy_Bits);
        if (!bits)
            return;

        bool divider = DividerShown(bits, *reinterpret_cast<int32_t*>(ctx.esp + Copy_Pitch));
        if (divider != g_divider)
        {
            g_divider = divider;
            spdlog::info("WidescreenSides: key prompt divider {} at frame {}", divider ? "on" : "off", g_bink->frameNum);
        }
    }

    // The draw has worked out its insets: a 640x480 movie gets none and fills the screen
    void Insets(SafetyHookContext& ctx)
    {
        g_draw.side = nullptr;
        auto bink = reinterpret_cast<const Bink*>(ctx.esi);
        if (!g_bink || bink != g_bink || bink->width != PictureW || bink->height != PictureH)
            return;

        auto screenW = *reinterpret_cast<float*>(ctx.esp + Draw_ScreenW);
        auto screenH = *reinterpret_cast<float*>(ctx.esp + Draw_ScreenH);
        auto device  = *reinterpret_cast<IDirect3DDevice9**>(ctx.edi + RenDev_Direct3D);
        if (!device || screenW * 3.0f <= screenH * 4.0f)
            return;

        auto& side = g_kind == Kind::Coop ? g_coop : g_kind == Kind::Training ? (g_divider ? g_training : g_trainingNoPrompts) : g_menu;
        if (!Textures(device, side))
            return;

        // Full height at every aspect: narrower than 16:9 the sides' outer columns fall off the screen
        float scale = screenH / PictureH;
        float left  = (screenW - CompositeW * scale) * 0.5f;
        float top   = (screenH - PictureH * scale) * 0.5f;
        *reinterpret_cast<float*>(ctx.esp + Draw_InsetX) = left + PadLeft * scale;
        *reinterpret_cast<float*>(ctx.esp + Draw_InsetY) = top;
        g_draw = { &side, screenW, left, top, scale };

        if (!g_logged)
        {
            D3DVIEWPORT9 vp{};
            device->GetViewport(&vp);
            spdlog::info("WidescreenSides: {}x{} screen, viewport {}x{} at {},{}, picture {:.1f} px from the left",
                screenW, screenH, vp.Width, vp.Height, vp.X, vp.Y, left + PadLeft * scale);
            g_logged = true;
        }
    }

    // The engine has drawn the movie; the sides go over it
    void Overlay(SafetyHookContext& ctx)
    {
        auto side   = std::exchange(g_draw.side, nullptr);
        auto device = *reinterpret_cast<IDirect3DDevice9**>(ctx.edi + RenDev_Direct3D);
        IDirect3DStateBlock9* saved = nullptr;
        if (!side || !device || FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved)))
            return;

        // The engine's draw maps its rectangle through the viewport, so the sides do too
        D3DVIEWPORT9 vp{};
        device->GetViewport(&vp);
        float toVp = vp.Width / g_draw.screenW;
        auto x = [&](float composite) { return vp.X + (g_draw.left + composite * g_draw.scale) * toVp - 0.5f; };
        float y0 = vp.Y + g_draw.top * toVp - 0.5f;
        float y1 = vp.Y + (g_draw.top + PictureH * g_draw.scale) * toVp - 0.5f;
        float v1 = PictureH / TextureH;

        struct Vertex { float x, y, z, rhw, u, v; };
        auto quad = [&](float from, float to, Vertex (&out)[4])
        {
            out[0] = { x(from), y0, 0.0f, 1.0f, 0.0f, 0.0f };
            out[1] = { x(to),   y0, 0.0f, 1.0f, 1.0f, 0.0f };
            out[2] = { x(from), y1, 0.0f, 1.0f, 0.0f, v1   };
            out[3] = { x(to),   y1, 0.0f, 1.0f, 1.0f, v1   };
        };
        Vertex left[4], right[4];
        quad(0.0f, float(LeftW), left);
        quad(RightX, RightX + RightW, right);

        device->SetVertexShader(nullptr);
        device->SetPixelShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
        device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
        device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
        device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0000000F);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);

        device->SetTexture(0, side->textures[0]);
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, left, sizeof(Vertex));
        device->SetTexture(0, side->textures[1]);
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, right, sizeof(Vertex));

        saved->Apply();
        saved->Release();
    }
}

void WidescreenSides_Opened(const char* name, void* bink)
{
    g_bink    = nullptr;
    g_kind    = Kind::None;
    g_divider = true;
    g_logged  = false;
    if (!bWidescreenSides || !name || !bink)
        return;

    std::string_view path(name);
    auto slash = path.find_last_of("\\/");
    auto file  = slash == std::string_view::npos ? path : path.substr(slash + 1);
    auto starts = [&](std::string_view prefix)
        { return file.size() > prefix.size() && _strnicmp(file.data(), prefix.data(), prefix.size()) == 0; };

    // back_menu_PC is a prefix of back_menu_PC_Coop
    Kind kind = starts("back_menu_PC_Coop") ? Kind::Coop : starts("back_menu_PC") || starts("credits") ? Kind::Menu :
                starts("training_") ? Kind::Training : Kind::None;
    if (kind == Kind::None)
        return;

    g_bink = static_cast<const Bink*>(bink);
    g_kind = kind;
    spdlog::info("WidescreenSides: {} gets the {} sides", name,
        kind == Kind::Coop ? "Coop" : kind == Kind::Training ? "Training" : "Menu");
}

FEATURE(PreInit, WidescreenSides)
{
    if (!bWidescreenSides)
        return;

    auto copied  = hook::pattern("75 CC 8B 44 24 14 8B 08 50 FF 51 38 8B 44 24 14 8B 10 50 FF 52 08");
    auto insets  = hook::pattern("8B 87 3C 4D 00 00 DD D8 8B 10 6A 00 6A 00 6A 00 6A 01 6A 00 6A 00");
    auto overlay = hook::pattern("6A 2E 8B C8 E8 ? ? ? ? 8B 4E 0C 3B 4E 08 8B 8C 24 90 00 00 00");
    if (copied.size() != 1 || insets.size() != 1 || overlay.size() != 1)
    {
        spdlog::error("WidescreenSides: copied {} / insets {} / overlay {} pattern not found, not installed",
            copied.size(), insets.size(), overlay.size());
        return;
    }

    g_copied  = safetyhook::create_mid(copied.get_first(2), Copied);
    g_insets  = safetyhook::create_mid(insets.get_first(8), Insets);
    g_overlay = safetyhook::create_mid(overlay.get_first(9), Overlay);
    if (!g_copied || !g_insets || !g_overlay)
    {
        g_copied  = {};
        g_insets  = {};
        g_overlay = {};
        spdlog::error("WidescreenSides: hook failed to install");
        return;
    }
    spdlog::info("WidescreenSides: installed");
}

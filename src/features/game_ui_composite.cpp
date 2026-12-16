#include "stdafx.h"
#include "game_ui_composite.hpp"
#include "display_mode.hpp"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_protocol.h"
#include <d3d9.h>
#include <windowsx.h>
#include <wrl/client.h>

namespace GameUI
{
    namespace
    {
        using Microsoft::WRL::ComPtr;
        HANDLE map = nullptr;
        ee_ui_composite* header = nullptr;
        std::wstring opened;
        size_t viewBytes = 0;
        ULONGLONG retry = 0;
        ComPtr<IDirect3DTexture9> staging, image;
        uint32_t uploaded = 0, imageWidth = 0, imageHeight = 0;
        bool reported = false;

        void Unmap()
        {
            if (header) UnmapViewOfFile(header);
            if (map) CloseHandle(map);
            header = nullptr;
            map = nullptr;
            viewBytes = 0;
            uploaded = 0;
        }

        // The header and as many rows as the back buffer needs; the presenter commits the rows as it writes them.
        ee_ui_composite* View(const std::wstring& name, UINT width, UINT height)
        {
            size_t need = sizeof(ee_ui_composite) + size_t(width) * height * 4;
            if (header && opened == name && viewBytes >= need) return header;
            if (GetTickCount64() < retry || uint64_t(width) * height > EE_UI_COMPOSITE_MAX_PIXELS) return nullptr;
            Unmap();
            map = OpenFileMappingW(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name.c_str());
            if (map) header = static_cast<ee_ui_composite*>(MapViewOfFile(map, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0, need));
            if (!header || header->magic != EE_UI_COMPOSITE_MAGIC)
            {
                Unmap();
                retry = GetTickCount64() + 1000;
                return nullptr;
            }
            opened = name;
            viewBytes = need;
            return header;
        }

        LONG Read(const uint32_t& word)
        {
            return InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(const_cast<uint32_t*>(&word)), 0, 0);
        }

        // Copies the latest untorn frame into the texture; keeps the previous one while the presenter writes.
        bool Upload(IDirect3DDevice9* device, const ee_ui_composite& frame)
        {
            auto end = Read(frame.end);
            if (uint32_t(end) == uploaded && image) return true;
            if (Read(frame.begin) != end) return image != nullptr;
            UINT width = frame.width, height = frame.height, stride = frame.stride;
            if (!width || !height || stride < width * 4 || sizeof(ee_ui_composite) + size_t(stride) * height > viewBytes)
                return false;
            if (!image || imageWidth != width || imageHeight != height)
            {
                image.Reset();
                staging.Reset();
                if (FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &staging, nullptr)) ||
                    FAILED(device->CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &image, nullptr)))
                {
                    image.Reset();
                    staging.Reset();
                    return false;
                }
                imageWidth = width;
                imageHeight = height;
                uploaded = 0;
            }
            D3DLOCKED_RECT locked{};
            if (FAILED(staging->LockRect(0, &locked, nullptr, 0))) return false;
            auto rows = reinterpret_cast<const uint8_t*>(&frame + 1);
            for (UINT y = 0; y < height; ++y)
                std::memcpy(static_cast<uint8_t*>(locked.pBits) + size_t(y) * locked.Pitch, rows + size_t(y) * stride, width * 4);
            staging->UnlockRect(0);
            if (Read(frame.begin) != end || Read(frame.end) != end) return uploaded != 0;
            if (FAILED(device->UpdateTexture(staging.Get(), image.Get()))) return false;
            uploaded = uint32_t(end);
            return true;
        }

        bool Blend(IDirect3DDevice9* device, IDirect3DSurface9* back)
        {
            D3DSURFACE_DESC desc{};
            if (FAILED(back->GetDesc(&desc))) return false;
            ComPtr<IDirect3DStateBlock9> saved;
            ComPtr<IDirect3DSurface9> target, depth;
            if (FAILED(device->GetRenderTarget(0, &target)) || FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved))) return false;
            auto result = device->GetDepthStencilSurface(&depth);
            if (FAILED(result) && result != D3DERR_NOTFOUND) return false;
            if (FAILED(device->BeginScene())) return false;
            const float right = desc.Width - .5f, bottom = desc.Height - .5f;
            struct Vertex { float x, y, z, rhw, u, v; };
            const Vertex quad[] = {
                {-.5f, -.5f, 0, 1, 0, 0}, {right, -.5f, 0, 1, 1, 0},
                {-.5f, bottom, 0, 1, 0, 1}, {right, bottom, 0, 1, 1, 1}
            };
            for (auto state : {D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_STENCILENABLE,
                D3DRS_SCISSORTESTENABLE, D3DRS_FOGENABLE, D3DRS_LIGHTING, D3DRS_CLIPPLANEENABLE, D3DRS_SRGBWRITEENABLE,
                D3DRS_WRAP0, D3DRS_SEPARATEALPHABLENDENABLE})
                device->SetRenderState(state, 0);
            // Premultiplied: our pixels over the game's.
            device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
            device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
            device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
            device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            device->SetRenderState(D3DRS_COLORWRITEENABLE, 15);
            bool exact = desc.Width == imageWidth && desc.Height == imageHeight;
            device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, 0);
            device->SetSamplerState(0, D3DSAMP_MINFILTER, exact ? D3DTEXF_POINT : D3DTEXF_LINEAR);
            device->SetSamplerState(0, D3DSAMP_MAGFILTER, exact ? D3DTEXF_POINT : D3DTEXF_LINEAR);
            device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
            device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
            device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
            device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
            device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            device->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            bool drawn = SUCCEEDED(device->SetDepthStencilSurface(nullptr)) &&
                SUCCEEDED(device->SetRenderTarget(0, back)) &&
                SUCCEEDED(device->SetVertexShader(nullptr)) && SUCCEEDED(device->SetPixelShader(nullptr)) &&
                SUCCEEDED(device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1)) &&
                SUCCEEDED(device->SetTexture(0, image.Get())) &&
                SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex)));
            device->EndScene();
            device->SetRenderTarget(0, target.Get());
            device->SetDepthStencilSurface(depth.Get());
            saved->Apply();
            return drawn;
        }
    }

    bool PresenterFrame(IDirect3DDevice9* device, IDirect3DSurface9* back, const std::wstring& mapping,
        uint32_t surface, bool draw)
    {
        D3DSURFACE_DESC desc{};
        if (!device || !back || FAILED(back->GetDesc(&desc))) return false;
        auto frame = View(mapping, desc.Width, desc.Height);
        if (!frame) return false;
        frame->want_width = desc.Width;
        frame->want_height = desc.Height;
        if (!draw || frame->surface != surface) return false;
        bool ok = Upload(device, *frame) && Blend(device, back);
        if (!ok && !reported) spdlog::warn("GameUI: exclusive fullscreen frame failed");
        reported = !ok;
        return ok;
    }

    void ReleasePresenterFrame()
    {
        image.Reset();
        staging.Reset();
        uploaded = imageWidth = imageHeight = 0;
    }

    namespace
    {
        constexpr D3DCOLOR LoadBackdrop = 0xff040906;

        bool ExclusiveLoad(ee::gameui::Producer& game)
        {
            return DisplayMode_Current() == 0 && game.activeLoad() && game.presenting();
        }

        // The game's cursor in its client area, for raw mouse input that carries no position.
        void Pointer(ee::gameui::Producer& game, HWND window, uint32_t state)
        {
            POINT at{};
            RECT client{};
            if (!GetCursorPos(&at) || !ScreenToClient(window, &at) || !GetClientRect(window, &client)) return;
            game.input(EE_UI_INPUT_POINTER, state, float(at.x) / std::max(1L, client.right), float(at.y) / std::max(1L, client.bottom));
        }

        uint32_t Button(WPARAM key)
        {
            switch (key)
            {
            case VK_UP: return EE_UI_INPUT_UP;
            case VK_DOWN: return EE_UI_INPUT_DOWN;
            case VK_LEFT: return EE_UI_INPUT_LEFT;
            case VK_RIGHT: return EE_UI_INPUT_RIGHT;
            case VK_RETURN: return EE_UI_INPUT_ACCEPT;
            case VK_ESCAPE: return EE_UI_INPUT_BACK;
            case VK_PRIOR: return EE_UI_INPUT_PREVIOUS;
            case VK_TAB: return EE_UI_INPUT_NEXT;
            case VK_SPACE: return EE_UI_INPUT_ALTERNATE;
            default: return 0;
            }
        }
    }

    void LoadFrame(ee::gameui::Producer& game, IDirect3DDevice9* device)
    {
        bool exclusive = DisplayMode_Current() == 0 && game.activeLoad();
        if (!exclusive || !device) return;
        ComPtr<IDirect3DSurface9> back;
        if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return;
        device->ColorFill(back.Get(), nullptr, LoadBackdrop);
        PresenterFrame(device, back.Get(), game.composite(), EE_UI_COMPOSITE_LOAD, game.presenting());
    }

    bool LoadInput(ee::gameui::Producer& game, HWND window, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if (!ExclusiveLoad(game)) return false;
        RECT client{};
        GetClientRect(window, &client);
        float x = float(GET_X_LPARAM(lParam)) / std::max(1L, client.right);
        float y = float(GET_Y_LPARAM(lParam)) / std::max(1L, client.bottom);
        switch (message)
        {
        case WM_KEYDOWN:
        {
            auto state = (lParam & 0x40000000) ? EE_UI_INPUT_REPEAT : EE_UI_INPUT_PRESS;
            if (auto button = Button(wParam)) game.input(button | EE_UI_INPUT_KEYBOARD, state);
            else if (wParam >= '1' && wParam <= '9') game.input(EE_UI_INPUT_CHOICE, state, float(wParam - '1'));
            if (state == EE_UI_INPUT_PRESS) spdlog::info("GameUI: key {} to the presenter's briefing", wParam);
            return true;
        }
        // Raw mouse: its buttons and moves go to the briefing, at the cursor's position, not to the game.
        case WM_INPUT:
        {
            RAWINPUT raw{};
            UINT size = sizeof(raw);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
                raw.header.dwType == RIM_TYPEMOUSE)
            {
                Pointer(game, window, (raw.data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) ? EE_UI_INPUT_PRESS : EE_UI_INPUT_AXIS);
                if ((raw.data.mouse.usButtonFlags & RI_MOUSE_WHEEL) && SHORT(raw.data.mouse.usButtonData))
                    game.input(EE_UI_INPUT_WHEEL, EE_UI_INPUT_AXIS, float(SHORT(raw.data.mouse.usButtonData)) / WHEEL_DELTA);
            }
            DefWindowProcW(window, message, wParam, lParam);
            return true;
        }
        case WM_KEYUP: case WM_CHAR: case WM_DEADCHAR:
            return true;
        case WM_MOUSEMOVE:
            game.input(EE_UI_INPUT_POINTER, EE_UI_INPUT_AXIS, x, y);
            return true;
        case WM_LBUTTONDOWN:
            game.input(EE_UI_INPUT_POINTER, EE_UI_INPUT_PRESS, x, y);
            return true;
        case WM_MOUSEWHEEL:
            game.input(EE_UI_INPUT_WHEEL, EE_UI_INPUT_AXIS, float(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
            return true;
        case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK: case WM_XBUTTONDOWN: case WM_XBUTTONUP:
            return true;
        default:
            return false;
        }
    }
}

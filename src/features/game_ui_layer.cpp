#include "stdafx.h"
#include "game_ui.hpp"
#include "scct_globals.hpp"
#include "sdl_controller.hpp"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <d3d9.h>
#include <wrl/client.h>
#include <cmath>

namespace GameUI
{
    bool GraphicsSnapshot(ee_ui_layer&, uint8_t*, uint8_t*, bool);
    namespace
    {
        using Microsoft::WRL::ComPtr;
        using Surface = ComPtr<IDirect3DSurface9>;
        Surface before;
        ee_ui_layer frame{};
        unsigned surface = 0;
        constexpr uint32_t Id(std::string_view name)
        {
            uint32_t crc = ~0u;
            for (unsigned char ch : name)
            {
                crc ^= ch;
                for (int i = 0; i < 8; ++i)
                    crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1)));
            }
            return ~crc;
        }

        template<typename T> T Read(const uint8_t* p, size_t offset)
        {
            T value;
            std::memcpy(&value, p + offset, sizeof value);
            return value;
        }

        // VC7.1 wstring has an eight-wide-character inline buffer.
        std::string Label(const uint8_t* item)
        {
            auto length = Read<unsigned>(item, 16);
            auto capacity = Read<unsigned>(item, 20);
            if (!length || length > 128 || capacity < length) return {};
            auto text = capacity < 8 ? reinterpret_cast<const wchar_t*>(item) : Read<const wchar_t*>(item, 0);
            if (!text || !scct::IsReadable(text, (length + 1) * 2) || text[length]) return {};
            char utf8[512];
            auto count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, utf8, sizeof utf8, nullptr, nullptr);
            return {utf8, size_t(count)};
        }

        void Rows(uint8_t* page)
        {
            auto child = Read<uint8_t**>(page, 8);
            auto end = Read<uint8_t**>(page, 12);
            for (; child && child < end; ++child)
            {
                if (!*child || Read<uint32_t>(*child, 4) != Id("Lst_menu")) continue;
                auto list = Read<uint8_t*>(*child, 8);
                if (!list) return;
                auto first = Read<uint8_t*>(list, 0x6c);
                auto last = Read<uint8_t*>(list, 0x70);
                if (!first || last <= first || last - first > 12 * 0x3c) return;
                frame.selection = Read<int16_t>(list, 0xa8);
                std::string labels;
                for (auto item = first; item + 0x3c <= last; item += 0x3c)
                {
                    auto name = Label(item + 4);
                    if (name.empty()) name = Label(item);
                    if (name.empty() || name.find_first_of("\r\n") != name.npos) return;
                    if (!labels.empty()) labels += '\n';
                    labels += name;
                }
                if (labels.size() > sizeof frame.labels) return;
                frame.length = uint16_t(labels.size());
                std::memcpy(frame.labels, labels.data(), labels.size());
            }
        }

        Surface Copy(IDirect3DDevice9* device, IDirect3DSurface9* src, UINT width, UINT height)
        {
            Surface target;
            D3DSURFACE_DESC d{};
            if (FAILED(src->GetDesc(&d)) || (d.Format != D3DFMT_A8R8G8B8 && d.Format != D3DFMT_X8R8G8B8) ||
                FAILED(device->CreateRenderTarget(width, height, d.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &target, nullptr)) ||
                FAILED(device->StretchRect(src, nullptr, target.Get(), nullptr, D3DTEXF_LINEAR))) return {};
            return target;
        }

        bool ReadPixels(IDirect3DDevice9* device, IDirect3DSurface9* src, UINT width, UINT height, std::vector<uint32_t>& pixels)
        {
            auto scaled = Copy(device, src, width, height);
            D3DSURFACE_DESC d{};
            Surface copy;
            D3DLOCKED_RECT lock{};
            if (!scaled || FAILED(scaled->GetDesc(&d)) ||
                FAILED(device->CreateOffscreenPlainSurface(width, height, d.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr)) ||
                FAILED(device->GetRenderTargetData(scaled.Get(), copy.Get())) ||
                FAILED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY))) return false;
            pixels.resize(width * height);
            for (UINT y = 0; y < height; ++y)
                std::memcpy(pixels.data() + y * width, static_cast<uint8_t*>(lock.pBits) + y * lock.Pitch, width * 4);
            copy->UnlockRect();
            return true;
        }

        bool Publish(ee::gameui::Producer& game, IDirect3DDevice9* device)
        {
            Surface back;
            D3DSURFACE_DESC d{};
            if (!device || !before || FAILED(before->GetDesc(&d)) ||
                FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
            double scale = std::min(1.0, std::sqrt(921600.0 / (double(d.Width) * d.Height)));
            auto width = UINT(d.Width * scale), height = UINT(d.Height * scale);
            static std::vector<uint32_t> shown, world;
            if (surface == EE_UI_SURFACE_GRAPHICS || (frame.length && d.Width * 3 >= d.Height * 4))
            {
                static constexpr uint32_t clear = 0;
                game.scene(surface, frame.page);
                if (!game.layer({1, 1, 4, &clear}, frame)) return false;
                return surface != EE_UI_SURFACE_GRAPHICS || !GraphicsActive() ||
                    SUCCEEDED(device->StretchRect(before.Get(), nullptr, back.Get(), nullptr, D3DTEXF_NONE));
            }
            if (!ReadPixels(device, back.Get(), width, height, shown)) return false;
            if (surface == EE_UI_SURFACE_HUD)
            {
                if (!ReadPixels(device, before.Get(), width, height, world)) return false;
                for (size_t i = 0; i < shown.size(); ++i)
                    shown[i] = ((shown[i] ^ world[i]) & 0xffffff) ? (shown[i] | 0xff000000) : 0;
            }
            unsigned format = surface == EE_UI_SURFACE_HUD ? EE_UI_BGRA8 : EE_UI_BGRX8;
            game.scene(surface, frame.page);
            if (!game.layer({width, height, width * 4, shown.data(), format}, frame)) return false;
            // Keep drawing natively until the presenter acknowledges this page.
            if (game.sceneShown() == surface)
                device->StretchRect(before.Get(), nullptr, back.Get(), nullptr, D3DTEXF_NONE);
            return true;
        }
    }

    void Capture(uint8_t* stack, uint8_t* view, bool graphics)
    {
        before.Reset();
        auto first = Read<uint8_t*>(stack, 4);
        auto last = Read<uint8_t*>(stack, 8);
        if (!view || !first || last <= first) return;
        auto page = Read<uint8_t*>(last - 8, 0);
        auto renderer = Read<uint8_t*>(view, 0x60);
        if (!page || !renderer) return;
        frame = {};
        frame.page = Read<uint32_t>(page, 0x14);
        if (frame.page == Id("P_LoadingScreen") || frame.page == Id("P_FadeBlack") || frame.page == Id("P_Movies")) return;
        frame.cursor_x = SDLController_InUse() ? -1 : Read<int16_t>(stack, 0x16);
        frame.cursor_y = Read<int16_t>(stack, 0x18);
        if (frame.page == Id("P_MenuGameType") || frame.page == Id("P_MenuSolo") || frame.page == Id("P_Pause")) Rows(page);
        surface = EE_UI_SURFACE_MENU;
        for (auto entry = first; entry < last; entry += 8)
        {
            auto layer = Read<uint8_t*>(entry, 0);
            if (layer && Read<uint32_t>(layer, 0x14) == Id("P_hud")) surface = EE_UI_SURFACE_HUD;
        }
        if (GraphicsSnapshot(frame, view, page, graphics)) surface = EE_UI_SURFACE_GRAPHICS;
        auto device = Read<IDirect3DDevice9*>(renderer, 0x4d3c);
        Surface back;
        D3DSURFACE_DESC d{};
        if (device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && SUCCEEDED(back->GetDesc(&d)))
            before = Copy(device, back.Get(), d.Width, d.Height);
    }

    void SendLayer(ee::gameui::Producer& game, uint8_t* renderer, bool trace)
    {
        if (!game.linked())
        {
            before.Reset();
            return;
        }
        static unsigned previous = 0, acknowledged = 0;
        static int selected = -1;
        bool sent = !game.activeLoad() && Publish(game, Read<IDirect3DDevice9*>(renderer, 0x4d3c));
        if (!sent) game.scene(EE_UI_SURFACE_NONE, 0);
        auto id = sent ? frame.page : 0;
        if (trace && before && !sent && !game.activeLoad())
        {
            static bool warned = false;
            if (!warned) spdlog::warn("GameUI: layer readback unavailable");
            warned = true;
        }
        if (trace && (previous != id || (frame.length && selected != frame.selection)))
            spdlog::info("GameUI: layer {} page {} selection {} labels {}", sent ? surface : 0, id, frame.selection, frame.length);
        auto visible = sent && game.sceneShown() == surface ? id : 0;
        if (trace && visible && acknowledged != visible)
            spdlog::info("GameUI: shown page {} at {}", visible, GetTickCount64());
        selected = frame.selection;
        acknowledged = visible;
        previous = id;
        before.Reset();
    }
}

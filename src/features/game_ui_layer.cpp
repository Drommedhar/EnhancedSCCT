#include "stdafx.h"
#include "game_ui.hpp"
#include "game_ui_color.hpp"
#include "scct_globals.hpp"
#include "sdl_controller.hpp"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <d3d9.h>
#include <wrl/client.h>
#include "vendor/enhanced_engine/protocol/ee_gameui_hud.hpp"
#include "enhanced_page.hpp"

namespace GameUI
{
    bool GraphicsSnapshot(ee_ui_layer&, uint8_t*, uint8_t*, bool);
    bool MenuSnapshot(ee::gameui::menu::Page&, uint8_t*);
    std::string MenuLabel(const uint8_t*);
    bool HudSnapshot(ee_ui_layer&, uint8_t*, uint8_t*, uint8_t*);
    void SpeechSnapshot(ee::gameui::hud::Extra&, uint8_t*, uint8_t*);
    namespace
    {
        using Microsoft::WRL::ComPtr;
        using Surface = ComPtr<IDirect3DSurface9>;
        struct Target
        {
            ComPtr<IDirect3DTexture9> texture;
            Surface image;
        };
        Target before, camera;
        ee_ui_layer frame{};
        ee::gameui::menu::Page controls{};
        ee::gameui::hud::Extra extra{};
        unsigned surface = 0;
        bool captured = false, rendered = false;
        constexpr auto Id = EnhancedPage::Crc32;

        template<typename T> T Read(const uint8_t* p, size_t offset)
        {
            T value;
            std::memcpy(&value, p + offset, sizeof value);
            return value;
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
                    auto name = MenuLabel(item);
                    if (name.empty() || name.find_first_of("\r\n") != name.npos) return;
                    if (!labels.empty()) labels += '\n';
                    labels += name;
                }
                if (labels.size() > sizeof frame.labels) return;
                frame.length = uint16_t(labels.size());
                std::memcpy(frame.labels, labels.data(), labels.size());
            }
        }

        bool Copy(IDirect3DDevice9* device, IDirect3DSurface9* source, Target& target)
        {
            D3DSURFACE_DESC next{}, old{};
            if (FAILED(source->GetDesc(&next))) return false;
            auto& destination = target.image;
            if (destination && (FAILED(destination->GetDesc(&old)) || old.Width != next.Width ||
                old.Height != next.Height || old.Format != next.Format)) target = {};
            if (!destination)
            {
                if (FAILED(device->CreateTexture(next.Width, next.Height, 1, D3DUSAGE_RENDERTARGET, next.Format,
                    D3DPOOL_DEFAULT, target.texture.ReleaseAndGetAddressOf(), nullptr))) return false;
                if (FAILED(target.texture->GetSurfaceLevel(0, &destination))) return false;
            }
            return SUCCEEDED(device->StretchRect(source, nullptr, destination.Get(), nullptr, D3DTEXF_NONE));
        }

        struct CameraStats
        {
            unsigned diverted = 0, world = 0, targets = 0;
        };
        CameraStats stats;
        uint8_t* previewView = nullptr;

        bool Paused(uint8_t* view)
        {
            auto actor = view ? Read<uint8_t*>(view, 0x30) : nullptr;
            auto level = actor ? Read<uint8_t*>(actor, 0x78) : nullptr;
            return level && Read<void*>(level, 0x48c);
        }

        bool Previewing(uint8_t* view)
        {
            return view && view == previewView && GraphicsActive() && Paused(view);
        }

        void TraceCamera(uint8_t* view)
        {
            auto actor = view ? Read<uint8_t*>(view, 0x30) : nullptr;
            auto level = actor ? Read<uint8_t*>(actor, 0x78) : nullptr;
            auto pawn = actor ? Read<uint8_t*>(actor, 0x2b4) : nullptr;
            if (level && pawn)
                spdlog::info("GameUI: world {} targets {} canvas skips prevented {} paused {} time {:.6f} stopInput {} depth {} pawn {:.4f} {:.4f} {:.4f} rotation {} {}",
                    stats.world, stats.targets, stats.diverted, Paused(view), Read<float>(level, 0x430),
                    !!(actor[0x398] & 0x40), Read<int>(actor, 0x5b4),
                    Read<float>(pawn, 0xe8), Read<float>(pawn, 0xec), Read<float>(pawn, 0xf0),
                    Read<int>(actor, 0xf4), Read<int>(actor, 0xf8));
            stats = {};
        }

        bool HudPage(uint32_t page)
        {
            constexpr uint32_t pages[] = {
                Id("P_hud"), Id("P_hudCoop"), Id("P_Opsat"), Id("P_Goals"), Id("P_Notes"), Id("P_Datas"),
                Id("P_Map"), Id("P_Equipment"), Id("P_Computer"), Id("P_Camera"), Id("P_Goals_details"),
                Id("P_Email"), Id("P_Image"), Id("P_Sound"), Id("P_QuickInventory_pc"), Id("P_Sniper"),
                Id("P_EEV"), Id("P_opticcable"), Id("P_KeyPad"), Id("P_map"), Id("P_QuickInventory_New"), Id("P_ChatIngame")
            };
            return std::find(std::begin(pages), std::end(pages), page) != std::end(pages);
        }

        // Pages the game draws itself, exactly as the original: mission end (MISSION FAILED / COMPLETE, press a key),
        // the game over menu with its options and reason, and, over a running mission, the saving notice and
        // training pop-ups that our generic menu page would replace with a full panel.
        bool NativeOnly(uint32_t id, bool inMission)
        {
            if (id == Id("P_endmission") || id == Id("P_MenuGameOver") || id == Id("P_GameOverOnline")) return true;
            return inMission && (id == Id("P_SavingScreen") || id == Id("P_SavingScreen1") ||
                id == Id("P_MsgBox_Training") || id == Id("P_MsgBox_Training2") || id == Id("P_Footer_training2"));
        }

        unsigned Snapshot(uint8_t* view, uint8_t* page, uint8_t* hud, bool graphics)
        {
            if (GraphicsSnapshot(frame, view, page, graphics)) return EE_UI_SURFACE_GRAPHICS;
            auto id = frame.page;
            if (NativeOnly(id, hud != nullptr)) return EE_UI_SURFACE_NONE;
            if (id == Id("P_MenuGameType") || id == Id("P_MenuSolo") || id == Id("P_Pause"))
            {
                Rows(page);
                if (frame.length) return EE_UI_SURFACE_MENU;
            }
            if (!HudPage(id) && MenuSnapshot(controls, page)) return EE_UI_SURFACE_MENU;
            if (HudPage(id) || hud)
            {
                if (!HudSnapshot(frame, view, page, hud)) return EE_UI_SURFACE_NONE;
                SpeechSnapshot(extra, page, hud);
                return EE_UI_SURFACE_HUD;
            }
            controls = {};
            return EE_UI_SURFACE_MENU;
        }

        bool Publish(ee::gameui::Producer& game, IDirect3DDevice9* device, bool preview)
        {
            if (!device || !captured) return false;
            game.scene(surface, frame.page);
            bool complex = surface == EE_UI_SURFACE_MENU && !frame.length;
            bool sent = surface == EE_UI_SURFACE_HUD ? game.layer(frame, extra) : game.layer(frame, complex ? &controls : nullptr);
            if (!sent) return false;
            Surface back;
            if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
            if (preview && !rendered) return SUCCEEDED(device->ColorFill(back.Get(), nullptr, 0xff030906));
            const auto& source = preview ? camera : before;
            if ((preview || surface == EE_UI_SURFACE_HUD) && DrawWorldColor(device, source.texture.Get(), back.Get()))
                return true;
            return SUCCEEDED(device->StretchRect(source.image.Get(), nullptr, back.Get(), nullptr, D3DTEXF_NONE));
        }

        void Trace(uint8_t* view, bool sent, bool preview, unsigned visible)
        {
            static unsigned previous = 0, acknowledged = 0, draws = 0, presents = 0;
            static int selected = -1;
            static auto start = ee::sim::qpc();
            auto id = sent ? frame.page : 0;
            if (previous != id || (frame.length && selected != frame.selection && surface != EE_UI_SURFACE_HUD))
                spdlog::info("GameUI: layer {} page {} selection {} labels {} controls {}", sent ? surface : 0,
                    id, frame.selection, frame.length, surface == EE_UI_SURFACE_MENU && !frame.length ? controls.count : 0);
            if (sent && surface == EE_UI_SURFACE_HUD && (previous != id || presents == 0))
            {
                ee::gameui::hud::Header status;
                std::string fields;
                if (ee::gameui::hud::read(frame, status, [&](auto key, auto text) {
                    fields += std::format(" {}:{}", int(key), text.size());
                }))
                    spdlog::info("GameUI: HUD {} health {} light {} noise {} fields{}", int(status.mode),
                        status.health, status.light, status.noise, fields);
            }
            if (visible && acknowledged != visible)
                spdlog::info("GameUI: shown page {} at {}", visible, GetTickCount64());
            ++presents;
            if (preview && rendered) ++draws;
            auto elapsed = ee::sim::elapsedMs(start);
            if (elapsed >= 1000 || previous != id)
            {
                if (presents > 1)
                    spdlog::info("GameUI: page {} presents {} paused camera draws {} mean {:.3f} ms",
                        previous, presents, draws, elapsed / presents);
                TraceCamera(view);
                presents = draws = 0;
                start = ee::sim::qpc();
            }
            selected = frame.selection;
            previous = id;
            acknowledged = visible;
        }
    }

    KeyResult MenuClick(uint8_t* page)
    {
        if (!page || Read<uint32_t>(page, 0x14) != frame.page || frame.length) return KeyResult::Native;
        using namespace ee::gameui::menu;
        Layout layout(controls,frame.page == Id("P_Controls_joystick"));
        int hit = layout.hit(frame.cursor_x, frame.cursor_y);
        if (hit < 0) return KeyResult::Handled;
        auto& row = controls.controls[hit];
        if (!row.enabled || row.kind == Kind::Text) return KeyResult::Handled;
        if (row.kind == Kind::Item)
        {
            if (EnhancedPage::FocusListItem(page, row.id, row.value) && row.focused) return KeyResult::Activate;
            return KeyResult::Handled;
        }
        if (!EnhancedPage::FocusTab(page, row.id)) return KeyResult::Handled;
        return row.kind == Kind::Button || row.kind == Kind::Check ? KeyResult::Activate : KeyResult::Handled;
    }

    // The canvas movie path skips the scene node entirely. Only change the draw decisions,
    // leaving the movie, pause, input stack and controller flags intact.
    void PrepareDepth(SafetyHookContext& ctx)
    {
        if (Previewing(reinterpret_cast<uint8_t*>(ctx.esi))) ctx.eax = 0;
    }

    void SelectCamera(SafetyHookContext& ctx)
    {
        constexpr unsigned zeroFlag = 1u << 6;
        if (!(ctx.eflags & zeroFlag) && Previewing(reinterpret_cast<uint8_t*>(ctx.esi)))
        {
            ++stats.diverted;
            ctx.eflags |= zeroFlag;
        }
    }

    void SelectWorld(SafetyHookContext& ctx)
    {
        if (Previewing(reinterpret_cast<uint8_t*>(ctx.ecx))) ctx.eflags |= 1u << 6;
    }

    void WorldDrawn(SafetyHookContext& ctx)
    {
        if (!ctx.ebp) ++stats.world;
    }

    void PausedCamera(IDirect3DDevice9* device, IDirect3DSurface9* source)
    {
        ++stats.targets;
        if (previewView && GraphicsActive()) rendered = Copy(device, source, camera);
    }

    void ReleaseTargets()
    {
        previewView = nullptr;
        before = {};
        camera = {};
        ReleaseWorldColor();
        captured = rendered = false;
    }

    void Capture(uint8_t* stack, uint8_t* view, bool graphics)
    {
        captured = false;
        auto first = Read<uint8_t*>(stack, 4);
        auto last = Read<uint8_t*>(stack, 8);
        if (!view || !first || last <= first) return;
        auto page = Read<uint8_t*>(last - 8, 0);
        auto renderer = Read<uint8_t*>(view, 0x60);
        if (!page || !renderer) return;
        frame = {};
        frame.page = Read<uint32_t>(page, 0x14);
        if (frame.page == Id("P_FadeBlack") || frame.page == Id("P_Movies")) return;
        frame.cursor_x = SDLController_InUse() ? -1 : Read<int16_t>(stack, 0x16);
        frame.cursor_y = Read<int16_t>(stack, 0x18);
        uint8_t* hud = nullptr;
        for (auto entry = first; entry < last; entry += 8)
        {
            auto layer = Read<uint8_t*>(entry, 0);
            if (!layer) continue;
            auto id = Read<uint32_t>(layer, 0x14);
            if (id == Id("P_hud") || id == Id("P_hudCoop")) hud = layer;
        }
        surface = Snapshot(view, page, hud, graphics);
        if (surface == EE_UI_SURFACE_NONE) return;
        auto device = Read<IDirect3DDevice9*>(renderer, 0x4d3c);
        Surface back;
        if (device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
            captured = Copy(device, back.Get(), before);
    }

    void SendLayer(ee::gameui::Producer& game, uint8_t* renderer, uint8_t* view, bool trace)
    {
        bool active = game.linked() && !game.activeLoad() && captured;
        bool preview = active && surface == EE_UI_SURFACE_GRAPHICS && GraphicsActive() && Paused(view);
        previewView = preview ? view : nullptr;
        bool sent = active && Publish(game, Read<IDirect3DDevice9*>(renderer, 0x4d3c), preview);
        if (!sent) game.scene(EE_UI_SURFACE_NONE, 0);
        if (trace) Trace(view, sent, preview, sent && game.sceneShown() == surface ? frame.page : 0);
        captured = rendered = false;
    }
}

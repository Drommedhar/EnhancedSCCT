#include "stdafx.h"
#include "game_ui.hpp"
#include "game_ui_color.hpp"
#include "game_ui_composite.hpp"
#include "display_mode.hpp"
#include "scct_globals.hpp"
#include "menu_cursor.hpp"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <d3d9.h>
#include <wrl/client.h>
#include "vendor/enhanced_engine/protocol/ee_gameui_hud.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_hud_pages.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_graphics.hpp"
#include "enhanced_page.hpp"
#include "game_ui_opsat.hpp"

namespace GameUI
{
    bool GraphicsSnapshot(ee_ui_layer&, uint8_t*, uint8_t*, bool);
    bool MenuSnapshot(ee::gameui::menu::Page&, uint8_t*);
    std::string MenuLabel(const uint8_t*);
    bool HudSnapshot(ee_ui_layer&, ee::gameui::hud::Extra*, uint8_t*, uint8_t*);
    bool HudPageSnapshot(ee::gameui::menu::Page&, uint8_t*, uint8_t*);
    uint8_t* TrainingButtonArea(uint8_t*);
    void SpeechSnapshot(ee::gameui::hud::Extra&, uint8_t*, uint8_t*);
    namespace
    {
        using Microsoft::WRL::ComPtr;
        using Surface = ComPtr<IDirect3DSurface9>;
        POINT nativeCursor{};
        struct Target
        {
            ComPtr<IDirect3DTexture9> texture;
            Surface image;
        };
        Target before, camera, picture;
        float screenWidth = 0, screenHeight = 0;
        // Our backdrop's colour (the kit's night background), under the presenter wherever it draws.
        constexpr D3DCOLOR Backdrop = 0xff040906;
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

        bool SettingsTabs()
        {
            return std::any_of(controls.controls, controls.controls + std::min(controls.count, 128u),
                [](const ee::gameui::menu::Control& c) { return c.role == ee::gameui::menu::Role::Tab; });
        }

        bool Paused(uint8_t* view)
        {
            auto actor = view ? Read<uint8_t*>(view, 0x30) : nullptr;
            auto level = actor ? Read<uint8_t*>(actor, 0x78) : nullptr;
            return level && Read<void*>(level, 0x48c);
        }

        bool Previewing(uint8_t* view)
        {
            return view && view == previewView && (GraphicsActive() || MenuActive()) && Paused(view);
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
                Id("P_hud"), Id("P_hudCoop"), Id("P_Camera"), Id("P_Sniper"),
                Id("P_EEV"), Id("P_opticcable"), Id("P_ChatIngame")
            };
            return std::find(std::begin(pages), std::end(pages), page) != std::end(pages);
        }

        void ShellCursor()
        {
            if (!MenuCursor_Visible())
            {
                frame.cursor_x = ee::gameui::menu::hiddenCursor;
                return;
            }
            if (screenWidth <= 0 || screenHeight <= 0) return;
            auto point = ee::gameui::menu::toShell(float(nativeCursor.x), float(nativeCursor.y), screenWidth, screenHeight);
            frame.cursor_x = int16_t(std::clamp(std::lround(point.x), 0L, 1000L));
            frame.cursor_y = int16_t(std::clamp(std::lround(point.y), 0L, 1000L));
        }

        unsigned Snapshot(uint8_t* view, uint8_t* page, uint8_t* hud, uint8_t* training, bool worldMessage, bool graphics)
        {
            if (GraphicsSnapshot(frame, view, page, graphics))
            {
                ShellCursor();
                // A paused mission shows its live world right of the panel; everywhere else our backdrop covers it.
                if (Paused(view))
                {
                    ee::gameui::graphics::State state;
                    std::memcpy(&state, frame.labels, sizeof state);
                    state.disabled |= ee::gameui::graphics::worldPreview;
                    std::memcpy(frame.labels, &state, sizeof state);
                }
                return EE_UI_SURFACE_GRAPHICS;
            }
            auto id = frame.page;
            if (OpsatSnapshot(controls, view, page)) return EE_UI_SURFACE_MENU;
            if (HudPageSnapshot(controls, page, training))
            {
                if (hud && (ee::gameui::hud_pages::inventory(id) || ee::gameui::hud_pages::saving(id) ||
                    ee::gameui::hud_pages::training(id) || (id == Id("P_MsgBox") && worldMessage)))
                    HudSnapshot(frame, nullptr, hud, hud);
                if (id != Id("P_QuickInventory_pc")) ShellCursor();
                frame.selection = -1;
                for (unsigned i = 0; i < controls.count; ++i)
                    if (controls.controls[i].focused) frame.selection = int16_t(i);
                return EE_UI_SURFACE_MENU;
            }
            if (HudPage(id) || (hud && id == Id("P_Panel")))
            {
                extra = {};
                if (!HudSnapshot(frame, &extra, page, hud)) return EE_UI_SURFACE_NONE;
                SpeechSnapshot(extra, page, hud);
                return EE_UI_SURFACE_HUD;
            }
            if (!MenuSnapshot(controls, page)) controls = {};
            // A settings tab over a paused mission keeps the live world right of the shell, like Graphics there.
            if (Paused(view) && SettingsTabs() && controls.count < std::size(controls.controls))
            {
                auto& world = controls.controls[controls.count++];
                world = {};
                world.id = Id("EE_World");
                world.role = ee::gameui::menu::Role::World;
                world.enabled = 1;
            }
            ShellCursor();
            frame.selection = -1;
            for (unsigned i = 0; i < controls.count; ++i)
            {
                auto& row = controls.controls[i];
                if (row.focused && row.kind == ee::gameui::menu::Kind::Item) frame.selection = int16_t(row.value);
            }
            return EE_UI_SURFACE_MENU;
        }

        bool Ensure(IDirect3DDevice9* device, Target& target, UINT width, UINT height, D3DFORMAT format)
        {
            D3DSURFACE_DESC old{};
            if (target.image && SUCCEEDED(target.image->GetDesc(&old)) && old.Width == width && old.Height == height &&
                old.Format == format) return true;
            target = {};
            return SUCCEEDED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, format, D3DPOOL_DEFAULT,
                target.texture.ReleaseAndGetAddressOf(), nullptr)) &&
                SUCCEEDED(target.texture->GetSurfaceLevel(0, &target.image));
        }

        // The save's or mission's picture is content: the game draws it into its own frame, we move only the
        // picture into the place our page leaves open for it. Nothing else of the game's page stays.
        bool MovePreview(IDirect3DDevice9* device, IDirect3DSurface9* back, IDirect3DSurface9* scratch)
        {
            D3DSURFACE_DESC desc{};
            if (FAILED(back->GetDesc(&desc))) return false;
            using namespace ee::gameui::menu;
            const float scale = desc.Height / 480.f, left = (desc.Width - 640 * scale) / 2;
            auto clampX = [&](float value) { return std::clamp(LONG(std::lround(value)), 0L, LONG(desc.Width)); };
            auto clampY = [&](float value) { return std::clamp(LONG(std::lround(value)), 0L, LONG(desc.Height)); };
            const RECT source{clampX(left + previewSource.x * scale), clampY(previewSource.y * scale),
                clampX(left + (previewSource.x + previewSource.width) * scale), clampY((previewSource.y + previewSource.height) * scale)};
            const auto place = previewTarget(float(desc.Width), float(desc.Height));
            const RECT target{clampX(place.left), clampY(place.top), clampX(place.right), clampY(place.bottom)};
            if (source.left >= source.right || source.top >= source.bottom || target.left >= target.right ||
                target.top >= target.bottom) return SUCCEEDED(device->ColorFill(back, nullptr, Backdrop));
            if (FAILED(device->StretchRect(back, &source, scratch, &source, D3DTEXF_NONE)) ||
                !Ensure(device, picture, target.right - target.left, target.bottom - target.top, desc.Format) ||
                FAILED(device->StretchRect(scratch, &source, picture.image.Get(), nullptr, D3DTEXF_LINEAR)) ||
                FAILED(device->ColorFill(back, nullptr, Backdrop))) return false;
            return SUCCEEDED(device->StretchRect(picture.image.Get(), nullptr, back, &target, D3DTEXF_NONE));
        }

        // Only the content child drew into the cleared target. Fit its texture beside the presenter shell.
        bool PlaceContent(IDirect3DDevice9* device, IDirect3DSurface9* back)
        {
            D3DSURFACE_DESC d{};
            if (FAILED(back->GetDesc(&d)) || !Copy(device, back, before)) return false;
            if (FAILED(device->ColorFill(back, nullptr, Backdrop))) return false;
            const float scale = d.Height / 480.f;
            const float left = (d.Width - 640 * scale) / 2;
            auto rect = [=](int l, int t, int r, int b) {
                return RECT{LONG(left+l*scale), LONG(t*scale), LONG(left+r*scale), LONG(b*scale)};
            };
            RECT source{0, 0, LONG(d.Width), LONG(d.Height)};
            if (frame.page == Id("P_Equipment")) source = rect(451, 201, 579, 265);
            if (frame.page == Id("P_Image")) source = rect(80, 155, 558, 338);
            auto [x, y, w, h] = ee::gameui::opsat::picture(frame.page, float(d.Width), float(d.Height));
            RECT target{LONG(d.Width*x/1000), LONG(d.Height*y/1000), LONG(d.Width*(x+w)/1000), LONG(d.Height*(y+h)/1000)};
            return SUCCEEDED(device->StretchRect(before.image.Get(), &source, back, &target, D3DTEXF_LINEAR));
        }

        bool Erase(IDirect3DDevice9* device, IDirect3DSurface9* back, bool preview, bool complex)
        {
            if (ee::gameui::opsat::content(frame.page)) return PlaceContent(device, back);
            if (preview && !rendered) return SUCCEEDED(device->ColorFill(back, nullptr, 0xff030906));
            const auto& source = preview ? camera : before;
            const bool world = preview || surface == EE_UI_SURFACE_HUD ||
                (complex && (frame.length || ee::gameui::hud_pages::world(frame.page)));
            if (world && DrawWorldColor(device, source.texture.Get(), back)) return true;
            if (complex && ee::gameui::menu::previewPage(frame.page)) return MovePreview(device, back, source.image.Get());
            if (!world) return SUCCEEDED(device->ColorFill(back, nullptr, Backdrop));
            return SUCCEEDED(device->StretchRect(source.image.Get(), nullptr, back, nullptr, D3DTEXF_NONE));
        }

        bool ShowLayer(ee::gameui::Producer& game, IDirect3DDevice9* device, bool preview)
        {
            Surface back;
            if (!device || FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
            const bool erased = Erase(device, back.Get(), preview, surface == EE_UI_SURFACE_MENU);
            if (erased && DisplayMode_Current() == 0)
                PresenterFrame(device, back.Get(), game.composite(), surface, game.sceneShown() == surface);
            return erased;
        }

        bool Publish(ee::gameui::Producer& game, IDirect3DDevice9* device, bool preview)
        {
            if (!device || !captured || surface == EE_UI_SURFACE_NONE) return false;
            game.scene(surface, frame.page);
            const bool sent = surface == EE_UI_SURFACE_HUD ? game.layer(frame, extra) :
                game.layer(frame, surface == EE_UI_SURFACE_MENU ? &controls : nullptr);
            return sent && ShowLayer(game, device, preview);
        }

        void Trace(uint8_t* view, bool sent, bool preview, unsigned visible)
        {
            // The game's own menu cursor in its 640x480 menu space, for tests that steer the mouse.
            static POINT cursor{-32768, -32768};
            if (sent && (cursor.x != nativeCursor.x || cursor.y != nativeCursor.y))
            {
                cursor = nativeCursor;
                spdlog::info("GameUI: cursor {} {}", cursor.x, cursor.y);
            }
            static unsigned previous = 0, acknowledged = 0, draws = 0, presents = 0;
            static int selected = -1;
            static auto start = ee::sim::qpc();
            auto id = sent ? frame.page : 0;
            if (previous != id || (selected != frame.selection && surface != EE_UI_SURFACE_HUD))
                spdlog::info("GameUI: layer {} page {} selection {} labels {} controls {}", sent ? surface : 0,
                    id, frame.selection, frame.length, surface == EE_UI_SURFACE_MENU ? controls.count : 0);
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

    bool SaveMenuLoad()
    {
        // Continue starts map travel from the solo list, before the engine calls LoadGame.
        return frame.page == Id("P_MenuLoadGame") || (frame.page == Id("P_MenuSolo") && frame.selection == 0);
    }

    uint32_t OpsatPage()
    {
        return captured && ee::gameui::opsat::handles(frame.page) ? frame.page : 0;
    }

    bool OpsatHover(uint8_t* stack, uint8_t* event)
    {
        if (!stack || !event || surface != EE_UI_SURFACE_MENU || !ee::gameui::opsat::handles(frame.page) ||
            frame.page == Id("P_Map") || frame.page == Id("P_map") || frame.page == Id("P_KeyPad") || !MenuActive()) return false;
        auto last = Read<uint8_t*>(stack, 8);
        if (!last || last <= Read<uint8_t*>(stack, 4)) return false;
        auto page = Read<uint8_t*>(last - 8, 0);
        if (!page || Read<uint32_t>(page, 0x14) != frame.page) return false;
        std::memcpy(stack + 0x16, event + 4, 4);
        OpsatClick(controls, page, ee::gameui::menu::toShell(Read<int16_t>(stack, 0x16),
            Read<int16_t>(stack, 0x18), screenWidth, screenHeight));
        return true;
    }

    // Keep the menu cursor moving on presenter-owned menus and settings without letting Magma hit-test invisible native widgets.
    bool MenuHover(uint8_t* stack, uint8_t* event)
    {
        if (!stack || !event) return false;
        const bool graphics = surface == EE_UI_SURFACE_GRAPHICS && GraphicsActive();
        const bool menu = surface == EE_UI_SURFACE_MENU && MenuActive();
        if (!graphics && !menu) return false;
        if (menu && (ee::gameui::opsat::handles(frame.page) || ee::gameui::hud_pages::inventory(frame.page) ||
            frame.page == Id("P_VirtualKeyboard") || frame.page == Id("P_endmission") ||
            frame.page == Id("P_MusicsList"))) return false;
        auto last = Read<uint8_t*>(stack, 8);
        if (!last || last <= Read<uint8_t*>(stack, 4)) return false;
        auto page = Read<uint8_t*>(last - 8, 0);
        if (!page || Read<uint32_t>(page, 0x14) != frame.page) return false;
        std::memcpy(stack + 0x16, event + 4, 4);
        return true;
    }

    ee::gameui::menu::commands::Bar PageBar();
    KeyResult PressCommand(uint8_t* page, const ee::gameui::menu::commands::Bar& bar, unsigned k);

    KeyResult MenuClick(uint8_t* page, POINT native)
    {
        if (!page || surface != EE_UI_SURFACE_MENU || Read<uint32_t>(page, 0x14) != frame.page) return KeyResult::Native;
        using namespace ee::gameui::menu;
        auto point = toShell(float(native.x), float(native.y), screenWidth, screenHeight);
        if (ee::gameui::opsat::handles(frame.page)) return OpsatClick(controls, page, point);
        // The music list's Play, Back and Exit are hint caps; its rows and scrollbar stay the game's.
        if (frame.page == Id("P_MusicsList"))
        {
            auto bar = PageBar();
            for (unsigned k = 0; k < bar.count; ++k)
            {
                auto cell = bar.cell(k);
                if (point.x >= cell.x && point.x < cell.x + cell.width && point.y >= cell.y && point.y < cell.y + cell.height)
                    return PressCommand(page, bar, k);
            }
        }
        if (ee::gameui::hud_pages::inventory(frame.page) || frame.page == Id("P_VirtualKeyboard") ||
            frame.page == Id("P_endmission") || frame.page == Id("P_MusicsList")) return KeyResult::Native;
        auto layout = ee::gameui::hud_pages::handled(frame.page) ?
            ee::gameui::hud_pages::dialogLayout(controls, frame.page) :
            Layout(controls, frame.page == Id("P_Controls_joystick"), frame.page);
        int hit = layout.hit(point.x, point.y);
        if (hit < 0) return KeyResult::Handled;
        auto& row = controls.controls[hit];
        if (!row.enabled || row.kind == Kind::Text) return KeyResult::Handled;
        // A settings tab's commands are the hint bar's caps: the same press as F2, F3, Esc and F4.
        if (layout.settingsCommand(row)) return SettingsCommand(page, unsigned(settings::command(row.id)));
        // Every other page's command caps: the same press as their keys.
        if (int k = layout.bar.at(hit); k >= 0) return PressCommand(page, layout.bar, unsigned(k));
        if (row.kind == Kind::Item)
        {
            if (EnhancedPage::FocusListItem(page, row.id, row.value) && (row.focused || mainPage(frame.page)))
                return KeyResult::Activate;
            return KeyResult::Handled;
        }
        if (ee::gameui::hud_pages::training(frame.page) && row.kind == Kind::Button)
            page = TrainingButtonArea(page);
        if (!page || !EnhancedPage::FocusTab(page, row.id)) return KeyResult::Handled;
        if (row.kind == Kind::Slider)
            if (int step = sliderStep(layout.cells[hit], point.x))
                return step < 0 ? KeyResult::Decrease : KeyResult::Increase;
        return row.kind == Kind::Button || row.kind == Kind::Check ? KeyResult::Activate : KeyResult::Handled;
    }

    // The keys of the menu pages' command caps (menu::commands): F2 to F11 and Del.
    bool CommandKey(int key)
    {
        return (key >= VK_F2 && key <= VK_F11) || key == VK_DELETE;
    }

    // The command caps the presenter shows on the current page, built from the same snapshot and rules.
    ee::gameui::menu::commands::Bar PageBar()
    {
        using namespace ee::gameui;
        if (opsat::handles(frame.page)) return opsat::Layout(frame.page, controls).bar;
        menu::commands::Bar bar;
        if (frame.page == Id("P_MusicsList")) bar.build(controls, frame.page, true, false);
        else if (!hud_pages::handled(frame.page))
            bar = menu::Layout(controls, frame.page == Id("P_Controls_joystick"), frame.page).bar;
        return bar;
    }

    // Presses a command cap's button, as a click on the game's own button would.
    KeyResult PressCommand(uint8_t* page, const ee::gameui::menu::commands::Bar& bar, unsigned k)
    {
        auto& row = controls.controls[bar.index[k]];
        if (!row.enabled || !EnhancedPage::FocusTab(page, row.id)) return KeyResult::Handled;
        spdlog::info("GameUI: command {} {}", bar.command[k].key, bar.command[k].label ? bar.command[k].label : row.text);
        return KeyResult::Activate;
    }

    // A command cap's key on a page without the settings tabs. Esc stays the game's own Back; Del stays the text
    // field's while one is focused.
    KeyResult BarKey(uint8_t* page, int key)
    {
        using namespace ee::gameui::menu;
        if (key == VK_DELETE && std::any_of(controls.controls, controls.controls + std::min(controls.count, 128u),
            [](const Control& c) { return c.kind == Kind::Edit && c.focused; })) return KeyResult::Native;
        auto bar = PageBar();
        int k = bar.key(uint8_t(key));
        return k < 0 ? KeyResult::Native : PressCommand(page, bar, unsigned(k));
    }

    int SettingsCommandKey(int key)
    {
        switch (key)
        {
        case VK_F2: return 0;
        case VK_F3: return 1;
        case VK_F4: return 3;
        default: return -1;
        }
    }

    // Presses one of a settings page's commands (Save, Default, Back, Exit in the hint bar's order), as a click would.
    KeyResult SettingsCommand(uint8_t* page, unsigned command)
    {
        constexpr uint32_t buttons[] = {Id("B_Save"), Id("B_Reset"), Id("B_Back"), Id("B_Exit")};
        if (command >= std::size(buttons) || !EnhancedPage::FocusTab(page, buttons[command])) return KeyResult::Handled;
        spdlog::info("GameUI: settings command {}", command);
        return KeyResult::Activate;
    }

    // The game's Controls, Sound and Enhanced pages move between tabs from the keyboard like Graphics does: Tab and
    // Page Down to the next tab, Shift+Tab and Page Up to the previous one, passing over a tab the game disabled.
    KeyResult SettingsKey(uint8_t* page, int key)
    {
        bool move = key == VK_TAB || key == VK_PRIOR || key == VK_NEXT;
        bool horizontal = key == VK_LEFT || key == VK_RIGHT;
        if (!move && !horizontal && !CommandKey(key)) return KeyResult::Native;
        if (!page || surface != EE_UI_SURFACE_MENU || Read<uint32_t>(page, 0x14) != frame.page) return KeyResult::Native;
        using namespace ee::gameui::menu;
        if (!SettingsTabs()) return CommandKey(key) ? BarKey(page, key) : KeyResult::Native;
        if (horizontal)
        {
            // The game steps sliders and lists itself. Its checkboxes only respond to activation.
            for (unsigned i = 0; i < controls.count && i < std::size(controls.controls); ++i)
            {
                const auto& row = controls.controls[i];
                if (row.focused && row.enabled && row.kind == Kind::Check && row.role != Role::Tab)
                    return KeyResult::Activate;
            }
            return KeyResult::Native;
        }
        // The hint bar's commands: F2 Save, F3 Default, F4 Exit (Esc stays the game's Back).
        if (int command = SettingsCommandKey(key); command >= 0) return SettingsCommand(page, unsigned(command));
        if (!move) return KeyResult::Native;
        int column = -1;
        for (unsigned i = 0; i < controls.count && i < 128; ++i)
            if (controls.controls[i].role == Role::Tab && controls.controls[i].checked) column = tabColumn(controls.controls[i].id);
        if (column < 0) return KeyResult::Native;
        constexpr uint32_t tabs[] = {Id("B_Display"), Id("B_Controls"), Id("B_Sounds"), Id("B_Enhanced")};
        int step = key == VK_PRIOR || (key == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000)) ? 3 : 1;
        for (int next = (column + step) % 4; next != column; next = (next + step) % 4)
            if (EnhancedPage::FocusTab(page, tabs[next]))
            {
                spdlog::info("GameUI: settings tab {} to {}", column, next);
                return KeyResult::Activate;
            }
        return KeyResult::Handled;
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
        if (previewView && (GraphicsActive() || MenuActive())) rendered = Copy(device, source, camera);
    }

    void ReleaseTargets()
    {
        previewView = nullptr;
        before = {};
        camera = {};
        picture = {};
        ReleaseWorldColor();
        ReleasePresenterFrame();
        captured = rendered = false;
    }

    bool Capture(uint8_t* stack, uint8_t* view, bool graphics)
    {
        captured = false;
        surface = EE_UI_SURFACE_NONE;
        if (auto renderer = view ? Read<uint8_t*>(view, 0x60) : nullptr)
        {
            Surface back;
            D3DSURFACE_DESC desc{};
            auto device = Read<IDirect3DDevice9*>(renderer, 0x4d3c);
            if (device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) && SUCCEEDED(back->GetDesc(&desc)))
            {
                screenWidth = float(desc.Width);
                screenHeight = float(desc.Height);
            }
        }
        auto first = Read<uint8_t*>(stack, 4);
        auto last = Read<uint8_t*>(stack, 8);
        if (!view) return false;
        frame = {};
        frame.cursor_x = MenuCursor_Visible() ? ee::gameui::menu::encodeCursorX(Read<int16_t>(stack, 0x16)) :
            ee::gameui::menu::hiddenCursor;
        frame.cursor_y = Read<int16_t>(stack, 0x18);
        nativeCursor = {Read<int16_t>(stack, 0x16), frame.cursor_y};
        if (!first || last <= first) return false;
        auto page = Read<uint8_t*>(last - 8, 0);
        auto renderer = Read<uint8_t*>(view, 0x60);
        if (!page || !renderer) return false;
        frame.page = Read<uint32_t>(page, 0x14);
        if (frame.page == Id("P_FadeBlack") || frame.page == Id("P_Movies")) return false;
        uint8_t* hud = nullptr;
        uint8_t* training = nullptr;
        uint8_t* computer = nullptr;
        for (auto entry = first; entry < last; entry += 8)
        {
            auto layer = Read<uint8_t*>(entry, 0);
            if (!layer) continue;
            auto id = Read<uint32_t>(layer, 0x14);
            if (id == Id("P_Computer")) computer = layer;
            if (id == Id("P_hud") || id == Id("P_hudCoop")) hud = layer;
            if (id == Id("P_MsgBox_Training") || id == Id("P_MsgBox_Training2")) training = layer;
        }
        const bool worldMessage = hud && last - first >= 16 && Read<uint8_t*>(last - 16, 0) == hud;
        surface = Snapshot(view, page, hud, training, worldMessage, graphics);
        if (computer && ee::gameui::opsat::handles(frame.page)) TerminalSpeech(controls, computer);
        if (surface == EE_UI_SURFACE_NONE) return false;
        auto device = Read<IDirect3DDevice9*>(renderer, 0x4d3c);
        Surface back;
        if (device && SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)))
        {
            captured = Copy(device, back.Get(), before);
            if (OpsatPage() && frame.page != Id("P_Map") && frame.page != Id("P_map")) device->ColorFill(back.Get(), nullptr, Backdrop);
        }
        const auto id = frame.page;
        const bool interactionHud = id == Id("P_hud") || id == Id("P_hudCoop") || id == Id("P_Panel");
        return (surface == EE_UI_SURFACE_HUD && interactionHud) ||
            (surface == EE_UI_SURFACE_MENU && ee::gameui::hud_pages::handled(frame.page));
    }

    void PublishSaveProgress(ee::gameui::Producer& game, float width)
    {
        if (surface != EE_UI_SURFACE_MENU || !ee::gameui::hud_pages::saving(frame.page) ||
            !std::isfinite(width) || screenWidth <= 0) return;
        const float fraction = width / (screenWidth * (211.f / 640));
        for (unsigned i = 0; i < controls.count; ++i)
        {
            auto& row = controls.controls[i];
            if (row.id != Id("progress")) continue;
            row.value = int(std::lround(213 * std::clamp(fraction, 0.f, 1.f)));
            game.scene(surface, frame.page);
            game.layer(frame, &controls);
            break;
        }
    }

    void SendLayer(ee::gameui::Producer& game, uint8_t* renderer, uint8_t* view, bool trace)
    {
        const bool linked = game.linked() && !game.activeLoad();
        auto device = renderer ? Read<IDirect3DDevice9*>(renderer, 0x4d3c) : nullptr;
        // The blocking save can present several progress frames between two stack draws.
        if (linked && !captured && surface == EE_UI_SURFACE_MENU && ee::gameui::hud_pages::saving(frame.page))
        {
            if (DisplayMode_Current() == 0 && before.image) ShowLayer(game, device, false);
            return;
        }
        if (linked && (game.capabilities() & EE_UI_CAP_SEMANTIC) &&
            (!captured || surface == EE_UI_SURFACE_HUD || frame.page == Id("P_KeyPad") || frame.page == Id("P_Panel")) &&
            DeviceSnapshot(controls, frame, view))
        {
            surface = EE_UI_SURFACE_MENU;
            captured = true;
        }
        bool active = linked && captured;
        bool preview = active && Paused(view) && ((surface == EE_UI_SURFACE_GRAPHICS && GraphicsActive()) ||
            (surface == EE_UI_SURFACE_MENU && MenuActive() && SettingsTabs()));
        previewView = preview ? view : nullptr;
        bool sent = active && Publish(game, device, preview);
        if (!sent) game.scene(EE_UI_SURFACE_NONE, 0);
        if (trace) Trace(view, sent, preview, sent && game.sceneShown() == surface ? frame.page : 0);
        captured = rendered = false;
    }
}

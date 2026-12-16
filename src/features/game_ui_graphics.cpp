#include "stdafx.h"
#include "game_ui.hpp"
#include "common.hpp"
#include "game_ui_color.hpp"
#include "display_mode.hpp"
#include "enhanced_graphics.hpp"
#include "enhanced_page.hpp"
#include "fps_limit.hpp"
#include "pathtracing/pathtracing.hpp"
#include "pathtracing/pt_device.hpp"
#include "pathtracing/pt_runtime_files.hpp"
#include "script_call.hpp"
#include "smaa.hpp"
#include "shadow_resolution.hpp"
#include "turn_off_distance.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_graphics.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_protocol.h"
#include "vendor/enhanced_engine/protocol/ee_gameui_menu.hpp"
#include <cmath>

namespace GameUI
{
    namespace
    {
        using namespace ee::gameui::graphics;
        using EnhancedPage::Crc32;
        using EnhancedPage::Field;

        State state{};
        // The path tracing prompts (the protocol's TracingFlow): kept across visits to the page, so a download started
        // here still asks to restart when it ends
        TracingFlow tracing{};
        TracingModal tracingModal{};
        uint8_t* current = nullptr;
        bool reread = false;   // Default put the page's settings back: read them again
        HWND window = nullptr;
        uint8_t* viewport = nullptr;
        constexpr int limits[] = {30, 40, 50, 60, 75, 90, 100, 120, 144, 165, 180, 200, 240, 300, 360, -1, 0};
        constexpr int filtering[] = {0, 2, 4, 8, 16};
        constexpr int distances[] = {1, 2, 4, 8};
        constexpr wchar_t driver[] = L"D3DDrv.D3DRenderDevice";
        constexpr wchar_t client[] = L"WinDrv.WindowsClient";

        struct Property
        {
            Key key;
            const wchar_t* name;
            const wchar_t* section = client;
        };
        constexpr Property properties[] = {
            {UseVSync, L"UseVSync", driver}, {Brightness, L"Brightness"}, {Contrast, L"Contrast"},
            {ShaderModel, L"ShaderModel"}, {Anisotropy, L"Anisotropy"}, {Trilinear, L"Trilinear"},
            {HiResTextures, L"HiResTextures"}, {Specular, L"Specular"}, {ParallaxMapping, L"ParallaxMapping"},
            {RasterHDR, L"HDR"}, {ToneMapping, L"ToneMapping"}, {AntiAliasing, L"AntiAliasing"},
            {ShadowQuality, L"ShadowQuality"}, {UseHWShadowMapping, L"UseHWShadowMapping", driver},
            {HQSoftShadows, L"HQSoftShadows"}
        };

        int Position(std::span<const int> items, int value)
        {
            auto match = std::find(items.begin(), items.end(), value);
            return match == items.end() ? 0 : int(match - items.begin());
        }

        void ReadProperties()
        {
            auto ini = GameIniPath();
            for (auto& property : properties)
            {
                wchar_t text[64]{};
                GetPrivateProfileStringW(property.section, property.name, L"", text, std::size(text), ini.c_str());
                int value = _wcsicmp(text, L"True") == 0 ? 1 : _wtoi(text);
                switch (property.key)
                {
                case ShaderModel: value = value >= 3; break;
                case Anisotropy: value = Position(filtering, value); break;
                case Brightness:
                case Contrast: value = int(std::lround(_wtof(text) * 100)); break;
                default: break;
                }
                auto& row = options[property.key];
                state.values[property.key] = std::clamp(value, row.first, row.last);
            }
        }

        bool Command(const std::wstring& command)
        {
            auto actor = viewport ? Field<void*>(viewport, 0x30) : nullptr;
            return actor && GameScript::ConsoleCommand(actor, command.c_str());
        }

        bool WriteProperty(Key key, int index)
        {
            for (auto& property : properties)
            {
                if (key != property.key) continue;
                int value = index;
                switch (key)
                {
                case ShaderModel: value = index ? 3 : 1; break;
                case Anisotropy: value = filtering[index]; break;
                case Brightness:
                case Contrast:
                    if (DisplayMode_Current() == 1) return SetWorldColor(key == Brightness, value);
                    return Command(std::format(L"{} {:.2f}", property.name, value * .01f));
                case Trilinear:
                    if (!Command(std::format(L"set {} UseTrilinear {}", driver, index ? L"True" : L"False"))) return false;
                    break;
                default: break;
                }
                auto text = property.section == driver ? (value ? L"True" : L"False") : std::to_wstring(value);
                return Command(std::format(L"set {} {} {}", property.section, property.name, text));
            }
            return false;
        }

        bool SaveShadowLevel(int level)
        {
            auto ini = GameIniPath();
            auto saved = [&] { return int(GetPrivateProfileIntW(client, L"ShadowQuality", -1, ini.c_str())); };
            int previous = saved();
            if (ini.empty() || !WriteProperty(ShadowQuality, level)) return false;
            if (saved() != level)
                WritePrivateProfileStringW(client, L"ShadowQuality", std::to_wstring(level).c_str(), ini.c_str());
            int actual = saved();
            spdlog::info("GameUI: shadow requested {} saved {}", level, actual);
            if (actual == level) return true;
            if (!WriteProperty(ShadowQuality, previous < 0 ? state.values[ShadowQuality] : previous))
                spdlog::error("GameUI: failed to roll back shadow setting");
            return false;
        }

        void ReadRenderer()
        {
            RECT rect{};
            GetClientRect(window, &rect);
            state.width = rect.right;
            state.height = rect.bottom;
            auto& v = state.values;
            state.shadowWidth = ShadowResolution_Width(Field<uint8_t*>(viewport, 0x60));
            v[Mode] = DisplayMode_Current();
            if (v[Mode] == 1)
            {
                v[Brightness] = WorldColor(true);
                v[Contrast] = WorldColor(false);
            }
            v[FPSLimit] = Position(limits, FPSLimit_Current());
            v[SMAA] = Smaa_Enabled();
            v[TurnOffDistanceScale] = Position(distances, int(TurnOffDistance_Scale()));
            v[PathTracing] = PathTracing_Setting();
            v[Upscaler] = PathTracing_Upscaler();
            v[UpscalerQuality] = PathTracing_UpscaleQuality();
            v[Denoiser] = PathTracing_Denoiser();
            auto percent = [](float f) { return int(std::lround(f * 100)); };
            v[Sharpening] = percent(PathTracing_Sharpness());
            v[Bounces] = PathTracing_Bounces();
            v[SamplesPerPixel] = PathTracing_Samples();
            v[LightingMode] = PathTracing_LightingEmissive();
            v[TracedLightLevel] = PathTracing_LightLevel();
            v[Exposure] = percent(PathTracing_Exposure());
            v[VolumetricFog] = PathTracing_Fog();
            v[Relief] = PathTracing_Relief();
            v[ReliefStepPixels] = percent(PathTracing_ReliefStepPixels());
            v[ReliefTrianglePixels] = percent(PathTracing_ReliefTrianglePixels());
            auto look = PathTracing_HdrSaved();
            v[HDR] = look.on;
            v[HDRPeakNits] = look.peak > 0 ? (int(look.peak) - 300) / 100 : 0;
            v[HDRPaperWhiteNits] = look.paper > 0 ? (int(look.paper) - 70) / 10 : 0;
            v[HDRInterfaceNits] = look.ui > 0 ? (int(look.ui) - 70) / 10 : 0;
            v[HDRHighlights] = percent(look.highlights);
        }

        bool Resize(int step)
        {
            using Size = std::pair<uint32_t, uint32_t>;
            std::vector<Size> sizes;
            MONITORINFOEXW monitor{};
            monitor.cbSize = sizeof monitor;
            if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return false;
            DEVMODEW mode{};
            mode.dmSize = sizeof mode;
            for (unsigned i = 0; EnumDisplaySettingsW(monitor.szDevice, i, &mode); ++i)
            {
                if (mode.dmPelsWidth < 800 || mode.dmPelsHeight < 600 || mode.dmBitsPerPel != 32) continue;
                sizes.emplace_back(mode.dmPelsWidth, mode.dmPelsHeight);
            }
            if (sizes.empty()) return false;
            std::sort(sizes.begin(), sizes.end());
            sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
            Size now{state.width, state.height};
            auto it = std::lower_bound(sizes.begin(), sizes.end(), now);
            if (step > 0) it = std::upper_bound(sizes.begin(), sizes.end(), now);
            else it = it == sizes.begin() ? sizes.end() - 1 : it - 1;
            auto [w, h] = it == sizes.end() ? sizes.front() : *it;
            if (!Command(std::format(L"SETRES {}x{}", w, h))) return false;
            DisplayMode_KeepResolution(w, h);
            return true;
        }

        bool Apply(Key key, int n, int step)
        {
            float scaled = n * .01f;
            switch (key)
            {
            case Mode: return DisplayMode_Change(n, 0, 0);
            case Resolution: return Resize(step);
            case FPSLimit: return FPSLimit_Set(limits[n]);
            case ShadowQuality:
            {
                auto renderer = Field<uint8_t*>(viewport, 0x60);
                return ShadowResolution_Resize(renderer, n, SaveShadowLevel);
            }
            case SMAA: return Smaa_Set(n != 0);
            case TurnOffDistanceScale: return TurnOffDistance_Set(float(distances[n]));
            case Upscaler: return PathTracing_SetUpscaler(n);
            case UpscalerQuality: return PathTracing_SetUpscaleQuality(n);
            case Denoiser: return PathTracing_SetDenoiser(n != 0);
            case Sharpening: return PathTracing_SetSharpness(scaled);
            case Bounces: return PathTracing_SetBounces(n);
            case SamplesPerPixel: return PathTracing_SetSamples(n);
            case LightingMode: return PathTracing_SetLightingEmissive(n != 0);
            case TracedLightLevel: return PathTracing_SetLightLevel(n != 0);
            case Exposure: return PathTracing_SetExposure(scaled);
            case VolumetricFog: return PathTracing_SetFog(n != 0);
            case Relief: return PathTracing_SetRelief(n);
            case ReliefStepPixels: return PathTracing_SetReliefStepPixels(scaled);
            case ReliefTrianglePixels: return PathTracing_SetReliefTrianglePixels(scaled);
            default: break;
            }
            auto look = PathTracing_HdrSaved();
            switch (key)
            {
            case HDR: look.on = n != 0; break;
            case HDRPeakNits: look.peak = n ? float(300 + n * 100) : 0; break;
            case HDRPaperWhiteNits: look.paper = n ? float(70 + n * 10) : 0; break;
            case HDRInterfaceNits: look.ui = n ? float(70 + n * 10) : 0; break;
            case HDRHighlights: look.highlights = scaled; break;
            default: return WriteProperty(key, n);
            }
            return PathTracing_SetHdrLook(look);
        }

        POINT Pointer(POINT native)
        {
            if (!state.width || !state.height) return {-1, -1};
            const double scale = state.height / 480.0;
            const double left = (state.width - 640 * scale) / 2;
            return {LONG(std::lround((left + native.x * scale) * 1000 / state.width)),
                    MulDiv(native.y, 1000, 480)};
        }

        bool IsGraphics(uint32_t page)
        {
            return page == Crc32("P_DisplaySettings") || page == Crc32("P_DisplayAdvanced") ||
                page == Crc32("P_ShaderAdvanced") || page == Crc32("P_EnhancedGraphics") ||
                page == Crc32("P_EnhancedPathTracing") || page == Crc32("P_EnhancedHdr");
        }

        static_assert(int(PtFilesState::Missing) == int(TracingFiles::Missing) && int(PtFilesState::Present) == int(TracingFiles::Present) &&
            int(PtFilesState::Downloading) == int(TracingFiles::Downloading) && int(PtFilesState::Failed) == int(TracingFiles::Failed) &&
            int(PtFilesState::Done) == int(TracingFiles::Done));

        TracingFacts Facts()
        {
            return {PathTracing_Setting(), pt::Device::Active(), TracingFiles(PtFiles_Status().state)};
        }

        const char* PromptName(TracingPrompt prompt)
        {
            constexpr const char* names[] = {"none", "notice", "download", "progress", "retry", "restart"};
            return names[size_t(prompt)];
        }

        void Opened(TracingPrompt before)
        {
            if (tracing.open != before && tracing.open != TracingPrompt::None)
            {
                tracingModal.focused = 0;
                spdlog::info("GameUI: path tracing {} prompt opened", PromptName(tracing.open));
            }
        }

        void SaveTracing(bool enabled)
        {
            if (enabled && !pt::Device::Supported())
            {
                state.error = 1;
                spdlog::warn("GameUI: the selected GPU does not support path tracing");
                return;
            }

            state.error = !PathTracing_Set(enabled);
            state.values[PathTracing] = PathTracing_Setting();
            if (state.error)
            {
                spdlog::warn("GameUI: could not save PathTracing.Enabled={} to EnhancedSCCT.ini", int(enabled));
                return;
            }
            const auto before = tracing.open;
            tracing.saved(Facts());
            Opened(before);
        }

        void AnswerTracingPrompt(bool yes)
        {
            const auto prompt = tracing.open;
            const auto action = tracing.answer(yes);
            spdlog::info("GameUI: path tracing {} prompt {}", PromptName(prompt), yes ? "accepted" : "declined");
            switch (action)
            {
            case TracingAction::AcceptNotice:
                if (EnhancedGraphics_AcceptTracingNotice())
                    SaveTracing(true);
                else
                    state.error = 1;
                break;
            case TracingAction::StartDownload:
                PtFiles_StartDownload();
                Opened(TracingPrompt::None);
                break;
            case TracingAction::Restart:
                PtFiles_Restart();
                break;
            default:
                break;
            }
        }

        void TracingPromptInput(int key, POINT native)
        {
            switch (key)
            {
            case VK_LBUTTON:
            {
                const auto p = Pointer(native);
                const auto option = tracingOptionAt(p.x, p.y);
                if (option >= 0 && option < tracingOptions(tracing.open)) AnswerTracingPrompt(option == 0);
                break;
            }
            case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT:
                if (tracingOptions(tracing.open) == 2) tracingModal.focused = 1 - tracingModal.focused;
                break;
            case VK_RETURN: case 0xc8:
                AnswerTracingPrompt(tracingModal.focused == 0);
                break;
            case VK_ESCAPE: case VK_RBUTTON: case 0xc9: case 0xcf:
                AnswerTracingPrompt(false);
                break;
            }
        }

        void Change(int step)
        {
            auto& row = options[state.selected];
            if (!active(state, row.key)) return;
            auto& previous = state.values[row.key];
            const int value = advance(row, previous, step);
            if (row.key == PathTracing)
            {
                const auto before = tracing.open;
                if (tracing.toggle(value != 0, EnhancedGraphics_TracingNoticeAccepted()))
                    SaveTracing(value != 0);
                else
                    Opened(before);
                return;
            }
            state.error = !Apply(row.key, value, step);
            if (!state.error) previous = value;
            if (!state.error && row.key == LightingMode && PathTracing_LightingEmissiveAtStart() != (value != 0))
            {
                tracing.open = TracingPrompt::Restart;
                Opened(TracingPrompt::None);
            }
            spdlog::info("GameUI: graphics {} index {} applied {}", row.id, value, !state.error);
        }

        KeyResult Tab(unsigned index)
        {
            constexpr uint32_t tabs[] = {Crc32("B_Display"), Crc32("B_Controls"), Crc32("B_Sounds"), Crc32("B_Enhanced")};
            return index && index < std::size(tabs) && EnhancedPage::FocusTab(current, tabs[index])
                ? KeyResult::Activate : KeyResult::Handled;
        }

        // The hint bar's commands, the same on every settings tab: Save, Default, Back, Exit on the page's own buttons.
        KeyResult Command(unsigned command)
        {
            reread = command == 1;
            auto result = SettingsCommand(current, command);
            if (result == KeyResult::Handled) reread = false;
            return result;
        }

        KeyResult Click(POINT native)
        {
            auto [x, y] = Pointer(native);
            if (int command = ee::gameui::menu::settings::commandAt(float(x), float(y)); command >= 0)
                return Command(unsigned(command));
            if (x < 0 || x >= panelWidth) return KeyResult::Handled;
            if (y >= tabTop && y < tabBottom) return Tab(x * 4 / panelWidth);
            if (y >= groupTop && y < groupBottom)
                state.selected = adjacentGroup(state.selected, x < 390 ? -1 : 1);
            if (y < listTop || y >= 686) return KeyResult::Handled;
            auto group = options[state.selected].group;
            auto index = firstRow(group) + (y - listTop) / rowHeight;
            if (index < Count && options[index].group == group)
            {
                state.selected = index;
                if (x >= 250) Change(x < 327 ? -1 : 1);
            }
            return KeyResult::Handled;
        }
    }

    bool GraphicsSnapshot(ee_ui_layer& frame, uint8_t* view, uint8_t* page, bool negotiated)
    {
        if (!negotiated || !IsGraphics(frame.page) || !EnhancedPage::Resolve())
        {
            current = nullptr;
            tracing.open = TracingPrompt::None;
            return false;
        }
        auto owner = Field<uint8_t*>(view, 0x1f0);
        window = owner ? Field<HWND>(owner, 4) : nullptr;
        if (!window) return false;
        viewport = view;
        if (page != current)
        {
            current = page;
            state = {};
            tracing.open = TracingPrompt::None;
            const auto before = tracing.open;
            tracing.opened(Facts());
            Opened(before);
            if (frame.page == Crc32("P_EnhancedHdr")) state.selected = HDR;
            if (frame.page == Crc32("P_EnhancedPathTracing") || frame.page == Crc32("P_EnhancedGraphics"))
                state.selected = PathTracing;
            if (frame.page == Crc32("P_DisplayAdvanced") || frame.page == Crc32("P_ShaderAdvanced"))
                state.selected = ShaderModel;
            ReadProperties();
        }
        else if (reread)
            ReadProperties();
        reread = false;
        ReadRenderer();
        availability(state, pt::Device::Active(), PathTracing_ForcesGameSettings(), PathTracing_ReliefRunning());
        if (!pt::Device::Supported() && !state.values[PathTracing])
            state.disabled |= uint64_t(1) << PathTracing;
        if (PathTracing_HdrState() != PathTracingHdrState::Ready)
            for (auto& row : options)
                if (row.key >= HDR && !(row.key == HDR && state.values[HDR]))
                    state.disabled |= uint64_t(1) << row.key;
        if (frame.cursor_x != ee::gameui::menu::hiddenCursor)
        {
            auto cursor = Pointer({frame.cursor_x, frame.cursor_y});
            frame.cursor_x = int16_t(cursor.x);
            frame.cursor_y = int16_t(cursor.y);
        }
        frame.selection = int16_t(state.selected);
        frame.length = sizeof state;
        std::memcpy(frame.labels, &state, sizeof state);
        const auto before = tracing.open;
        tracing.tick(Facts());
        Opened(before);
        if (tracing.open != TracingPrompt::None)
        {
            EnhancedGraphics_TracingModal(tracing.open, tracingModal);
            std::memcpy(frame.labels + sizeof state, &tracingModal, sizeof tracingModal);
            frame.length += sizeof tracingModal;
        }
        return true;
    }

    KeyResult GraphicsKey(uint8_t* page, int key, POINT native)
    {
        if (!page || current != page || !IsGraphics(Field<uint32_t>(page, 0x14))) return KeyResult::Native;
        constexpr int directions[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};
        if (key >= 0x97 && key <= 0x9a) key = directions[key - 0x97];
        if (key >= 0xc4 && key <= 0xc7) key = directions[key - 0xc4];
        if (tracing.open != TracingPrompt::None)
        {
            TracingPromptInput(key, native);
            return KeyResult::Handled;
        }
        state.error = 0;
        switch (key)
        {
        case VK_LBUTTON: return Click(native);
        case VK_TAB: return Tab((GetKeyState(VK_SHIFT) & 0x8000) ? 3 : 1);
        case VK_F2: return Command(0);
        case VK_F3: return Command(1);
        case VK_F4: return Command(3);
        case VK_UP: state.selected = (state.selected + Count - 1) % Count; break;
        case VK_DOWN: state.selected = (state.selected + 1) % Count; break;
        case VK_PRIOR: state.selected = adjacentGroup(state.selected, -1); break;
        case VK_NEXT: state.selected = adjacentGroup(state.selected, 1); break;
        case VK_LEFT: Change(-1); break;
        case VK_RIGHT: case VK_RETURN: case 0xc8: Change(1); break;
        default: return KeyResult::Native;
        }
        return KeyResult::Handled;
    }
}

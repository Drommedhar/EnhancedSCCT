#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "pt_emit_editor.hpp"
#include "pt_emit_settings.hpp"
#include "pt_fog_editor.hpp"
#include "pt_ocean_editor.hpp"
#include "pt_level_settings.hpp"
#include "pt_material_overrides.hpp"
#include "pt_scene.hpp"
#include "raw_input.hpp"

#include <imgui.h>
#include <backends/imgui_impl_dx9.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <map>
#include <utility>

namespace
{
    using pt::Backend::EmitLamp;
    using pt::EmitSettings::Value;
    using Clock = std::chrono::steady_clock;

    // Test: 1 opens the editor once the level's lamps are known, goes to the nearest lit lamp and triples its material's
    // strength; 2 saves that too. Every step goes to the log.
    Config::Value editorTest("PathTracingDev", "EmissiveEditorTest", 0);

    bool isOpen = false;
    bool flying = false;        // the right mouse button is held: the game has the input, the camera flies
    bool holding = false;       // this editor holds the game's input (GameInput::Hold)
    bool tapped = false;
    IDirect3DDevice9* boundDevice = nullptr;
    HWND window = nullptr;
    Clock::time_point lastFrame{};
    float fontHeight = 0.0f;
    char filter[64] = "";
    bool fogTabShown = false;
    bool showSilent = true;
    std::string status;
    Clock::time_point statusUntil{};

    // A left click on the view, off the editor's windows: the point the surface pick reads from then on (the screen's
    // middle without one), what stands there (the traced surface, and the game's glow, beam and particle draws that
    // cover the point), and the row of a list it showed
    struct Hit
    {
        std::string material;
        pt::Float3  at{};
        float       away = 0.0f;
        bool        effect = false;   // one of the game's effect draws; else the traced surface
    };
    bool marked = false;
    float markX = 0.5f, markY = 0.5f;
    int markFrames = 0;
    bool markOpen = false;            // its answers are still on their way (the pick's a few frames, the draws' one)
    std::vector<Hit> markHits;        // nearest first
    std::string focusMaterial, focusLamp;   // the Lamps tab's row the click showed
    bool focusScroll = false;
    int selectTab = 0;                // 1 Lamps, 2 Fog: selected once

    ImGuiKey KeyOf(WPARAM vk)
    {
        if (vk >= '0' && vk <= '9')
            return static_cast<ImGuiKey>(ImGuiKey_0 + (vk - '0'));
        if (vk >= 'A' && vk <= 'Z')
            return static_cast<ImGuiKey>(ImGuiKey_A + (vk - 'A'));
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
            return static_cast<ImGuiKey>(ImGuiKey_Keypad0 + (vk - VK_NUMPAD0));
        switch (vk)
        {
        case VK_TAB: return ImGuiKey_Tab;
        case VK_LEFT: return ImGuiKey_LeftArrow;
        case VK_RIGHT: return ImGuiKey_RightArrow;
        case VK_UP: return ImGuiKey_UpArrow;
        case VK_DOWN: return ImGuiKey_DownArrow;
        case VK_PRIOR: return ImGuiKey_PageUp;
        case VK_NEXT: return ImGuiKey_PageDown;
        case VK_HOME: return ImGuiKey_Home;
        case VK_END: return ImGuiKey_End;
        case VK_INSERT: return ImGuiKey_Insert;
        case VK_DELETE: return ImGuiKey_Delete;
        case VK_BACK: return ImGuiKey_Backspace;
        case VK_SPACE: return ImGuiKey_Space;
        case VK_RETURN: return ImGuiKey_Enter;
        case VK_ESCAPE: return ImGuiKey_Escape;
        case VK_OEM_COMMA: return ImGuiKey_Comma;
        case VK_OEM_PERIOD: return ImGuiKey_Period;
        case VK_OEM_MINUS: return ImGuiKey_Minus;
        case VK_DECIMAL: return ImGuiKey_KeypadDecimal;
        case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return ImGuiKey_LeftShift;
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return ImGuiKey_LeftCtrl;
        default: return ImGuiKey_None;
        }
    }

    void SetOpen(bool on)
    {
        isOpen = on;
        flying = false;
        marked = false;
        markOpen = false;
        markHits.clear();
        spdlog::info("PtEmitEditor: {}", on ? "opened" : "closed");
    }

    // The game window's messages, before the game: F9 opens and closes the editor; while it is open (and the camera is
    // not flown) the keyboard and the mouse are its own
    bool Tap(HWND, UINT message, WPARAM wParam, LPARAM lParam)
    {
        if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && wParam == VK_F9)
        {
            if (!(lParam & 0x40000000) && (pt::Lights::EmissiveSurfaceLights() || pt::FogEditor::Enabled() || pt::OceanEditor::Enabled()))
                SetOpen(!isOpen);
            return true;
        }
        if (!isOpen || flying || !ImGui::GetCurrentContext())
            return false;
        ImGuiIO& io = ImGui::GetIO();
        switch (message)
        {
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN:
        case WM_RBUTTONUP: case WM_RBUTTONDBLCLK: case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN: case WM_XBUTTONUP:
            return true;   // read each frame instead (DrawFrame)
        case WM_MOUSEWHEEL:
            io.AddMouseWheelEvent(0.0f, static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
            return true;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP:
        {
            const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            if (down && wParam == VK_ESCAPE && !io.WantTextInput)
            {
                SetOpen(false);
                return true;
            }
            if (const ImGuiKey key = KeyOf(wParam); key != ImGuiKey_None)
                io.AddKeyEvent(key, down);
            // A release goes on to the game too: a key it had down when the editor opened does not stay down
            return down;
        }
        case WM_CHAR:
            if (wParam >= 32 && wParam < 0x10000)
                io.AddInputCharacterUTF16(static_cast<ImWchar16>(wParam));
            return true;
        default:
            return false;
        }
    }

    void Hold(bool on)
    {
        if (holding != on)
        {
            holding = on;
            GameInput::Hold(on);
        }
    }

    bool Bind(IDirect3DDevice9* device, float height)
    {
        if (boundDevice == device && ImGui::GetCurrentContext())
            return true;
        if (ImGui::GetCurrentContext())
        {
            if (boundDevice)
                ImGui_ImplDX9_Shutdown();
            ImGui::DestroyContext();
        }
        boundDevice = nullptr;
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.BackendPlatformName = "EnhancedSCCT";
        // A text face at the screen's size, the built-in one where Windows has none
        fontHeight = std::clamp(std::round(height / 1080.0f * 17.0f), 13.0f, 40.0f);
        char windows[MAX_PATH]{};
        bool loaded = false;
        if (GetWindowsDirectoryA(windows, MAX_PATH))
        {
            const auto face = std::filesystem::path(windows) / "Fonts" / "segoeui.ttf";
            std::error_code ec;
            if (std::filesystem::exists(face, ec))
                loaded = io.Fonts->AddFontFromFileTTF(face.string().c_str(), fontHeight) != nullptr;
        }
        if (!loaded)
        {
            io.Fonts->AddFontDefault();
            io.FontGlobalScale = std::max(1.0f, std::floor(fontHeight / 13.0f));
        }
        ImGui::StyleColorsDark();
        ImGuiStyle& style = ImGui::GetStyle();
        style.ScaleAllSizes(fontHeight / 15.0f);
        style.WindowRounding = 4.0f;
        style.Colors[ImGuiCol_WindowBg].w = 0.88f;
        if (!ImGui_ImplDX9_Init(device))
        {
            ImGui::DestroyContext();
            spdlog::warn("PtEmitEditor: Dear ImGui's Direct3D 9 renderer could not start");
            return false;
        }
        boundDevice = device;
        D3DDEVICE_CREATION_PARAMETERS created{};
        window = GameInput::Window();
        if (!window && SUCCEEDED(device->GetCreationParameters(&created)))
            window = created.hFocusWindow;
        spdlog::info("PtEmitEditor: Dear ImGui {} up, text {} pixels ({})", IMGUI_VERSION, fontHeight, loaded ? "Segoe UI" : "built in");
        return true;
    }

    void Say(std::string text)
    {
        spdlog::info("PtEmitEditor: {}", text);
        status = std::move(text);
        statusUntil = Clock::now() + std::chrono::seconds(4);
    }

    float Luminance(const pt::Float3& c)
    {
        return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
    }

    // A light's colour (luminance 1) as a colour to show and pick: its largest part 1
    std::array<float, 3> Shown(const pt::Float3& c)
    {
        const float most = std::max({ c.x, c.y, c.z, 1e-4f });
        return { c.x / most, c.y / most, c.z / most };
    }

    void GoTo(const EmitLamp& lamp, const pt::Float3& eye)
    {
        if (pt::Lights::FlyTo(lamp.position, eye))
            Say(fmt::format("Sam flies by {} ({:.0f} {:.0f} {:.0f}); hold the right mouse button to move and look", lamp.material,
                lamp.position.x, lamp.position.y, lamp.position.z));
        else
            Say("the game did not move Sam there (see the log)");
    }

    // The strength, beam and colour of an entry (a material's, or one lamp's own); true when it changed. shown: the lamp
    // whose values stand in where the entry gives none
    bool EditValue(Value& value, const EmitLamp& shown, bool lampsOwn)
    {
        bool changed = false;
        bool emits = !(value.emits && !*value.emits);
        if (ImGui::Checkbox("sends light", &emits))
        {
            value.emits = emits ? std::optional<bool>() : std::optional<bool>(false);
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton(lampsOwn ? "as its material" : "as by default"))
        {
            value = {};
            return true;
        }
        if (!emits)
            return changed;
        float strength = value.strength ? *value.strength : shown.fallback;
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::SetNextItemWidth(width * 0.55f);
        bool moved = ImGui::SliderFloat("##strength", &strength, 0.0f, 60.0f, "%.3f", ImGuiSliderFlags_Logarithmic);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(width * 0.2f);
        moved |= ImGui::InputFloat("strength", &strength, 0.0f, 0.0f, "%.3f");
        if (moved)
        {
            value.strength = std::clamp(strength, 0.0f, 1000.0f);
            changed = true;
        }
        if (!value.strength)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(default)");
        }
        // 180: all around (its own entry where the lamp would be a spot's cone by default)
        float beam = value.beam > 0.0f ? value.beam : shown.beam > 0.0f ? shown.beam : 180.0f;
        ImGui::SetNextItemWidth(width * 0.55f);
        bool turned = ImGui::SliderFloat("##beam", &beam, 1.0f, 180.0f, beam < 179.5f ? "%.0f deg" : "all around");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(width * 0.2f);
        turned |= ImGui::InputFloat("beam", &beam, 0.0f, 0.0f, "%.0f");
        if (turned)
        {
            value.beam = std::clamp(beam, 1.0f, 180.0f);
            changed = true;
        }
        if (value.beam <= 0.0f)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(default)");
        }
        bool own = value.colour.has_value();
        if (ImGui::Checkbox("own colour", &own))
        {
            value.colour = own ? std::optional(Shown(shown.surface)) : std::nullopt;
            changed = true;
        }
        ImGui::SameLine();
        std::array<float, 3> colour = value.colour ? *value.colour : Shown(shown.colour);
        if (ImGui::ColorEdit3("##colour", colour.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_Float) && own)
        {
            if (colour[0] + colour[1] + colour[2] > 0.0f)
                value.colour = colour;
            changed = true;
        }
        if (!own)
        {
            ImGui::SameLine();
            ImGui::TextDisabled(shown.named && shown.surface.x + shown.surface.y + shown.surface.z <= 0.0f ? "(white)" : "(its surface's)");
        }
        // How much it lights the volumetric fog (its entry's "fog"): times what it would, after FogLightMax and past it
        float fog = value.fog ? *value.fog : 1.0f;
        ImGui::SetNextItemWidth(width * 0.55f);
        bool fogged = ImGui::SliderFloat("##fog", &fog, 0.0f, 10.0f, fog > 0.0f ? "x %.2f" : "none", ImGuiSliderFlags_Logarithmic);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(width * 0.2f);
        fogged |= ImGui::InputFloat("in the fog", &fog, 0.0f, 0.0f, "%.2f");
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("how much it lights the volumetric fog, times what it would:\n"
                "0 leaves the fog around it dark, above 1 it may pass the level's FogLightMax.\n"
                "Its light on surfaces stays as it is");
        if (fogged)
        {
            value.fog = std::clamp(fog, 0.0f, 1000.0f);
            changed = true;
        }
        if (!value.fog)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("(default 1)");
        }
        // A particle material's: its systems burn all the time, and light whether the game draws them or not
        if (shown.particle && !lampsOwn)
        {
            if (ImGui::Checkbox("steady", &value.steady))
                changed = true;
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("a flame that burns all the time: each of its systems lights while the game runs it,\n"
                    "in view or not. Off: its particles light only while the game draws them (sparks, a blast)");
        }
        // One light inside the mesh, which shadows it: a cut-out shell casts its shapes
        else if (!shown.particle)
        {
            if (ImGui::Checkbox("light inside its mesh", &value.inside))
                changed = true;
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("one light in the middle of the mesh, and the mesh shadows it:\n"
                    "a lamp's cut-out shell casts its shapes on the walls");
        }
        return changed;
    }

    struct Group
    {
        std::vector<const EmitLamp*> lamps;
        float nearest = 1e30f;
    };

    // Names, whatever their case
    bool Same(const std::string& a, const std::string& b)
    {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y)
            { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
    }

    float Between(const pt::Float3& a, const pt::Float3& b)
    {
        const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    void Mark(float x, float y)
    {
        marked = true;
        markX = std::clamp(x, 0.0f, 1.0f);
        markY = std::clamp(y, 0.0f, 1.0f);
        markFrames = 0;
        markOpen = true;
        markHits.clear();
        pt::Capture::RequestEffectPick(markX, markY);
    }

    // A material's lamp nearest a point; null: the material has no lamp
    const EmitLamp* LampAt(const std::vector<EmitLamp>& lamps, const std::string& material, const pt::Float3& at)
    {
        const EmitLamp* found = nullptr;
        float best = FLT_MAX;
        for (const auto& lamp : lamps)
            if (Same(lamp.material, material))
                if (const float d = Between(lamp.position, at); d < best)
                {
                    best = d;
                    found = &lamp;
                }
        return found;
    }

    void ShowLamp(const EmitLamp& lamp)
    {
        focusMaterial = lamp.material;
        focusLamp = lamp.lamp;
        focusScroll = true;
        selectTab = 1;
        filter[0] = 0;
        showSilent = true;
    }

    void ShowSource(const std::string& material)
    {
        pt::FogEditor::Focus(material);
        selectTab = 2;
    }

    // The click's answers are in: its hits, the nearest first, and the row of the nearest that has one
    void Resolve(const std::vector<EmitLamp>& lamps, const pt::Float3& eye)
    {
        std::vector<pt::Capture::EffectHit> effects;
        if (!pt::Capture::EffectPick(effects))
            return;
        markOpen = false;
        markHits.clear();
        const pt::PickedSurface& picked = pt::MaterialOverrides::Picked();
        if (picked.valid && !picked.materialName.empty())
        {
            Hit hit;
            hit.material = picked.materialName;
            hit.at = { picked.at[0], picked.at[1], picked.at[2] };
            hit.away = picked.met ? Between(eye, hit.at) : FLT_MAX;
            markHits.push_back(std::move(hit));
        }
        for (const auto& e : effects)
        {
            // An unlit surface is traced too: the surface's hit stands for it
            if (!markHits.empty() && !markHits.front().effect && Same(markHits.front().material, e.material))
                continue;
            markHits.push_back({ e.material, e.at, Between(eye, e.at), true });
        }
        std::stable_sort(markHits.begin(), markHits.end(), [](const Hit& a, const Hit& b) { return a.away < b.away; });
        std::string list;
        for (const Hit& hit : markHits)
            list += fmt::format("\n    {} ({}), {:.0f} away at {:.0f} {:.0f} {:.0f}", hit.material, hit.effect ? "effect draw" : "surface",
                hit.away, hit.at.x, hit.at.y, hit.at.z);
        spdlog::info("PtEmitEditor: click at {:.3f} {:.3f}:{}", markX, markY, list.empty() ? std::string(" nothing") : list);

        const bool lighting = pt::Lights::EmissiveSurfaceLights();
        if (lighting)
            for (const Hit& hit : markHits)
                if (const EmitLamp* lamp = LampAt(lamps, hit.material, hit.at))
                {
                    ShowLamp(*lamp);
                    spdlog::info("PtEmitEditor: click shows lamp {}@{}", lamp->material, lamp->lamp);
                    Say("clicked " + lamp->material + ": its lamp " + lamp->lamp + " is marked below");
                    return;
                }
        if (pt::FogEditor::Enabled())
            for (const Hit& hit : markHits)
                if (hit.effect)
                {
                    ShowSource(hit.material);
                    spdlog::info("PtEmitEditor: click shows fog source {}", hit.material);
                    Say("clicked " + hit.material + ": marked in the Fog tab's sources");
                    return;
                }
        if (markHits.empty())
            Say("nothing there");
        else
        {
            if (lighting)
                selectTab = 1;
            Say("clicked " + markHits.front().material + (lighting ? ": no lamp yet (make it one on the Lamps tab)" : ": no entry of its own"));
        }
    }

    void Window(const std::vector<EmitLamp>& lamps, const pt::Float3& eye, float width, float height)
    {
        const auto distance = [&](const EmitLamp& l)
        {
            const float dx = l.position.x - eye.x, dy = l.position.y - eye.y, dz = l.position.z - eye.z;
            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };
        std::map<std::string, Group> byMaterial;
        for (const auto& lamp : lamps)
        {
            if (!showSilent && (lamp.silenced || lamp.level <= 0.0f))
                continue;
            if (filter[0])
            {
                const auto has = [&](const std::string& text)
                {
                    return std::search(text.begin(), text.end(), filter, filter + strlen(filter), [](char a, char b)
                        { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); }) != text.end();
                };
                if (!has(lamp.material) && !has(lamp.lamp))
                    continue;
            }
            Group& group = byMaterial[lamp.material];
            group.lamps.push_back(&lamp);
            group.nearest = std::min(group.nearest, distance(lamp));
        }
        std::vector<std::pair<const std::string*, Group*>> groups;
        for (auto& [material, group] : byMaterial)
        {
            std::sort(group.lamps.begin(), group.lamps.end(), [&](const EmitLamp* a, const EmitLamp* b) { return distance(*a) < distance(*b); });
            groups.emplace_back(&material, &group);
        }
        std::sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.second->nearest < b.second->nearest; });

        ImGui::SetNextWindowPos({ width * 0.015f, height * 0.03f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ std::max(width * 0.3f, fontHeight * 30.0f), height * 0.8f }, ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Path tracing (F9)", nullptr, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::End();
            return;
        }
        const std::string& map = pt::LevelSettings::Map();
        ImGui::Text("%s", map.empty() ? "?" : map.c_str());
        ImGui::TextDisabled("F9 closes. Hold the right mouse button to move and look.");
        ImGui::TextDisabled("Click a lamp, a beam or a glow in the view to find its entry.");
        // One save for both tabs: the lamps' entries and the fog's values
        const bool unsaved = pt::EmitSettings::Unsaved() || pt::LevelSettings::HasUnsaved();
        ImGui::BeginDisabled(!unsaved);
        if (ImGui::Button(unsaved ? "Save to the level's ini" : "Saved"))
        {
            const bool lampsSaved = pt::EmitSettings::Save();
            const bool fogSaved = pt::LevelSettings::SaveUnsaved();
            Say(lampsSaved && fogSaved ? "saved into [" + map + "] of EnhancedSCCT_PathTracing.ini" : "not saved: see the log");
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!pt::Lights::FlyingOn());
        if (ImGui::Button("Put Sam back"))
            Say(pt::Lights::FlyBack() ? "Sam stands where he stood" : "the game's player was not found");
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Freeze / unfreeze the level"))
            Say(pt::Lights::FreezeLevel() ? "PlayersOnly switched" : "the game's player was not found");
        if (Clock::now() < statusUntil)
            ImGui::TextColored({ 1.0f, 0.85f, 0.4f, 1.0f }, "%s", status.c_str());
        // The click's mark on the view, and what stands there: each with the lists it has a row in
        if (marked)
        {
            const ImVec2 at{ markX * width, markY * height };
            ImGui::GetForegroundDrawList()->AddCircle(at, 8.0f, 0xC0FFFFFF);
            ImGui::GetForegroundDrawList()->AddLine({ at.x - 12.0f, at.y }, { at.x + 12.0f, at.y }, 0xC0FFFFFF);
            ImGui::GetForegroundDrawList()->AddLine({ at.x, at.y - 12.0f }, { at.x, at.y + 12.0f }, 0xC0FFFFFF);
            ImGui::Separator();
            if (markOpen)
                ImGui::TextDisabled("At your click: ...");
            else if (markHits.empty())
                ImGui::TextDisabled("At your click: nothing");
            else
            {
                ImGui::TextDisabled("At your click, the nearest first:");
                for (size_t i = 0; i < markHits.size(); ++i)
                {
                    const Hit& hit = markHits[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("%s", hit.material.c_str());
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", hit.effect ? "glow, beam or particle" : "surface");
                    if (pt::Lights::EmissiveSurfaceLights())
                        if (const EmitLamp* lamp = LampAt(lamps, hit.material, hit.at))
                        {
                            ImGui::SameLine();
                            if (ImGui::SmallButton("in Lamps"))
                                ShowLamp(*lamp);
                        }
                    if (hit.effect && pt::FogEditor::Enabled())
                    {
                        ImGui::SameLine();
                        if (ImGui::SmallButton("in Fog sources"))
                            ShowSource(hit.material);
                    }
                    ImGui::PopID();
                }
            }
        }
        if (!ImGui::BeginTabBar("tabs"))
        {
            ImGui::End();
            return;
        }
        // The tab a click asked for, shown once
        const int wanted = std::exchange(selectTab, 0);
        if (pt::FogEditor::Enabled())
        {
            // The fog test shows its tab from the start
            const ImGuiTabItemFlags select = (pt::FogEditor::TestWantsTab() && !fogTabShown) || wanted == 2 ? ImGuiTabItemFlags_SetSelected : 0;
            if (ImGui::BeginTabItem("Fog", nullptr, select))
            {
                fogTabShown = true;
                pt::FogEditor::Tab(eye, fontHeight, [](std::string text) { Say(std::move(text)); });
                ImGui::EndTabItem();
            }
        }
        if (pt::OceanEditor::Enabled() && ImGui::BeginTabItem("Ocean"))
        {
            pt::OceanEditor::Tab(fontHeight);
            ImGui::EndTabItem();
        }
        if (!pt::Lights::EmissiveSurfaceLights() || !ImGui::BeginTabItem("Lamps", nullptr, wanted == 1 ? ImGuiTabItemFlags_SetSelected : 0))
        {
            ImGui::EndTabBar();
            ImGui::End();
            return;
        }
        ImGui::Text("%zu lamps of %zu materials", lamps.size(), byMaterial.size());
        ImGui::SetNextItemWidth(fontHeight * 12.0f);
        ImGui::InputTextWithHint("##filter", "filter by name", filter, sizeof(filter));
        ImGui::SameLine();
        ImGui::Checkbox("lamps that are off", &showSilent);
        // The surface at the screen's middle (the cross), or at the click's mark: a lamp the game lit with a light alone
        // has no glowing surface, and is made a lamp here by its material's name
        {
            if (!marked)
            {
                ImGui::GetForegroundDrawList()->AddLine({ width * 0.5f - 9.0f, height * 0.5f }, { width * 0.5f + 9.0f, height * 0.5f }, 0xC0FFFFFF);
                ImGui::GetForegroundDrawList()->AddLine({ width * 0.5f, height * 0.5f - 9.0f }, { width * 0.5f, height * 0.5f + 9.0f }, 0xC0FFFFFF);
            }
            const char* where = marked ? "At your click" : "At the cross";
            const pt::PickedSurface& picked = pt::MaterialOverrides::Picked();
            ImGui::Separator();
            if (!picked.valid || picked.materialName.empty())
                ImGui::TextDisabled("%s: nothing (look at or click a lamp that sends no light to make it one)", where);
            else
            {
                const Value entry = pt::EmitSettings::Own(picked.materialName);
                ImGui::Text("%s: %s%s", where, picked.materialName.c_str(), entry.Given() ? "   *" : "");
                ImGui::BeginDisabled(entry.Lights());
                if (ImGui::SmallButton("make it a lamp"))
                {
                    Value value = entry;
                    value.emits.reset();
                    value.strength = pt::EmitSettings::Default().lamp;
                    pt::EmitSettings::Set(picked.materialName, {}, value);
                    Say("every mesh of " + picked.materialName + " is a lamp now: set its strength and colour below");
                }
                ImGui::SameLine();
                if (ImGui::SmallButton("...with its light inside (the mesh shadows it)"))
                {
                    Value value = entry;
                    value.emits.reset();
                    value.strength = pt::EmitSettings::Default().lamp;
                    value.inside = true;
                    pt::EmitSettings::Set(picked.materialName, {}, value);
                    Say("every mesh of " + picked.materialName + " has a light inside now: set its strength and colour below");
                }
                ImGui::EndDisabled();
            }
        }
        ImGui::Separator();
        ImGui::BeginChild("lamps");
        for (const auto& [material, group] : groups)
        {
            const EmitLamp& first = *group->lamps.front();
            const Value given = pt::EmitSettings::Own(*material);
            ImGui::PushID(material->c_str());
            const auto swatch = Shown(first.colour);
            ImGui::ColorButton("##swatch", { swatch[0], swatch[1], swatch[2], 1.0f },
                ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoPicker, { fontHeight * 0.8f, fontHeight * 0.8f });
            ImGui::SameLine();
            // The group of the row a click showed opens, and is scrolled to
            const bool focusGroup = !focusMaterial.empty() && *material == focusMaterial;
            if (focusGroup && focusScroll)
                ImGui::SetNextItemOpen(true);
            // The nearest material's lamps are shown from the start
            const bool opened = ImGui::TreeNodeEx("##group",
                ImGuiTreeNodeFlags_SpanAvailWidth | (material == groups.front().first ? ImGuiTreeNodeFlags_DefaultOpen : 0),
                "%s   %zu, nearest %.0f%s%s",
                material->c_str(), group->lamps.size(), group->nearest, given.Given() ? "   *" : "",
                first.inside ? "   light inside" : first.named ? "   lamp by its name" : first.particle ? "   particles" : first.unlit ? "   unlit" : "");
            if (opened)
            {
                Value value = given;
                if (EditValue(value, first, false))
                    pt::EmitSettings::Set(*material, {}, value);
                ImGui::Spacing();
                for (const EmitLamp* lamp : group->lamps)
                {
                    ImGui::PushID(lamp->lamp.c_str());
                    if (ImGui::SmallButton("go to"))
                        GoTo(*lamp, eye);
                    ImGui::SameLine();
                    const char* state = lamp->silenced ? "off by its value" : lamp->level <= 0.0f ? "switched off" :
                        lamp->level < 1.0f ? "flickers" : "lit";
                    bool own = lamp->own;
                    // The lamp a click showed: scrolled to once, its line marked until the next click
                    const bool focusRow = focusGroup && lamp->lamp == focusLamp;
                    if (focusRow && focusScroll)
                    {
                        ImGui::SetScrollHereY(0.3f);
                        focusScroll = false;
                    }
                    if (focusRow)
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{ 1.0f, 0.85f, 0.4f, 1.0f });
                    if (lamp->passing)
                    {
                        ImGui::Text("%s   %.0f away, %s, sends %.3f", lamp->lamp.c_str(), distance(*lamp), state, lamp->strength);
                        if (focusRow)
                            ImGui::PopStyleColor();
                    }
                    else
                    {
                        if (ImGui::Checkbox("##own", &own))
                        {
                            Value ownValue;
                            if (own)
                            {
                                ownValue = given;
                                ownValue.strength = lamp->strength;
                            }
                            pt::EmitSettings::Set(*material, lamp->lamp, ownValue);
                        }
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip("a value of this lamp's own");
                        ImGui::SameLine();
                        ImGui::Text("%s   %.0f away, %s, sends %.3f", lamp->lamp.c_str(), distance(*lamp), state, lamp->strength);
                        if (focusRow)
                            ImGui::PopStyleColor();
                        if (lamp->own)
                        {
                            ImGui::Indent();
                            Value ownValue = pt::EmitSettings::Own(*material, lamp->lamp);
                            if (EditValue(ownValue, *lamp, true))
                                pt::EmitSettings::Set(*material, lamp->lamp, ownValue);
                            ImGui::Unindent();
                        }
                    }
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::EndTabItem();
        ImGui::EndTabBar();
        ImGui::End();
    }

    // PathTracingDev.EmissiveEditorTest: the editor's steps without a hand on the mouse
    void Test(const std::vector<EmitLamp>& lamps, const pt::Float3& eye)
    {
        static int step = 0;
        static uint32_t frames = 0;
        static std::string material;
        if (editorTest == 0 || lamps.empty())
            return;
        ++frames;
        // 3: where the view is, twice a second
        if (editorTest >= 3 && frames % 30 == 0)
            spdlog::info("PtEmitEditor test: view {:.0f} {:.0f} {:.0f}, Sam {}", eye.x, eye.y, eye.z,
                pt::Lights::FlyingOn() ? "flies" : "walks");
        if (step > 3)
            return;
        const EmitLamp* nearest = nullptr;
        float best = 1e30f;
        for (const auto& lamp : lamps)
        {
            const float dx = lamp.position.x - eye.x, dy = lamp.position.y - eye.y, dz = lamp.position.z - eye.z;
            const float d = dx * dx + dy * dy + dz * dz;
            if (lamp.lights > 0 && !lamp.particle && !lamp.passing && lamp.fallback > 0.5f && d < best)
            {
                best = d;
                nearest = &lamp;
            }
        }
        // 5: the nearest lamp is switched off by the game's own script; what it sends then is logged
        if (editorTest == 5)
        {
            static int stage = 0;
            static std::string name;
            if (stage == 0 && frames > 120 && nearest)
            {
                name = nearest->lamp;
                material = nearest->material;
                spdlog::info("PtEmitEditor test: nearest lamp {}@{}, {:.0f} away, sends {:.3f}, level {:.2f}, {} lights", material, name,
                    std::sqrt(best), nearest->strength, nearest->level, nearest->lights);
                for (const auto& [function, said] : { std::pair{ L"TurnOff", "TurnOff" }, std::pair{ L"DestroyObject", "DestroyObject" },
                         std::pair{ L"Destruct", "Destruct" } })
                {
                    const bool called = pt::Lights::TestCallFixture(name, function);
                    spdlog::info("PtEmitEditor test: {} of {}: {}", said, name, called ? "called" : "not found");
                    if (called)
                        break;
                }
                stage = 1;
                frames = 0;
            }
            else if (stage == 1 && frames > 60)
            {
                for (const auto& lamp : lamps)
                    if (lamp.material == material && lamp.lamp == name)
                        spdlog::info("PtEmitEditor test: {}@{} now at level {:.2f}, {} lights", material, name, lamp.level, lamp.lights);
                stage = 2;
            }
            return;
        }
        if (step == 0 && frames > 120 && nearest)
        {
            SetOpen(true);
            material = nearest->material;
            spdlog::info("PtEmitEditor test: nearest lamp {}@{}, {:.0f} away, sends {:.3f}", nearest->material, nearest->lamp,
                std::sqrt(best), nearest->strength);
            GoTo(*nearest, eye);
            step = 1;
            frames = 0;
        }
        else if (step == 1 && frames > 90)
        {
            spdlog::info("PtEmitEditor test: Sam {}, the camera at {:.0f} {:.0f} {:.0f}", pt::Lights::FlyingOn() ? "flies" : "walks",
                eye.x, eye.y, eye.z);
            for (const auto& lamp : lamps)
                if (lamp.material == material)
                {
                    Value value = pt::EmitSettings::Own(material);
                    value.strength = lamp.fallback * 3.0f;
                    pt::EmitSettings::Set(material, {}, value);
                    spdlog::info("PtEmitEditor test: {} set to {:.3f} (it had {:.3f})", material, *value.strength, lamp.strength);
                    break;
                }
            step = 2;
            frames = 0;
        }
        else if (step == 2 && frames > 30)
        {
            for (const auto& lamp : lamps)
                if (lamp.material == material)
                {
                    spdlog::info("PtEmitEditor test: {} now sends {:.3f}, its material's value {}", material, lamp.strength,
                        lamp.given ? "given" : "not given");
                    break;
                }
            if (editorTest == 2)
                spdlog::info("PtEmitEditor test: save {}", pt::EmitSettings::Save() ? "done" : "failed");
            // 3: the editor closes, so that the keys the test holds next fly Sam; 4: he is put back first
            if (editorTest >= 4)
                spdlog::info("PtEmitEditor test: put back {}", pt::Lights::FlyBack() ? "done" : "failed");
            if (editorTest >= 3)
                SetOpen(false);
            step = 4;
        }
    }

    void DrawFrame(IDirect3DDevice9* device, const D3DVIEWPORT9& vp, const std::vector<EmitLamp>& lamps, const pt::Float3& eye)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = { static_cast<float>(vp.Width), static_cast<float>(vp.Height) };
        const auto now = Clock::now();
        io.DeltaTime = lastFrame.time_since_epoch().count() ?
            std::clamp(std::chrono::duration<float>(now - lastFrame).count(), 1e-4f, 0.25f) : 1.0f / 60.0f;
        lastFrame = now;

        const bool focused = !window || GetForegroundWindow() == window;
        const auto down = [&](int vk) { return focused && (GetAsyncKeyState(vk) & 0x8000) != 0; };
        // The right mouse button, pressed off the editor's windows, flies the camera for as long as it is held
        const bool right = down(VK_RBUTTON);
        if (!flying && right && !io.WantCaptureMouse)
            flying = true;
        else if (flying && !right)
            flying = false;
        Hold(!flying);
        io.MouseDrawCursor = !flying;
        if (flying || !focused)
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        else
        {
            POINT p{};
            RECT client{};
            if (window && GetCursorPos(&p) && ScreenToClient(window, &p) && GetClientRect(window, &client) &&
                client.right > client.left && client.bottom > client.top)
                io.AddMousePosEvent(static_cast<float>(p.x) * vp.Width / static_cast<float>(client.right - client.left),
                    static_cast<float>(p.y) * vp.Height / static_cast<float>(client.bottom - client.top));
            io.AddMouseButtonEvent(0, down(VK_LBUTTON));
            io.AddMouseButtonEvent(1, right);
            io.AddMouseButtonEvent(2, down(VK_MBUTTON));
        }
        io.AddKeyEvent(ImGuiMod_Ctrl, down(VK_CONTROL));
        io.AddKeyEvent(ImGuiMod_Shift, down(VK_SHIFT));

        ImGui_ImplDX9_NewFrame();
        ImGui::NewFrame();
        // Flying, the pick is back at the screen's middle; a left click on the view marks its point
        if (flying)
        {
            marked = false;
            markOpen = false;
            markHits.clear();
        }
        else if (focused && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.WantCaptureMouse && io.DisplaySize.x > 0.0f && io.DisplaySize.y > 0.0f)
            Mark(io.MousePos.x / io.DisplaySize.x, io.MousePos.y / io.DisplaySize.y);
        // The surface pick's answer is a few frames behind its point
        if (markOpen && ++markFrames >= 8)
            Resolve(lamps, eye);
        Window(lamps, eye, static_cast<float>(vp.Width), static_cast<float>(vp.Height));
        ImGui::EndFrame();
        ImGui::Render();
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
    }
}

bool pt::EmitEditor::PickPoint(float& x, float& y)
{
    if (!isOpen || !marked)
        return false;
    x = markX;
    y = markY;
    return true;
}

bool pt::EmitEditor::Open()
{
    return isOpen;
}

void pt::EmitEditor::OnDeviceLost()
{
    if (boundDevice && ImGui::GetCurrentContext())
        ImGui_ImplDX9_InvalidateDeviceObjects();
}

void pt::EmitEditor::Draw(IDirect3DDevice9* device)
{
    if (!tapped)
    {
        tapped = true;
        GameInput::SetTap(&Tap);
    }
    const bool lighting = Lights::EmissiveSurfaceLights();
    const bool fog = FogEditor::Enabled();
    if (isOpen && !lighting && !fog && !OceanEditor::Enabled())
        SetOpen(false);
    const auto& lamps = Backend::EmitLamps();
    const Float3 eye = Capture::Current().camera.position;
    if (lighting)
        Test(lamps, eye);
    if (fog)
        FogEditor::Test([](bool on) { SetOpen(on); });
    D3DVIEWPORT9 vp{};
    if (!isOpen || !device || FAILED(device->GetViewport(&vp)) || vp.Width < 320 || vp.Height < 200 ||
        !Bind(device, static_cast<float>(vp.Height)))
    {
        Hold(false);
        return;
    }
    DrawFrame(device, vp, lamps, eye);
}

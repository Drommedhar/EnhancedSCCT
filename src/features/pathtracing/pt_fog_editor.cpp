#include "stdafx.h"
#include "config.hpp"
#include "pathtracing.hpp"
#include "pt_fog_editor.hpp"
#include "pt_level_settings.hpp"
#include "pt_volume_fog.hpp"
#include "pt_zones.hpp"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <sstream>

namespace
{
    Config::Value bPtFogEditor("PathTracingDev", "FogEditor", 1);
    Config::Value fogEditorTest("PathTracingDev", "FogEditorTest", 0);

    enum class Kind { Number, Toggle, Colour };

    // A Fog* key as the tab shows it: its range, the code's value where nothing gives one (pt_volume_fog.cpp Level)
    struct FogKey
    {
        const char* key;
        const char* label;
        Kind        kind;
        float       low, high, builtIn;
        bool        logarithmic;
        const char* format;
        bool        levelOnly;
        const char* tip;
    };

    constexpr FogKey Keys[] = {
        { "FogEnabled", "fog", Kind::Toggle, 0, 1, 1, false, "", false, "the volumetric fog here at all" },
        { "FogDensity", "density", Kind::Number, 0, 2, 0, true, "%.4f", false,
          "extinction per 1000 units: how thick the fog is. Unset: from the game's fog here" },
        { "FogDensityScale", "density x", Kind::Number, 0, 10, 1, true, "%.3f", false, "times the density, the game's or the value above" },
        { "FogHeightFalloff", "height falloff", Kind::Number, 0, 20000, 0, true, "%.0f", false,
          "the height above the base over which the fog thins to 1/e; 0: even through the level" },
        { "FogBaseHeight", "base height", Kind::Number, -20000, 20000, 0, false, "%.0f", false, "the world height the falloff starts at" },
        { "FogAnisotropy", "anisotropy", Kind::Number, -0.95f, 0.95f, 0.3f, false, "%.2f", false,
          "how much the fog scatters light forward (towards the camera from a light ahead), -1..1" },
        { "FogColour", "colour", Kind::Colour, 0, 255, 0, false, "", false,
          "the light that reaches the fog from everywhere (R G B, the game's gamma). Unset: the game's fog colour" },
        { "FogAmbient", "ambient x", Kind::Number, 0, 10, 1, true, "%.3f", false, "times that light" },
        { "FogLights", "lights x", Kind::Number, 0, 10, 1, true, "%.3f", false, "times the scene's lights in the fog (beams, glows)" },
        { "FogLightMax", "light at most", Kind::Number, 0, 4, 0, true, "%.3f", false,
          "the most light one light gives a point of the fog (a lamp's own \"fog\" factor may pass it); 0: no limit" },
        { "FogLightFalloff", "light falloff from", Kind::Number, 0, 10000, 100, true, "%.0f", false,
          "the distance past which a light's light in the fog falls off as real light does (1 / d^2)" },
        { "FogRange", "range", Kind::Number, 500, 100000, 20000, true, "%.0f", true,
          "the farthest view depth the fog reaches (the level's alone: a zone's would start the fog over at each portal)" },
        { "FogNoiseAmount", "noise", Kind::Number, 0, 1, 0, false, "%.2f", false, "how much the density varies about its mean, 0..1" },
        { "FogNoiseSize", "noise size", Kind::Number, 10, 20000, 600, true, "%.0f", false, "the patches' size, units" },
        { "FogNoiseSpeed", "noise speed", Kind::Number, 0, 1000, 40, true, "%.0f", false, "how fast they drift, units a second" },
        { "FogZoneBlend", "zone blend", Kind::Number, 0, 2000, 200, true, "%.0f", false,
          "how far this zone's fog and the next zone's blend into each other at a portal, units each side; 0: a hard cut" },
    };

    // The scope: -1 the whole level, else a zone's number; followCamera keeps it on the camera's zone
    int scope = -1;
    bool followCamera = true;

    std::string Number(float v)
    {
        std::string s = std::format("{:.4f}", v);
        while (!s.empty() && s.back() == '0')
            s.pop_back();
        if (!s.empty() && s.back() == '.')
            s.pop_back();
        return s.empty() || s == "-0" ? "0" : s;
    }

    float GammaOf(float linear)
    {
        linear = std::clamp(linear, 0.0f, 1.0f);
        return linear <= 0.0031308f ? linear * 12.92f : 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
    }

    struct Source
    {
        std::optional<std::string> text;
        const char* from = "";
    };

    // Where a key's value comes from at the scope: the zone's own, the level's, [Default]'s, or nothing
    Source Find(const FogKey& k, const pt::Zones::Zone* zone)
    {
        using namespace pt::LevelSettings;
        if (zone && !k.levelOnly)
            if (auto v = OwnKey(std::string(k.key) + "@" + zone->key))
                return { v, "this zone's" };
        if (auto v = OwnKey(k.key))
            return { v, "the level's" };
        if (auto v = DefaultKey(k.key))
            return { v, "[Default]'s" };
        return { std::nullopt, k.kind == Kind::Number && std::string_view(k.key) == "FogDensity" ? "the game's" :
            k.kind == Kind::Colour ? "the game's" : "built in" };
    }

    float Parse(const std::optional<std::string>& text, float otherwise)
    {
        if (!text)
            return otherwise;
        char* end = nullptr;
        const float v = std::strtof(text->c_str(), &end);
        return end != text->c_str() && std::isfinite(v) ? v : otherwise;
    }

    // One key's row: its control, where its value comes from, and a button that takes the scope's own value out
    void Row(const FogKey& k, const pt::Zones::Zone* zone, float width)
    {
        const bool atZone = zone && !k.levelOnly;
        const std::string name = atZone ? std::string(k.key) + "@" + zone->key : std::string(k.key);
        const Source source = Find(k, zone);
        const bool own = pt::LevelSettings::OwnKey(name).has_value();
        ImGui::PushID(k.key);
        std::optional<std::string> edited;
        if (k.kind == Kind::Toggle)
        {
            bool on = Parse(source.text, k.builtIn) != 0.0f;
            if (ImGui::Checkbox(k.label, &on))
                edited = on ? "1" : "0";
        }
        else if (k.kind == Kind::Colour)
        {
            float c[3]{};
            std::istringstream in(source.text.value_or(""));
            if (!(source.text && in >> c[0] >> c[1] >> c[2]))
            {
                const pt::Float3 game = pt::VolumeFog::LastGameColour();
                c[0] = GammaOf(game.x) * 255.0f;
                c[1] = GammaOf(game.y) * 255.0f;
                c[2] = GammaOf(game.z) * 255.0f;
            }
            float shown[3]{ c[0] / 255.0f, c[1] / 255.0f, c[2] / 255.0f };
            ImGui::SetNextItemWidth(width * 0.55f);
            if (ImGui::ColorEdit3(k.label, shown, ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_DisplayRGB))
                edited = std::format("{:.0f} {:.0f} {:.0f}", shown[0] * 255.0f, shown[1] * 255.0f, shown[2] * 255.0f);
        }
        else
        {
            const float otherwise = std::string_view(k.key) == "FogDensity" ? pt::VolumeFog::LastGameDensity() * 1000.0f : k.builtIn;
            float v = Parse(source.text, otherwise);
            ImGui::SetNextItemWidth(width * 0.4f);
            bool moved = ImGui::SliderFloat("##slider", &v, k.low, k.high, k.format,
                k.logarithmic ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(width * 0.16f);
            moved |= ImGui::InputFloat(k.label, &v, 0.0f, 0.0f, k.format);
            if (moved)
                edited = Number(v);
        }
        if (ImGui::IsItemHovered() && *k.tip)
            ImGui::SetTooltip("%s", k.tip);
        if (edited)
            pt::LevelSettings::SetUnsaved(name, edited);
        ImGui::SameLine();
        ImGui::TextDisabled("%s%s", source.from, pt::LevelSettings::IsUnsaved(name) ? " *" : "");
        if (own)
        {
            ImGui::SameLine();
            if (ImGui::SmallButton(atZone ? "as the level" : "unset"))
                pt::LevelSettings::SetUnsaved(name, std::nullopt);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip(atZone ? "take this zone's own value out: the level's stands here" :
                    "take the level's value out: [Default]'s, the game's or the code's stands");
        }
        ImGui::PopID();
    }

    // pt::FogEditor::Focus
    std::string focusSource;
    bool focusScroll = false;

    // The fog's sources (docs/PathTracing_Fog_Zones_Plan.md topic 3): every glow, particle and unlit material the game
    // drew in this level, each a source (FogSource.<material> = <density> [thickness <units>]), hidden only (FogHide or
    // FogSource. ... = hide) or drawn. The level's alone, as FogHide
    void SourcesList(float width)
    {
        ImGui::Separator();
        if (fogEditorTest != 0)
            ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (focusScroll)
            ImGui::SetNextItemOpen(true);
        if (!ImGui::CollapsingHeader("Fog sources: the game's beams, mist and smoke as fog"))
            return;
        const auto names = pt::VolumeFog::SeenMaterials();
        if (names.empty())
            ImGui::TextDisabled("none drawn in this level yet");
        for (const auto& name : names)
        {
            ImGui::PushID(name.c_str());
            const std::string key = "FogSource." + name;
            const auto text = pt::LevelSettings::OwnKey(key);
            const pt::VolumeFog::Source* source = pt::VolumeFog::SourceFor(name);
            bool on = text.has_value();
            if (ImGui::Checkbox("##source", &on))
                pt::LevelSettings::SetUnsaved(key, on ? std::optional<std::string>("0.5") : std::nullopt);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("a fog source: hidden, and where the game draws it its density adds to the fog");
            ImGui::SameLine();
            const bool hidden = pt::VolumeFog::Hides(name);
            // The row a click in the view showed (Focus): scrolled to once, marked until the next
            const bool focused = !focusSource.empty() && name.size() == focusSource.size() &&
                std::equal(name.begin(), name.end(), focusSource.begin(), [](char a, char b)
                    { return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b)); });
            if (focused && focusScroll)
            {
                ImGui::SetScrollHereY(0.3f);
                focusScroll = false;
            }
            if (focused)
                ImGui::TextColored({ 1.0f, 0.85f, 0.4f, 1.0f }, "%s", name.c_str());
            else
                ImGui::Text("%s", name.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("%s%s", !source ? (hidden ? "hidden (FogHide)" : "drawn") : source->hideOnly ? "hidden only" : "source",
                pt::LevelSettings::IsUnsaved(key) ? " *" : "");
            if (text && source && !source->hideOnly)
            {
                float density = source->density, thickness = source->thickness;
                ImGui::SetNextItemWidth(width * 0.3f);
                bool moved = ImGui::SliderFloat("density##d", &density, 0.0f, 10.0f, "%.3f", ImGuiSliderFlags_Logarithmic);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("extinction per 1000 units where it is, at full alpha (as FogDensity)");
                ImGui::SameLine();
                ImGui::SetNextItemWidth(width * 0.3f);
                moved |= ImGui::SliderFloat("thickness##t", &thickness, 0.0f, 500.0f, "%.0f");
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("a flat sheet's depth in units; 0: its own shape");
                if (moved)
                    pt::LevelSettings::SetUnsaved(key, thickness > 0.0f ? Number(density) + " thickness " + Number(thickness)
                                                                       : Number(density));
            }
            ImGui::PopID();
        }
    }

    // The test's steps (PathTracingDev.FogEditorTest)
    uint32_t testFrames = 0;
    int testStep = 0;
}

bool pt::FogEditor::Enabled()
{
    return bPtFogEditor != 0 && PathTracing_Fog();
}

bool pt::FogEditor::TestWantsTab()
{
    return fogEditorTest != 0;
}

void pt::FogEditor::Focus(const std::string& material)
{
    focusSource = material;
    focusScroll = true;
}

void pt::FogEditor::Tab(const Float3& eye, float fontHeight, const std::function<void(std::string)>& say)
{
    const auto& zones = pt::Zones::All();
    const int camera = pt::Zones::Camera();
    if (followCamera)
        scope = zones.empty() ? -1 : camera;
    const pt::Zones::Zone* cameraZone = pt::Zones::Find(camera);
    ImGui::Text("The camera is in zone %d: %s%s", camera, cameraZone ? cameraZone->key.c_str() : "?",
        cameraZone && cameraZone->interior ? " (interior)" : "");
    const VolumeFog::Values& now = VolumeFog::Last();
    ImGui::TextDisabled("Fog there now: %s, density %.4f per 1000 units", now.on ? "on" : "off", now.density * 1000.0f);

    // The scope: the whole level, or a zone
    bool level = scope < 0;
    if (ImGui::RadioButton("whole level", level))
    {
        scope = -1;
        followCamera = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("a zone", !level) && level)
        scope = camera;
    ImGui::SameLine();
    ImGui::Checkbox("the camera's zone", &followCamera);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("the zone shown follows the camera as it moves through the level");
    const pt::Zones::Zone* zone = scope >= 0 ? pt::Zones::Find(scope) : nullptr;
    if (scope >= 0)
    {
        ImGui::SetNextItemWidth(fontHeight * 16.0f);
        const std::string preview = zone ? std::format("{} {}{}", zone->number, zone->key, zone->interior ? " (interior)" : "") : "?";
        if (ImGui::BeginCombo("##zone", preview.c_str()))
        {
            for (const auto& z : zones)
            {
                // A zone with values of its own is marked
                bool given = false;
                for (const auto& k : Keys)
                    given |= !k.levelOnly && pt::LevelSettings::OwnKey(std::string(k.key) + "@" + z.key).has_value();
                const std::string label = std::format("{} {}{}{}", z.number, z.key, z.interior ? " (interior)" : "", given ? "   *" : "");
                if (ImGui::Selectable(label.c_str(), z.number == scope))
                {
                    scope = z.number;
                    followCamera = false;
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!zone || !zone->placed);
        if (ImGui::SmallButton("go to") && zone)
        {
            say(pt::Lights::FlyTo(zone->at, eye) ? std::format("Sam flies to {}'s ZoneInfo", zone->key) :
                std::string("the game did not move Sam there (see the log)"));
            followCamera = false;
        }
        ImGui::EndDisabled();
        if (zones.empty())
            ImGui::TextDisabled("the level's zones are not known: the level's values are edited");
    }
    ImGui::Separator();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("fogkeys");
    for (const auto& k : Keys)
        Row(k, zone, width);
    SourcesList(width);
    ImGui::EndChild();
}

void pt::FogEditor::Test(const std::function<void(bool)>& open)
{
    if (fogEditorTest == 0 || testStep > 2)
        return;
    ++testFrames;
    if (testStep == 0 && testFrames > 120)
    {
        open(true);
        spdlog::info("PtFogEditor test: opened on zone {} ({})", pt::Zones::Camera(),
            pt::Zones::Find(pt::Zones::Camera()) ? pt::Zones::Find(pt::Zones::Camera())->key : std::string("?"));
        testStep = 1;
        testFrames = 0;
    }
    else if (testStep == 1 && testFrames > 30)
    {
        if (fogEditorTest >= 2)
            if (const pt::Zones::Zone* z = pt::Zones::Find(pt::Zones::Camera()))
            {
                pt::LevelSettings::SetUnsaved("FogDensity@" + z->key, "0.5");
                spdlog::info("PtFogEditor test: FogDensity@{} = 0.5 (unsaved)", z->key);
            }
        testStep = 2;
        testFrames = 0;
    }
    else if (testStep == 2 && testFrames > 60)
    {
        spdlog::info("PtFogEditor test: the fog now {}, density {:.4f} per 1000 units", pt::VolumeFog::Last().on ? "on" : "off",
            pt::VolumeFog::Last().density * 1000.0f);
        std::string list;
        for (const auto& name : pt::VolumeFog::SeenMaterials())
        {
            const pt::VolumeFog::Source* source = pt::VolumeFog::SourceFor(name);
            list += std::format("\n    {}: {}", name, !source ? (pt::VolumeFog::Hides(name) ? "hidden (FogHide)" : "drawn")
                : source->hideOnly ? "hidden only" : std::format("source, density {} thickness {}", source->density, source->thickness));
        }
        spdlog::info("PtFogEditor test: the fog sources list:{}", list.empty() ? std::string(" empty") : list);
        if (fogEditorTest >= 3)
        {
            const bool saved = pt::LevelSettings::SaveUnsaved();
            const pt::Zones::Zone* z = pt::Zones::Find(pt::Zones::Camera());
            const auto back = z ? pt::LevelSettings::OwnKey("FogDensity@" + z->key) : std::nullopt;
            spdlog::info("PtFogEditor test: save {}; the file's [{}] now has FogDensity@{} = {}, {} unsaved", saved ? "done" : "failed",
                pt::LevelSettings::Map(), z ? z->key : std::string("?"), back.value_or("(none)"), pt::LevelSettings::HasUnsaved() ? "some" : "none");
        }
        testStep = 3;
    }
}

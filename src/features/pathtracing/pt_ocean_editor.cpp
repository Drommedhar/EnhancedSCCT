#include "stdafx.h"
#include "pt_ocean_editor.hpp"
#include "pt_level_settings.hpp"
#include "pt_ocean.hpp"

#include <imgui.h>

#include <cmath>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    // An Ocean* key as the tab shows it: its range, the code's value where nothing gives one (pt_ocean.hpp Values)
    struct OceanKey
    {
        const char* key;
        const char* label;
        float       low, high, builtIn;
        bool        logarithmic;
        const char* format;
        bool        onRelease;   // set when the control is let go: the coast map is made again for it
        bool        stepped;     // a number with step buttons, no slider (no range to give it)
        const char* tip;
    };

    struct Group
    {
        const char* title;
        std::vector<OceanKey> keys;
    };

    const std::vector<Group>& Groups()
    {
        static const std::vector<Group> groups = {
            { "The sea", {
                { "OceanLevel", "sea level", 0, 0, 0, false, "%.1f", true, true,
                  "the sea level, world z (units; 50 a metre). The coast is mapped again when it changes, a few seconds" },
            } },
            { "The shore", {
                { "OceanShoreWaves", "shore waves x", 0, 4, 1, false, "%.2f", false, false,
                  "the swell that comes in to the shore, times: higher waves at the beach, and a swash that runs further up it" },
                { "OceanShorePeriod", "period", 3, 20, 6.5f, false, "%.1f", false, false, "seconds from one wave to the next" },
                { "OceanSurfWidth", "surf width", 300, 3000, 1000, false, "%.0f", false, false,
                  "units off the shore over which the water is its own (simulated): wider, the waves break further out and "
                  "come to the beach lower; narrower, they come in whole and run high up it" },
                { "OceanSpray", "spray", 0, 10, 1, true, "%.2f", false, false, "the mist the waves throw up where they strike rock; 0 none" },
            } },
            { "The foam", {
                { "OceanFoam", "foam x", 0, 4, 1, false, "%.2f", false, false, "how much foam; 0 none" },
                { "OceanFoamLife", "life", 1, 20, 6, false, "%.1f", false, false, "seconds the surf's foam lasts on the water" },
                { "OceanWhitecaps", "whitecaps", 0, 1, 0.45f, false, "%.2f", false, false, "higher: more whitecaps on the open sea" },
                { "OceanFoamColour", "brightness", 0, 1, 0.6f, false, "%.2f", false, false, "the foam's albedo" },
                { "OceanFoamLight", "light x", 0, 16, 1, false, "%.2f", false, false,
                  "times the light the foam is lit by (a guess from the sky's mean): raise it where the foam stays dark" },
                { "OceanFoamFog", "fog's light x", 0, 4, 0, false, "%.2f", false, false,
                  "how much of the fog's light lights the foam too (1: as much as the sea mirrors of it); for a dark sky "
                  "with a bright fog, where foam lit by the sky alone is black" },
            } },
            { "The storm (the open sea)", {
                { "OceanWind", "wind", 0.5f, 60, 18, false, "%.1f", false, false, "the wind's speed, m/s" },
                { "OceanWindDirection", "wind to", -180, 180, 0, false, "%.0f", false, false, "degrees: where the waves run to" },
                { "OceanFetch", "fetch", 1, 2000, 80, true, "%.0f", false, false, "km of open sea the wind blows over" },
                { "OceanWaveHeight", "wave height x", 0, 5, 1, false, "%.2f", false, false, "times the waves' heights (the shore's too)" },
                { "OceanChoppiness", "choppiness", 0, 3, 1, false, "%.2f", false, false, "how far the crests lean and sharpen" },
                { "OceanSwell", "swell", 0, 3, 0.5f, false, "%.2f", false, false, "a swell's share of the heights" },
                { "OceanSwellDirection", "swell to", -180, 180, 0, false, "%.0f", false, false, "degrees; unset: the wind's" },
                { "OceanSpread", "spread", 1, 64, 4, true, "%.1f", false, false, "how close the waves keep to the wind's direction: higher is tidier" },
            } },
            { "The ship (a level with OceanVessel = 1)", {
                { "OceanShipSpeed", "speed", 0, 15, 6, false, "%.1f", false, false,
                  "m/s through the water (6 is about 12 knots): the sea streams aft past the ship at it; 0: the ship lies still" },
                { "OceanShipHeading", "heading", -180, 180, 0, false, "%.0f", true, false,
                  "degrees: the way the bow points (0 along +x, 90 along +y). The ship is mapped again when it changes" },
                { "OceanWake", "wake x", 0, 4, 1, false, "%.2f", false, false,
                  "the foam the ship leaves at its bow, along its sides and behind its stern, and its own waves; 0 none" },
                { "OceanWakeLife", "wake life", 1, 120, 30, false, "%.0f", false, false, "seconds the wake's foam lasts" },
            } },
            { "The seabed", {
                { "OceanSeabedDepth", "depth", 10, 60000, 3000, true, "%.0f", true, false,
                  "the ground's depth under the sea level where the level has none" },
                { "OceanShelfSlope", "shelf slope", 0.001f, 10, 1, true, "%.3f", true, false,
                  "how fast it falls from the shore to that depth (units down a unit out)" },
            } },
        };
        return groups;
    }

    // A control being moved whose key is set only when it is let go: its value until then
    std::unordered_map<std::string, float> held;

    std::string Number(float v)
    {
        std::string s = std::format("{:.4f}", v);
        while (!s.empty() && s.back() == '0')
            s.pop_back();
        if (!s.empty() && s.back() == '.')
            s.pop_back();
        return s.empty() || s == "-0" ? "0" : s;
    }

    void Row(const OceanKey& k, float width)
    {
        using namespace pt::LevelSettings;
        const std::string name = k.key;
        const std::optional<std::string> own = OwnKey(name);
        const std::optional<std::string> fallback = own ? std::nullopt : DefaultKey(name);
        const std::optional<std::string>& text = own ? own : fallback;
        const char* from = own ? "the level's" : fallback ? "[Default]'s" : "built in";
        // (the sea level has no value of the code's: the one in use, however it was found)
        float v = k.stepped ? pt::Ocean::Level().level : k.builtIn;
        if (text)
        {
            char* end = nullptr;
            const float parsed = std::strtof(text->c_str(), &end);
            if (end != text->c_str() && std::isfinite(parsed))
                v = parsed;
        }
        if (const auto it = held.find(name); it != held.end())
            v = it->second;
        ImGui::PushID(k.key);
        bool moved = false, let = false;
        if (k.stepped)
        {
            ImGui::SetNextItemWidth(width * 0.4f);
            moved = ImGui::InputFloat(k.label, &v, 5.0f, 25.0f, k.format);
            let = ImGui::IsItemDeactivatedAfterEdit();
            if (ImGui::IsItemHovered() && *k.tip)
                ImGui::SetTooltip("%s", k.tip);
        }
        else
        {
            ImGui::SetNextItemWidth(width * 0.4f);
            moved = ImGui::SliderFloat("##slider", &v, k.low, k.high, k.format, k.logarithmic ? ImGuiSliderFlags_Logarithmic : ImGuiSliderFlags_None);
            let = ImGui::IsItemDeactivatedAfterEdit();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(width * 0.16f);
            moved |= ImGui::InputFloat(k.label, &v, 0.0f, 0.0f, k.format);
            let |= ImGui::IsItemDeactivatedAfterEdit();
            if (ImGui::IsItemHovered() && *k.tip)
                ImGui::SetTooltip("%s", k.tip);
        }
        if (k.onRelease)
        {
            if (moved)
                held[name] = v;
            // (the step buttons: a click is the whole edit)
            if (let || (moved && k.stepped && !ImGui::IsItemActive()))
            {
                SetUnsaved(name, Number(v));
                held.erase(name);
            }
        }
        else if (moved)
            SetUnsaved(name, Number(v));
        ImGui::SameLine();
        ImGui::TextDisabled("%s%s", from, IsUnsaved(name) ? " *" : "");
        if (own)
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("unset"))
                SetUnsaved(name, std::nullopt);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("take the level's value out: [Default]'s or the code's stands");
        }
        ImGui::PopID();
    }
}

bool pt::OceanEditor::Enabled()
{
    return pt::Ocean::On();
}

void pt::OceanEditor::Tab(float fontHeight)
{
    const pt::Ocean::Values& v = pt::Ocean::Level();
    ImGui::TextDisabled("Sea level %s; %.0f units are a metre. * not saved yet", v.levelGiven ? std::format("{:.1f}", v.level).c_str() : "not given",
        pt::Ocean::UnitsPerMetre);
    ImGui::Separator();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::BeginChild("oceankeys");
    (void)fontHeight;
    for (const Group& group : Groups())
    {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (!ImGui::CollapsingHeader(group.title))
            continue;
        for (const OceanKey& k : group.keys)
            Row(k, width);
    }
    ImGui::EndChild();
}

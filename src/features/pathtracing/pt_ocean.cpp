#include "stdafx.h"
#include "pt_ocean.hpp"
#include "pt_level_settings.hpp"
#include "pt_volume_fog.hpp"
#include "config.hpp"
#include "scct_globals.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

// The ocean's switches and the level's values (docs/PathTracing_Ocean_Plan.md). Step 0: the level's sea and wave meshes
// and its splash sprites go away while it is on (OceanHide, OceanHideParticles); the ocean that replaces them comes next.

static Config::Value bPtOcean("PathTracing", "Ocean", 1);
// The shore's water near the camera is simulated (pt_ocean_surf.hlsl). 0: the shore's waves from their formula everywhere
static Config::Value bPtOceanSurf("PathTracingDev", "OceanSurf", 1);

namespace
{
    std::vector<std::string> NameList(const char* key)
    {
        std::vector<std::string> names;
        if (const auto text = pt::LevelSettings::Key(key))
        {
            std::istringstream in(*text);
            std::string name;
            while (std::getline(in, name, ','))
            {
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                if (!name.empty())
                {
                    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                    names.push_back(std::move(name));
                }
            }
        }
        return names;
    }

    std::string Lower(std::string_view text)
    {
        std::string out(text);
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return out;
    }

    // What a material is to the ocean, by name, per settings generation: 0 nothing, 1 a sprite it hides, 2 a mesh it hides
    struct Lookup
    {
        uint32_t generation = ~0u;
        bool on = false;
        std::unordered_map<std::string, int> byName;
        std::unordered_map<const void*, bool> byMaterial;   // the game's material objects (HidingDraw)
        std::unordered_set<const void*> particlesLogged;
    };
    Lookup lookup;

    int Kind(std::string_view material)
    {
        const pt::Ocean::Values& values = pt::Ocean::Level();
        if (lookup.generation != pt::LevelSettings::Generation() || lookup.on != pt::Ocean::On())
        {
            lookup.generation = pt::LevelSettings::Generation();
            lookup.on = pt::Ocean::On();
            lookup.byName.clear();
            lookup.byMaterial.clear();
            lookup.particlesLogged.clear();
        }
        if (!lookup.on || material.empty())
            return 0;
        auto [it, added] = lookup.byName.try_emplace(std::string(material), 0);
        if (added)
        {
            const std::string name = Lower(material);
            if (std::find(values.hide.begin(), values.hide.end(), name) != values.hide.end())
                it->second = 2;
            else if (std::find(values.hideParticles.begin(), values.hideParticles.end(), name) != values.hideParticles.end())
                it->second = 1;
        }
        return it->second;
    }
}

const pt::Ocean::Values& pt::Ocean::Level()
{
    static Values values;
    static uint32_t generation = ~0u, unsaved = ~0u;
    // (the editor's values not yet in the file too: pt_ocean_editor.cpp)
    if (generation == LevelSettings::Generation() && unsaved == LevelSettings::UnsavedGeneration())
        return values;
    const bool file = generation != LevelSettings::Generation();
    generation = LevelSettings::Generation();
    unsaved = LevelSettings::UnsavedGeneration();
    values = Values{};
    const auto enabled = LevelSettings::Float("Ocean");
    values.enabled = enabled && *enabled != 0.0f;
    if (const auto level = LevelSettings::Float("OceanLevel"))
    {
        values.levelGiven = true;
        values.level = *level;
    }
    if (const auto depth = LevelSettings::Float("OceanSeabedDepth"))
        values.seabedDepth = std::clamp(*depth, 10.0f, 60000.0f);
    if (const auto slope = LevelSettings::Float("OceanShelfSlope"))
        values.shelfSlope = std::clamp(*slope, 0.001f, 10.0f);
    const auto number = [](const char* key, float fallback, float lo, float hi)
    {
        const auto v = LevelSettings::Float(key);
        return v ? std::clamp(*v, lo, hi) : fallback;
    };
    values.wind = number("OceanWind", values.wind, 0.5f, 60.0f);
    values.windDirection = number("OceanWindDirection", values.windDirection, -3600.0f, 3600.0f);
    values.fetch = number("OceanFetch", values.fetch, 1.0f, 2000.0f);
    values.waveHeight = number("OceanWaveHeight", values.waveHeight, 0.0f, 20.0f);
    values.choppiness = number("OceanChoppiness", values.choppiness, 0.0f, 3.0f);
    values.swell = number("OceanSwell", values.swell, 0.0f, 10.0f);
    values.swellDirection = number("OceanSwellDirection", values.windDirection, -3600.0f, 3600.0f);
    values.spread = number("OceanSpread", values.spread, 1.0f, 64.0f);
    values.shoreWaves = number("OceanShoreWaves", values.shoreWaves, 0.0f, 10.0f);
    values.shorePeriod = number("OceanShorePeriod", values.shorePeriod, 2.0f, 30.0f);
    values.surfWidth = number("OceanSurfWidth", values.surfWidth, 100.0f, 5000.0f);
    values.foamLife = number("OceanFoamLife", values.foamLife, 0.5f, 60.0f);
    values.foam = number("OceanFoam", values.foam, 0.0f, 4.0f);
    values.whitecaps = number("OceanWhitecaps", values.whitecaps, 0.0f, 1.0f);
    values.foamColour = number("OceanFoamColour", values.foamColour, 0.0f, 1.0f);
    values.foamLight = number("OceanFoamLight", values.foamLight, 0.0f, 16.0f);
    values.foamFog = number("OceanFoamFog", values.foamFog, 0.0f, 4.0f);
    values.spray = number("OceanSpray", values.spray, 0.0f, 10.0f);
    const auto vessel = LevelSettings::Float("OceanVessel");
    values.vessel = vessel && *vessel != 0.0f;
    values.shipSpeed = number("OceanShipSpeed", values.shipSpeed, 0.0f, 30.0f);
    values.shipHeading = number("OceanShipHeading", values.shipHeading, -3600.0f, 3600.0f);
    values.wake = number("OceanWake", values.wake, 0.0f, 4.0f);
    values.wakeLife = number("OceanWakeLife", values.wakeLife, 1.0f, 120.0f);
    values.hide = NameList("OceanHide");
    values.hideParticles = NameList("OceanHideParticles");
    if (values.enabled && file)
    {
        spdlog::info("PtLevelSettings: map {}: the ocean{}, sea level {}, {} meshes and {} sprite materials hidden in its place",
            LevelSettings::Map().empty() ? "?" : LevelSettings::Map(), bPtOcean != 0 ? "" : " (off: PathTracing.Ocean = 0)",
            values.levelGiven ? fmt::format("{:.1f}", values.level) : std::string("not given"), values.hide.size(), values.hideParticles.size());
        if (values.vessel)
            spdlog::info("PtLevelSettings: map {}: a ship at sea (OceanVessel), {:.1f} m/s heading {:.0f} degrees, wake x{:.2f} lasting {:.0f} s",
                LevelSettings::Map().empty() ? "?" : LevelSettings::Map(), values.shipSpeed, values.shipHeading, values.wake, values.wakeLife);
    }
    return values;
}

bool pt::Ocean::On()
{
    return bPtOcean != 0 && Level().enabled;
}

bool pt::Ocean::Surf()
{
    return bPtOceanSurf != 0;
}

double pt::Ocean::Seconds()
{
    constexpr ptrdiff_t Engine_Client = 0x44, Client_Viewports = 0x2C, Viewport_Actor = 0x30;   // pt_light_level.cpp
    constexpr ptrdiff_t Actor_Level = 0x78, Level_TimeSeconds = 0x430;                         // camera_shake.cpp
    const auto engine = static_cast<uint8_t*>(scct::GEngine);
    const auto client = engine ? *reinterpret_cast<uint8_t**>(engine + Engine_Client) : nullptr;
    const auto viewports = client ? *reinterpret_cast<uint8_t***>(client + Client_Viewports) : nullptr;
    const auto viewport = viewports ? viewports[0] : nullptr;
    const auto actor = viewport ? *reinterpret_cast<uint8_t**>(viewport + Viewport_Actor) : nullptr;
    const auto level = actor ? *reinterpret_cast<uint8_t**>(actor + Actor_Level) : nullptr;
    if (level)
        return *reinterpret_cast<const float*>(level + Level_TimeSeconds);
    return static_cast<double>(GetTickCount64()) * 0.001;
}

bool pt::Ocean::Hides(std::string_view material)
{
    return Kind(material) != 0;
}

bool pt::Ocean::HidesMesh(std::string_view material)
{
    return Kind(material) == 2;
}

bool pt::Ocean::HidingDraw(const void* passMaterial, bool particle, float x, float y, float z)
{
    Kind({});   // starts over on a new generation
    if (!lookup.on)
        return false;
    const auto hidden = [&](const void* material)
    {
        if (!material)
            return false;
        auto [it, added] = lookup.byMaterial.try_emplace(material, false);
        if (added)
        {
            it->second = Hides(pt::VolumeFog::MaterialName(material));
            if (it->second)
                spdlog::info("PtOcean: the game's {} is hidden (the ocean stands in its place)", pt::VolumeFog::MaterialName(material));
        }
        return it->second;
    };
    const bool hide = hidden(pt::VolumeFog::DrawingMaterial()) || hidden(passMaterial);
    if (particle && !hide && lookup.particlesLogged.insert(passMaterial).second)
    {
        const std::string name = passMaterial ? pt::VolumeFog::MaterialName(passMaterial) : std::string();
        spdlog::info("PtOcean: particle material {} drawn, first at {:.0f} {:.0f} {:.0f} (OceanHideParticles hides it)",
            name.empty() ? std::string("(unnamed)") : name, x, y, z);
    }
    return hide;
}

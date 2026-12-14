#pragma once

#include "pt_raster.hpp"
#include "pt_scene.hpp"

#include <string>
#include <string_view>
#include <vector>

// The volumetric fog's values for the level (pt_fog.hlsl): the Fog* keys of the level settings (pt_level_settings.hpp,
// plugins\EnhancedSCCT_PathTracing.ini); what a level leaves out comes from the game's own fog there.
namespace pt::VolumeFog
{
    struct Values
    {
        bool   on = false;
        float  density = 0.0f;         // extinction per unit
        float  heightFalloff = 0.0f;   // per unit above baseHeight, 0: even
        float  baseHeight = 0.0f;
        float  anisotropy = 0.3f;      // Henyey-Greenstein g
        Float3 light{};                // the light reaching the fog from everywhere, linear radiance
        float  lightScale = 1.0f;      // the scene's lights' light in the fog
        float  lightMax = 0.0f;        // one light's light at a point of the fog at most (linear), 0: any
        float  lightFalloff = 100.0f;  // past this distance a light's light in the fog falls off as 1 / d^2, 0: the game's
        float  nearDepth = 10.0f;      // the cells' view depths
        float  farDepth = 20000.0f;
        float  noiseAmount = 0.0f;     // the density's variation about its mean (pt_fog.hlsl Density), 0: even
        float  noiseSize = 600.0f;     // its patches' size, units
        float  noiseSpeed = 40.0f;     // their drift, units a second
    };

    // This frame's values: the level's, with the game's fog where it gives none
    Values Resolve(const Raster::Fog& gameFog, const Environment& env, const Float3& cameraPos);
    // Each zone's values for the fog's cells (pt_fog.hlsl ZoneFog), by zone number, made by Resolve where the zones
    // differ by place (PathTracingDev.FogZonesByPlace, with the level's BSP known); empty otherwise, and the camera's
    // values stand everywhere. Each row: extinction per unit (0 off), height falloff per unit, base height, anisotropy;
    // the light from everywhere (linear rgb), the lights' scale; noise amount, 1 / its size, its drift, the lights'
    // falloff distance; one light's light at most, how far the zone's fog blends into the next's (FogZoneBlend), zeros
    struct ZoneRow
    {
        float shape[4], light[4], noise[4], extra[4];
    };
    const std::vector<ZoneRow>& ZoneRows();
    // Two of them differ: the fog blends between zones (FogZoneBlend) only then
    bool ZoneRowsDiffer();
    // What Resolve gave last, and the game's fog it would fall back to there (the editor shows them where the level
    // gives no value)
    const Values& Last();
    float LastGameDensity();     // extinction per unit
    Float3 LastGameColour();     // linear
    // A draw of the game's that the fog stands in for (Hide = ..., material names): skipped while the fog is on
    bool Hides(std::string_view material);
    // A fog source (FogSource.<material> = <density> [thickness <units>], or = hide; docs/PathTracing_Fog_Zones_Plan.md
    // topic 3): hidden like FogHide's, and with PathTracingDev.FogSources its draws add their density to the fog
    struct Source
    {
        float density = 0.0f;     // extinction per 1000 units at full alpha, as FogDensity
        float thickness = 0.0f;   // a flat sheet's depth, units; 0: its own shape
        bool  hideOnly = false;   // "hide": hidden, no fog
    };
    const Source* SourceFor(std::string_view material);
    // Inside a hidden draw of a fog source that adds to the fog (PathTracingDev.FogSources on): its values; else null
    const Source* DrawingSource();
    // The candidates for the editor's list (F9, Fog): every material the hooked draws (glow, particle, unlit) drew in
    // this level, by name
    std::vector<std::string> SeenMaterials();
    // The render interface's draws of glow (34), particle (32) and unlit (26) materials, so their draws can be hidden
    void InstallHide(const uintptr_t* vtable);
    // The game is drawing a hidden material: its draws write nothing
    bool HidingDraw();
    // The material the game is drawing through one of those draws, null outside them
    const void* DrawingMaterial();
    // A material object's name, empty when it cannot be read
    std::string MaterialName(const void* material);
}

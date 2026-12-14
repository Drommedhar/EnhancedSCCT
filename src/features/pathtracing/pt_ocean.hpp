#pragma once

#include <string>
#include <string_view>
#include <vector>

// The tracer's ocean (docs/PathTracing_Ocean_Plan.md): one sea for the level, in place of the level's sea and wave meshes
// and their splash sprites. A level turns it on in EnhancedSCCT_PathTracing.ini (Ocean = 1, its section); the player's
// PathTracing.Ocean (default 1) turns it off everywhere.
namespace pt::Ocean
{
    // The level's values (its section over [Default])
    struct Values
    {
        bool  enabled = false;        // Ocean = 1
        bool  levelGiven = false;     // OceanLevel: the sea level, world z (the beach's water)
        float level = 0.0f;
        // OceanSeabedDepth: the ground's depth under the sea level where the level has none (outside it, holes under it)
        float seabedDepth = 3000.0f;
        // OceanShelfSlope: there, how fast it falls from the shore (units down a unit out) to that depth
        float shelfSlope = 1.0f;
        // The storm (pt_ocean_fft.hlsl): OceanWind, the wind's speed (m/s), OceanWindDirection (degrees, where the waves
        // run to), OceanFetch (km of open sea the wind blows over), OceanWaveHeight (the heights' scale), OceanChoppiness
        // (how far the crests lean and sharpen), OceanSwell (a swell's share of the heights), OceanSwellDirection,
        // OceanSpread (how close the wind's waves keep to its direction: higher is tidier)
        float wind = 18.0f, windDirection = 0.0f, fetch = 80.0f, waveHeight = 1.0f, choppiness = 1.0f;
        float swell = 0.5f, swellDirection = 0.0f, spread = 4.0f;
        // The swell at the shore (pt_ocean_shore.hlsli): OceanShoreWaves (its height's scale, 0 none), OceanShorePeriod
        // (seconds from one wave to the next)
        float shoreWaves = 1.0f, shorePeriod = 6.5f;
        // The surf (pt_ocean_surf.hlsl): OceanSurfWidth, the units off the shore over which the water is its own, held to
        // the swell past them (wider: the waves break further out and come in lower); OceanFoamLife, the seconds its
        // foam lasts
        float surfWidth = 1000.0f, foamLife = 6.0f;
        // The foam (pt_water.hlsli OceanFoam): OceanFoam (how much, 0 none), OceanWhitecaps (the share of its area the
        // open sea's surface folds to where whitecaps begin: higher, more of them), OceanFoamColour (its albedo)
        float foam = 1.0f, whitecaps = 0.45f, foamColour = 0.6f;
        // OceanFoamLight: times the light the foam is lit by. Its light is a guess (the ambient, the lights on the water,
        // a fifth of the sky's mean: pt_primary.hlsl FOAM_SKY, set at the lighthouse, where in full it outshone the
        // rock); under the cargo ship's moonlit sky that left foam hardly lighter than the water
        float foamLight = 1.0f;
        // OceanFoamFog: how much of the fog's light from everywhere lights the foam too (0 none, 1 as much of it as the
        // sea mirrors: a sky ray through the fog's whole depth). Under a black dome with a bright fog (the cargo ship)
        // that fog is what the sea shows, and foam lit by the dome alone was black on it
        float foamFog = 0.0f;
        // OceanSpray: how much mist the waves throw up where they strike rock and walls (pt_ocean_shore.hlsli), 0 none
        float spray = 1.0f;
        // OceanVessel = 1: the level is a ship at sea, not a coast (the cargo ship). The sea is left out inside the ship's
        // outline at the water's line (pt_ocean.hlsl ColumnCS: what the level has there, and what its walls shut off
        // from the open sea), the storm's waves come up to it whole, there is no shore's swell and no surf, and in
        // their place the ship's wake (pt_ocean_surf.hlsl WakeCS)
        bool  vessel = false;
        // ...under way: OceanShipSpeed (m/s through the water; 0: it lies still), OceanShipHeading (degrees: the way its
        // bow points, 0 along +x, 90 along +y). The sea streams past the other way (pt_ocean_fft.hlsl drift)
        float shipSpeed = 6.0f, shipHeading = 0.0f;
        // OceanWake: how much foam the ship leaves (at its bow, along its sides, behind its stern; 0 none) and how high
        // its waves stand; OceanWakeLife: the seconds that foam lasts
        float wake = 1.0f, wakeLife = 30.0f;
        // OceanHide: the level's sea and wave meshes (materials, comma separated): neither traced nor drawn by the game
        std::vector<std::string> hide;
        // OceanHideParticles: its splash sprites (materials): not drawn
        std::vector<std::string> hideParticles;
    };
    const Values& Level();

    bool On();   // PathTracing.Ocean and the level's Ocean
    bool Surf(); // PathTracingDev.OceanSurf: the shore's water near the camera is simulated

    // The level's clock (its TimeSeconds: it stops with the game, a timedemo plays it the same every time); the wall clock
    // without a level
    double Seconds();

    // World units a metre: as the own water's gravity has it (pt_water.hlsli WATER_GRAVITY 490 = 9.8 m/s^2)
    constexpr float UnitsPerMetre = 50.0f;

    // A material of OceanHide or OceanHideParticles while the ocean is on (its name, any case)
    bool Hides(std::string_view material);
    // ...of OceanHide alone: no ray meets it
    bool HidesMesh(std::string_view material);
    // The game's draw in progress is of such a material: the one of the material draw hooks (pt::VolumeFog::DrawingMaterial)
    // or of the material passes (pt::Material::ActiveObject, given: particles come only through those). It writes nothing.
    // The first draw of each particle material is logged while the ocean is on, with where it is (finding the sprites)
    bool HidingDraw(const void* passMaterial, bool particle, float x, float y, float z);
}

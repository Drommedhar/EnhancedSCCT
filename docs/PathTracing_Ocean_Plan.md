# Path tracing plan: a stormy ocean in place of the level's wave meshes

Status 2026-12-13: the user answered the questions (Decisions, below). Nothing built yet; the state before it is
committed first.

The user (2026-12-13): "We want a realistic stormy ocean with proper waves crashing onto the beach and the lighthouse
instead of all the different wave meshes with fake 2d animated sprites for splashes. [...] The new ocean mesh and shader
also need to render their own fake seabed, so the skybox that has some fake water at the bottom doesn't matter anymore."
"The beach is the target height and the lighthouse has the water a bit further down, which shouldn't matter."

Why: with `WholeLevel = 1` the lighthouse's sea meshes from all zones are traced at once. They lie at two heights, and the
open sea's mesh (`OceanWave_LGH`, never drawn from the beach) covers the shore water around the island
(`test_saves\lighthouse_water_levels`, `runs\water_20261213a`). Fixing the meshes one by one is not worth it: they are
going away.

## What the level has now (lighthouse)

* The open sea: `Ocean_LGH`, `OceanWave_LGH` (already traced as the level's deep water: `WaterMeshes`).
* The beach's wave meshes: `WaveBeach_Moss1_LGH`, `WaveBeach_Moss2_LGH`, `WaveBeachBase1_LGH`, `WaveBeachBase2_LGH`.
* The beach water and the caves: `Water_LGH`, `OceanWaveCave_LGH`, `WaterCave_LGH`, `RunWaterCave_LGH`.
* Pools and streams on land (`WaterBrown_LGH`, `RunningWater_LGH`): not the sea. They stay as they are.
* Splash sprites: the game's particles, drawn by the game over the traced image. Their materials still need to be found
  (step 0).
* The tracer's own water (`pt_water.hpp`, `pt_water.hlsl`): a flat plane per water mesh with summed small waves, a
  ripple grid around the camera (what moves through the water, the game's splashes), caustics, specks in the water.
  The ocean is built on it: its shading, absorption, caustics, ripples and specks carry over.

## The ocean

**Height.** One sea level for the level: the beach water's (`Water_LGH`). Around the lighthouse the water comes out a
little lower than the game's sea mesh; the user is fine with that. The level gives it: `OceanLevel` (world z), measured
in step 0.

**Waves.** A stormy sea from a wave spectrum (JONSWAP: wind speed, fetch, direction), computed each frame as FFT height
and sideways displacement (choppy crests, not round sine humps) in 3 sizes: long swells, waves, chop. It is animated by
the game's time, so a timedemo plays it the same every time.

**Geometry.** A grid around the camera, dense near and coarse far, its vertices displaced by a compute pass every frame
into a mesh with its own acceleration structure (rebuilt each frame). Every ray meets it: camera, reflections, shadows,
light through it, Sam's splash rings. The fine detail is in the normals, from the 3 FFT sizes per pixel. Past the grid a
flat ring with the same normals reaches to the horizon, so the sky box's painted water is covered.

**The coast map.** Once per level, spread over the first frames: rays straight down over the area around the level,
starting just above sea level (not from the sky, so cave roofs and overhangs do not count as land) give the ground
under the sea. From it come:
* the water's depth at each point,
* where the shore is and which way it faces,
* how open each spot is to the sea: a cave or a sheltered cove gets calmer water.

Outside the level's area the ground falls away to a set depth (`OceanSeabedDepth`).

**Seabed.** Where a ray through the water meets no level geometry (outside the level, or holes under the meshes), it meets
a seabed of the ocean's own: sand and rock from noise, at the coast map's depth, fading out in the deep water's
absorption.

**Waves at the shore.** The waves feel the bottom:
* In shallow water they get shorter and steeper, turn to face the shore, and break where they get too high for the depth.
* On the beach, breakers roll in and wash up the sand (swash), then run back.
* At rocks and the lighthouse's walls, waves strike and burst.

The waves are visual only. The game's water stays as it is for Sam: where he gets wet, splash sounds, and so on.

**Foam.** Whitecaps where the FFT crests fold over, a band of surf in the breaking zone, and foam left behind on the
water and on the wet sand after the swash, dying away over seconds. It is kept in a foam map around the camera, as the
ripple grid is.

**Spray.** Where breakers hit rocks and walls: bursts of spray mist put into the volumetric fog (the media volume the
game's fog effects already feed), rising and drifting with the wind and fading. Traced droplets come later if the mist
alone does not do it.

**Sam and the sea.** The ripple grid stays on top of the ocean near the camera: Sam wading, the game's splash events.

**What goes away.** Behind a switch, so it can be turned back on:
* the level's sea and wave meshes (`OceanHide`, a list of materials),
* the splash sprites (`OceanHideParticles`, a list of materials).

The game still draws them for itself; the tracer neither traces nor shows them.

## Settings

Per level, in `EnhancedSCCT_PathTracing.ini` under `[01_Lighthouse]`:

| Key | What it sets |
| --- | --- |
| `Ocean` | 1 to turn the ocean on |
| `OceanLevel` | the sea level |
| `OceanWind`, `OceanWindDirection` | the storm |
| `OceanWaveHeight`, `OceanChoppiness` | how high and how sharp the waves are |
| `OceanSwellDirection` | which way the long swells run |
| `OceanFoam`, `OceanSpray` | how much foam and spray |
| `OceanSeabedDepth` | how deep the ground falls outside the level |
| `OceanHide`, `OceanHideParticles` | what goes away |

The water's colour and absorption keep their keys (`WaterColour`, `WaterAbsorption`, ...).
`PathTracing.Ocean` is a player switch, default 1.

## Steps

Each step is shown to the user before the next one starts.

0. **Measure and hide.**
   * Log the sea and wave meshes' heights and the particle materials near the coast.
   * Hide the meshes and sprites behind the switches and look at the bare coast.
   * Set `OceanLevel` from `Water_LGH`.
1. **Coast map.** The rays down, a debug view of depth, shore and how open each spot is.
2. **Open ocean.** FFT, grid, acceleration structure, shading and seabed out to the horizon, all on the existing water
   shading.
3. **Shore.** Shallow-water waves, breakers on the beach and the swash, waves striking rocks and walls.
4. **Foam.** Whitecaps, surf, foam left behind.
5. **Spray.** Mist bursts in the fog volume.
6. **Sam and the sea.** The ripple grid and the game's splashes on the ocean.
7. **Tune, document and test.**
   * Per-level values, docs (`PathTracing.md`, `test_saves\README.md`).
   * Saves: `lighthouse_water_levels` and a beach save with waves running in, both with pan bursts.
   * Timing with the timedemo.

## Cost, roughly

| Part | Time |
| --- | --- |
| FFT, 3 sizes | about 0.2 ms |
| Grid and its acceleration structure | about 0.3 to 0.6 ms |
| Foam and spray | about 0.1 ms |
| Coast map | once per level, spread over frames |

What it adds to the tracing passes will be measured in step 2.

## Decisions (the user's answers, 2026-12-13)

| # | Decision | What changes in the plan |
| --- | --- | --- |
| Q1 | The ocean goes into the sea caves too | The cave water meshes (`OceanWaveCave_LGH`, `WaterCave_LGH`, `RunWaterCave_LGH` where it is the sea) go in `OceanHide`; the coast map's shelter calms the water in them |
| Q2 | The swash runs up over sand Sam walks on dry | The swash is not kept below the walkable ground; Sam stands in the film of water as it washes past |
| Q3 | Other levels with open sea get it too | After the lighthouse: cargo ship and Hokkaido, with their own values. On the cargo ship the ship gets a trail in the water that leaves waves as if it is under way (a wake: Kelvin wake waves and foam behind the hull, moving with the ship's heading and a set speed) |

# Path tracing plan: a stormy ocean in place of the level's wave meshes

Status 2026-12-14 (evening): the cargo ship's wake, after the user rejected the first one ("this is not even a trail
for a small paddle boat", with photos of ships under way; "no foam and splash and wave displacement on and from the
ship"; "can we stop these steep triangles on the hull? noticed this on rocks on lighthouse too"; "that strange pattern
is still there"). The foam was black there (lit by the sky's mean alone, under a black dome): `OceanFoamFog`. Then: a
white bow wave breaking into lace, a band of foam along the hull, the bow's wave as one ridge and spray bursts over
it; the Kelvin trains off (`WAKE_KELVIN`); the mesh calm at the hull and the piled water by place, not by the plates'
directions (the teeth on the water's line); the sea whole from outside the ship; land vertices beside water no
higher than that water (the shards at the lighthouse's rocks). Seen on `cargo_wake_trail`, `cargo_ocean_outside`
(frames and bursts), the hold and deck saves, and the two lighthouse shore saves (the beach as before). The user's
photos are the bar for the wake. Open: the stern's wash and trail have no save (the wake's grid reaches about 6000
units from the camera); whitecaps on the open sea round the ship are few; now and then a falling drip's sprite is a
black square over the foam; Hokkaido.

Status 2026-12-14 (afternoon): the cargo ship has the ocean (`OceanVessel`, docs/PathTracing.md, Ocean, "A ship at sea"):
sea level -3580, the sea streaming aft at 6 m/s. Seen on the user's flying save (`cargo_ocean_outside`) and from the
bow deck; the holds are as before. The ship's underside is not judged (the user: "there is no geo of the ship and the
water moves under the existing geo. No one will sit there"). Its first wake was rejected: see above.

Status 2026-12-14 (night): steps 0 to 5 built at the lighthouse; step 6 wired but not seen; step 7 partly done.
What each step came to is in docs/PathTracing.md, Ocean.

Status 2026-12-14 (day): step 3's shore was rejected by the user ("Thats not an ocean and shore, thats an alien
material"; then: "i want an realistic looking ocean with proper waves. Dont care how u do it but do it."). The water at
the shore near the camera is now simulated (`pt_ocean_surf.hlsl`, shallow-water equations, 1024 x 1024 cells of 12
units), with a simulated foam layer drawn through a lace pattern. What went wrong on the way, so it is not tried again:

* A sawtooth bore from a formula is a wall of water, whatever its face's width (`SHORE_BORE`, off, kept).
* The open sea's waves cut off by the depth alone over a steep seabed: a storm's crest at full height a few metres from
  flat water, a wall along the shore. They fade with the distance from the shore now (`OceanOpenWaves`), only the long
  ones (`OceanChop`: flat glass between the lines of foam otherwise).
* The simulation over the drawn seabed (`OceanShelfSlope` 1: 45 degrees): no surf, the swell strikes the shore whole and
  is thrown back, one slopping mass with foam on three quarters of it. It needs a bed that shelves gently (`SURF_SHELF`
  0.035), its own, not the drawn one. With it and a period of 6.5 s (9 s gave one line of breakers) two or three lines
  of broken water come in.
* The edge fed with the formula's swash (a sheet at one height near the shore): a ridge along every shore that fell
  outwards as one ring.
* Foam made by the surface's rise over a fixed rate: a swell's own rise trips it. It is the rise over the waves' speed
  there now (0.45 of it: a bore's face).
* A dry cell without water beside it given its ground's height as its surface: pillars of water inside rock.
* Foam as lines between Voronoi cells, unbent, at one size: a hexagon net, gravel when it covers the water.
* Foam lit by the sky's whole mean light at an albedo of 0.8: "way to bright" (the user). Measure it against the rock
  beside it in the frame: it was 4 times the rock on screen (14 times in light); it is 1.4 times now.
* The open sea's waves faded to nothing on an S curve over 50 m: "the transition between ocean and shore waves is to
  hard" (the user): a line some 30 m off the shore, rough grey sea outside it, dark smooth water inside.
* The foam's pattern made only once the coast map is: after a reset of the device the ocean is traced while the coast map
  is built again, its foam read the pattern's freed texture, and the device was removed (a page fault, in the timedemo's
  last seconds). It is made with the ocean's first surface, and there is no foam without it.

Status 2026-12-14 (afternoon): the shore line and the run-up. The user: "water needs to go higher up on the shore",
"a huge wave still just creates a small shoreline. it should reach higher based on that", "hm still not much", then "can
we raise the water level (or give me control over the water params in f9 menu anyway)": the F9 editor has an Ocean tab
for every `Ocean*` key (docs/PathTracing.md, Ocean). What kept the swash a hand wide, so it is not tried again:

* A dry cell higher than the water beside it shut: a tongue thinner than a cell's rise (4.2 units on this beach) stopped
  dead. A dry cell takes the speed of the wet face behind the front now (`SURF_CLIMB`). Giving the blocked face a speed
  of its own did nothing: it never had one to carry.
* The simulation's bed capped by the level's own ground: off the lighthouse's beach that is 27 to 80 units deep, and with
  a floor of 6 units the bores came in a hand high whatever else changed (run-up 35 units at most). The bed goes by the
  distance from the shore alone (`ShoreDepth`).
* The swell fed in only at the grid's edge: the shallow-water equations make every wave a shock that wears down on the
  100 m to the shore (crests 93 units out there, 5 to 20 at the sand). The water is held to the swell down to
  `OceanSurfWidth` from the shore. With that zone at 600 to 1500 units no wave broke before the beach.
* Foam made in the held water: bands of foam over all of it (56 to 66 % cover far out). The source is times one less the
  hold.
* The wide sheet drawn at full strength to its edge: plates, terraces and a dark toothed gap on the sand. It fades with
  its depth (`SURF_FILM`), and its foam hides only `FOAM_OVER_LAND` of the sand under it (foam darker than the sand it
  covered showed as dark veins).
* Ground half a unit to a unit over the sea level marked as "the rock's inside" (height exactly 0) in the coast map:
  white posts in the swash at 16 texels along the beach. Under a unit over the level it is land of that height
  (`ColumnCS`).
* Lower drag (0.005, 0.001): no change in the run-up.
* The coast map made again when the level's mesh count grew by a fiftieth, characters counted: soldiers coming into
  view took it from 1666 to 1706, the map was thrown away and the surf started over under the player (the user: "1 or 2
  rebuild of the shore line when moving around"). Meshes whose vertices are made each frame no longer count
  (pt_backend_scene.cpp, `madeEachFrame`); the whole demo then makes it once, from 1646 meshes.

* Meshes of a zone no portal joins to the level left in the scene for the rays that meet undrawn meshes: the OPSAT's 3D
  map (12 meshes, `TEX_MATERIAL`, zone 33 at 4260 4965 1225) hangs 2000 units over the sea north of the beach, the coast
  map's walk down took it for an island (417 texels of land), and in the surf's area the ocean's sheet stood up round it
  190 units high: pale spires and an arch at the horizon (the user's save `lighthouse_shore_artifact`: "some strange
  artifact near the shore"). No ray meets such a mesh now (`PathTracingDev.TraceApartZones`). `PathTracingDev.PickAt`
  named it: the pixels were the ocean's own mesh.
* Own water's mirror ray sent wherever the ripple's slope sends it: seen low over the water, a ripple's far side sends
  it down into the water, which is dark: dark blotches with hard edges all over the near sea (same save). It is turned
  back up as a second bounce off level water (`WATER_MIRROR_UP`, pt_primary.hlsl). Not the cause, tried first: the thin
  sheet's depth by a ray down to the real ground (`FILM_PROBE`, off) and the foam's pattern (`OceanFoam = 0`: no change);
  a tint by the sheet's state showed full-depth water everywhere in the view.

Not settled: seen from above the lighthouse rock 40 s after the surf starts, the surf is a broad dim band of foam, no
lines of breakers (the simulation's foam is there: a tenth of its cells more than half covered, in sheets along the
shores). The frame rate with the swell evaluated over the whole held zone each step: see Cost.

An offline copy of the simulation on the level's coast map (numpy, from `PathTracingDev.OceanCoastDump`) showed in
minutes what a game run each could not: `tools/pathtracing/dev/ocean_surf_proto.py` (the water) and
`ocean_foam_proto.py` (the foam's pattern, seen from above). Try the next change of its bed, its edge or its foam there
first.

* 0, 1: as planned.
* 2: the open sea, its seabed (its own mesh, wet sand, built once per coast map) and the horizon: the ocean writes its
  depth and a stencil bit after the composite, so the sky zone no longer draws over far ocean pixels (its painted sea is
  no longer hidden: it shows past the traced horizon). `OceanShelfSlope` default 1.0, not 0.1: 0.1 made shallows of 20 to
  60 units round the island, which killed its waves and showed a pale seabed.
* 3: the shore's swell, breakers, bores and swash (`pt_ocean_shore.hlsli`). The breaking face is drawn no shorter than two
  grid cells (else the crest's top was a staircase); the camera looks through the sheet where the swash has not come, so
  the water's edge is the water's line. The seabed under land lies as deep as the water beside it: at the island's rock
  the storm's troughs went under it and it stood through them as pale sawtooth patches.
* 4: foam lit by the ambient, the game's sky (its measured mean: the sky's statistics pass now runs whenever the ocean
  is on) and the lights on the water.
* 5: spray in the fog where waves strike steep ground. Faint at night: only where a light reaches the fog (at
  `OceanSpray = 10` the lighthouse's red lamps showed it round the island).
* 6: the ripple grid lies on the sea level when the ocean is the nearest water and its field is added to the ocean's
  slopes; not seen yet, no save has Sam in the sea.
* 7: docs, the two saves' pan bursts (`run_saves.ps1`, variant `pan`), timing below. Open: a beach save with Sam in the
  water, per-level values for cargo and Hokkaido (and the cargo wake).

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
| `OceanFetch`, `OceanSwell`, `OceanSpread` | how far the wind has blown, the swell's share and spread |
| `OceanShoreWaves`, `OceanShorePeriod` | how high the breakers are, seconds between them |
| `OceanFoam`, `OceanWhitecaps`, `OceanFoamColour`, `OceanSpray` | how much foam, how readily the crests foam, how white, how much spray |
| `OceanSeabedDepth`, `OceanShelfSlope` | how deep the ground falls outside the level, how steeply from the shore |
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

Measured 2026-12-14 with `test_saves/tools/bench_demo.ps1 -Only placed,placednoocean` (the whole lighthouse demo, placed lights, native, one run each; Sam's path identical in both): with the ocean 23.5 fps average (42.6 ms), 1% low 17.8; without it 25.1 fps (39.8 ms), 1% low 19.5. The ocean costs about 2.7 ms a frame over the demo, all of it together (FFT, grid and its acceleration structure, the shore, foam and spray, and the tracing passes meeting a sea out to the horizon in place of the level's few wave meshes). Raw results: `test_saves/runs/bench_ocean_20261214/`. Again in the afternoon with the run-up work in (the simulation's bed by shore distance, the water held to the swell outside the surf, the sheet's fade): with the ocean 23.3 fps average (42.9 ms), 1% low 17.7; without it 25.1 fps (39.8 ms), 1% low 19.3: about 3.1 ms, 0.4 ms more than in the morning, one run each (a run varies by about that much). Raw results: `test_saves/runs/bench_ocean_20261214b/`.

## Decisions (the user's answers, 2026-12-13)

| # | Decision | What changes in the plan |
| --- | --- | --- |
| Q1 | The ocean goes into the sea caves too | The cave water meshes (`OceanWaveCave_LGH`, `WaterCave_LGH`, `RunWaterCave_LGH` where it is the sea) go in `OceanHide`; the coast map's shelter calms the water in them |
| Q2 | The swash runs up over sand Sam walks on dry | The swash is not kept below the walkable ground; Sam stands in the film of water as it washes past |
| Q3 | Other levels with open sea get it too | After the lighthouse: cargo ship and Hokkaido, with their own values. On the cargo ship the ship gets a trail in the water that leaves waves as if it is under way (a wake: Kelvin wake waves and foam behind the hull, moving with the ship's heading and a set speed) |
| Q4 | The ocean has every feature of the traced water ("make sure the ocean uses all PT features like our simple water", 2026-12-14) | It is shaded by the own water's code, not a copy: refraction and absorption to what lies under it (the level or the own seabed), its caustics on what lies under it, the light it reflects onto what stands over it (WaterReflectedCaustics), the specks drifting in it, the ripple grid (Sam wading, the game's splashes) on top of its waves, Fresnel reflections through the reflection buffer, the rain's rings. Each step shows them on the ocean |

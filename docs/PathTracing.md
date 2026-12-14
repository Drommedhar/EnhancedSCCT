# DX12 path tracing in EnhancedSCCT

## Architecture

Path Tracing is an opt-in DX12 renderer for the main gameplay view. The Advanced display page saves the setting in `EnhancedSCCT.ini`, and a restart selects the graphics device. With path tracing off at startup, the game uses its native D3D9 renderer.

The DX12 path runs inside the 32-bit Windows D3D9On12 runtime (with automatic `Direct3DCreate9On12Ex` standby fallback) on the same adapter as the game, paired with a zero-copy 64-bit companion process (`EnhancedSCCT_Reconstruct64.exe`) over DX12 shared handles (`ID3D12Resource` + `ID3D12Fence`) so native 64-bit reconstruction SDKs run directly on the GPU without CPU readbacks.

| Stage | Implementation |
| --- | --- |
| Select the device | `pt_device.cpp` creates the D3D12 device and direct queue and supplies them to D3D9On12. `hdr_msaa.cpp` bypasses redundant MSAA while path tracing is active so FSR/DLSS handles AA. |
| Capture the world | `pt_capture.cpp` reads camera transforms, vertex declarations, skinned bone palettes, and exact D3D9 SM3 UV transform matrices (`c16`/`c17`). `pt_material.cpp` extracts SM3 material states (`Base`, `Normal`, `SpecularMask`, `Environment`, `WaterLevel`, `HDRMask`). `pt_lights.cpp` collects EPP and lightmap level lights plus `ZoneInfo` ambient/fog/sky via Unreal object reflection. |
| Build the ray-tracing scene | `pt_backend_scene.cpp` gathers vertices and triangle indices, builds BLAS/TLAS, retains persistent world-space meshes for offscreen rays, and packs a 12×12×12 spatial light grid. |
| 4-pass PBR path tracer | `pt_primary.hlsl` (jittered primary ray, ray-cone LOD, normal maps, PBR roughness/wetness/metallic, `ApproximateBRDF` specular albedo, octahedral normals, 2.5D motion vectors), `pt_direct.hlsl` (16-candidate RIS + soft area-light shadow rays), `pt_indirect_diffuse.hlsl` (multi-bounce diffuse GI + RTAO + sky dome), and `pt_indirect_specular.hlsl` (Heitz 2018 GGX VNDF multi-bounce reflections). |
| Denoising & upscaling | `pt_reconstruct_client.cpp` + `src/reconstructor/main.cpp` (`EnhancedSCCT_Reconstruct64.exe`) dispatch **AMD FSR Ray Regeneration 1.2.1 + AMD FSR 4 / 3.1 Upscaler** (AMD FidelityFX SDK 2.4.0) on AMD GPUs and **NVIDIA DLSS Ray Reconstruction + DLSS** (NVIDIA Streamline SDK 2.14.16) on NVIDIA GPUs. Their motion vectors (`pt_primary.hlsl` `MotionVector`) move a point by its mesh's transform of the last frame; a mesh the game rebuilds each frame (a swinging cloth, opaque or masked) also by where its triangle's vertices were then (`InstanceRecord::prevVertexBase`, matched as the transform is, by material, vertex count and place), so its light history follows it as it deforms. |
| Composite | `composite.hlsl` blends reconstructed linear HDR into SCCT's scene colour target with distance fog, depth testing, linear-to-SCCT-HDR transfer (preserving bloom without double-darkening), and full Night/Thermal/EMF vision mode support. |

## Building

1. Regenerate 32-bit path tracing shaders: `tools\pathtracing\compile.bat`
2. Build the 64-bit reconstructor helper: `tools\pathtracing\build_reconstructor.bat` (outputs `bin\Release\EnhancedSCCT_Reconstruct64.exe`)
3. Build `EnhancedSCCT.vcxproj` (`Release | Win32`, outputs `bin\Release\EnhancedSCCT.asi`)
4. Deploy `EnhancedSCCT.asi`, `EnhancedSCCT_Reconstruct64.exe`, AMD FidelityFX x64 DLLs (`amd_fidelityfx_loader_dx12.dll`, `amd_fidelityfx_denoiser_dx12.dll`, `amd_fidelityfx_upscaler_dx12.dll`), and NVIDIA Streamline x64 DLLs (`sl.interposer.dll`, `sl.common.dll`, `sl.dlss.dll`, `sl.dlss_d.dll`, `nvngx_dlss.dll`, `nvngx_dlssd.dll`) into `System\plugins\`.

## Player settings

In game: **Settings → Enhanced**. The General page's GRAPHICS button opens the **Graphics** page (PATH TRACING, SMAA,
SHADOW DISTANCE); the bar at the bottom of the Graphics, Path tracing and HDR pages leads between them. PATH TRACING itself
takes effect after a restart.

The **Path tracing** page (`enhanced_pathtracing.cpp`, `P_EnhancedPathTracing`): UPSCALER, SCALING QUALITY, the denoiser,
SHARPNESS (slider, 0-100 %), BOUNCES (1-4), SAMPLES PER PIXEL (1-8), LIGHTING (PLACED or EMISSIVE, at restart), EXPOSURE
(0.25-2.00), TRACED LIGHT LEVEL, RELIEF (OFF, ON or TRIANGLES, at restart), RELIEF DETAIL and VOLUMETRIC FOG. RELIEF DETAIL
sets `ReliefStepPixels` with ON (4 to 0.5 px) and `ReliefTrianglePixels` with TRIANGLES (8 to 1 px), coarse at the left;
it is greyed with RELIEF OFF. A row whose change waits for a restart shows RESTART. The rows are greyed while PATH TRACING is
unchecked on the Graphics page. Everything SAVE writes is a key of the table below; the keys not on a page are set in the
ini only.

| INI key (`[section]` in EnhancedSCCT.ini) | Default | Meaning |
| --- | --- | --- |
| `PathTracing.Enabled` | `0` | Enable the DX12 path tracer at startup |
| `PathTracing.Bounces` | `2` | Indirect GI and reflection bounces (`1`–`4`) |
| `PathTracing.SamplesPerPixel` | `1` | Samples per pixel per frame (`1`–`8`) |
| `PathTracing.Denoiser` | `1` | Enable AMD FSR Ray Regeneration / NVIDIA DLSS Ray Reconstruction |
| `PathTracing.Upscaler` | `auto` | Reconstruction backend: `auto`, `fsr`, or `dlss` |
| `PathTracing.UpscalerQuality` | `quality` | Render scale: `native`, `quality`, `balanced`, `performance`, or `ultra_performance` |
| `PathTracing.Sharpening` | `0.25` | Post-upscale sharpening strength (`0.0`–`1.0`) |
| `PathTracing.Exposure` | `1.0` | Exposure multiplier |
| `PathTracing.PlacedLightBrightness` | `1.0` | Level light intensity multiplier |
| `PathTracing.WholeLevel` | `1` | read at startup (docs/PathTracing_Fog_Zones_Plan.md topic 4): every remembered mesh of the zones joined by portals to the camera's zone at level start is traced for the camera, not only what the game drew this frame (the OPSAT's zone and the like, which no portal joins, stay out). The level's stand-ins (`MOCKUP` in the name, and the level's `TraceSkip`) are never traced, and the game draws them neither, so they leave no depth or raster layer. A mesh traced though the game did not draw it takes nothing of the game's raster layers. `0`: only what the game draws, stand-ins included (as before 2026-12-13). In the ini only |
| `PathTracing.Ocean` | `1` | A level whose section of EnhancedSCCT_PathTracing.ini turns the ocean on (`Ocean = 1`: the lighthouse) gets the stormy traced ocean in place of its sea and wave meshes and their splash sprites. See [Ocean](#ocean). `0`: the level's own sea. In the ini only |
| `PathTracingDev.TraceApartZones` | `0` | A mesh of a zone no portal joins to the level (the OPSAT's 3D map, a model of the level hung far out of the way) that the game does not draw is met by no ray. `1`: by the rays that meet undrawn meshes, as before (the ocean's coast map took the lighthouse's map model for an island) |
| `PathTracingDev.OceanSurf` | `1` | `0`: no simulated surf near the camera; the shore's water is the formula's everywhere |
| `PathTracingDev.OceanSurfDump` | `0` | N: every N seconds the surf's surface is read back into `plugins\pt_ocean_surf.bin` (an 8 float header: corner x y, cell, sea level, cells, time; then 1024 x 1024 RGBA16F: height over the sea level, slope x y, foam) |
| `PathTracingDev.OceanCoastDump` | `0` | `1`: the ocean's coast map is read back into `plugins\pt_ocean_coast.bin` (2048 x 2048 RGBA16F: depth, land height, openness, shore distance) once it is made |
| `PathTracingDev.DebugView` | `0` | `0` final, `1` albedo, `2` normals, `3` direct, `4` indirect GI/reflections, `5` split screen, `6` roughness/specular/metallic, `9` own water's caustics (dark grey: no water above; red: under water but no strongest light; orange: its share 0; magenta: light below the water or out of reach; green: the caustic factor, 0.5 none; blue: the light's share), and where no own water lies above, the caustics of sheets of the game's water (orange: no share of a strongest light; dark blue: nothing between the point and that light, brighter the larger its share; violet: glass first; purple: water lying flat; teal: water without a normal map; else a sheet bends the light: red more, full at 4 times, green less, full at a quarter) |
| `PathTracing.Relief` | `off` | `on`: trace surfaces with a height map as real relief; `triangles`: as diced triangles (virtual geometry, below) |
| `PathTracing.ReliefTrianglePixels` | `2.0` | Screen pixels a diced triangle spans (at most one triangle a texel) |
| `PathTracing.ReliefRoundCurvedMeshes` | `0` | PN smoothing of low-detail curved meshes (off by default: it also rounds flat walls with averaged normals) |
| `PathTracing.PlacedLightsFromGameLists` | `0` | `1`: surfaces lit by the lights the game lit each object with (its per-object lists, read from its raster layers); `0`: the tracer's light grid decides which lights reach a surface |
| `PathTracing.ReliefCutCorners` | `1` | Outside corners between relief faces cut each other back, so the corner's outline shows the relief |
| `PathTracing.ReliefTriangleBudget` | `8` | Millions of diced triangles held at once (`1`–`24`) |
| `PathTracingDev.ReliefJoin` | `1` | Where one relief mesh meets another, the seam becomes a joining strip (`vg.hlsl` `Partner`) |
| `PathTracingDev.ReliefSectionPatches` | `64` | Patches one section (an acceleration structure of its own) holds; fewer, larger sections overlap less |
| `PathTracingDev.ReliefOwnMarkers` | `1` | The flat markers of diced relief go in an acceleration structure of their own, which only the camera pass's `ReliefPassed` traces; `0` keeps them in the scene's, where every ray steps past them (about 0.4 ms at the lighthouse, balanced). Read once |
| `PathTracingDev.ReliefSkipCrossing` | `1` | While no relief is traced as boxes, the camera pass skips `ReliefCrossing` |
| `PathTracingDev.ReliefNoBoxPasses` | `1` | While no relief is traced as boxes, the camera, direct light and caustics passes run in their variant without the boxes' search (`PT_NO_BOX_RELIEF`): the direct pass drops from 256 to 192 registers (about 1 ms at the lighthouse, balanced) |
| `PathTracingDev.ReliefOutOfViewCoarse` | `0` | `1`: a seen section's patches out of the view's cone (met only by bounces, shadows and reflections) are diced twice as wide. Off: full detail; it gained nothing measurable at the lighthouse |
| `PathTracingDev.ReliefProbe` | `0` | Test bits for measuring what virtual geometry costs: `1` no `ReliefPassed` ray, `2` no flat markers, `4` no curtains, `8` no seen-section marks. Leave at `0` |
| `PathTracingDev.ReliefSeamProbe` | `0` | test runs: every 300 frames a log (`PtSeamProbe:`) of the diced relief's seams that hang a curtain and are joined to no relief (`VgSeamProbe` in `pt_backend_scene.cpp`): their length against the joined ones'; how many lie within 0.1 to 10 units of another placement's open edge along them, on another placement's face (rising from its front or not), or neither; of the last, how many lie beside an open edge or a face of their own mesh; and the 400 nearest the camera with those distances |
| `PathTracingDev.ReliefGapAt` | empty | test runs: `x y z r`, a world point and a radius (a gap seen there; PickAt's log gives the point). Every 300 frames a log (`PtGapProbe:`, `VgGapProbe` in `pt_backend_scene.cpp`) of each relief placement with a face within r: its origin (to match PickAt's instance), its faces there (corners, facing, partner records) and its open edges there (curtain or not, the share a joining strip holds, how deep its relief sinks and along what) |
| `PathTracingDev.ReliefJoinFaces` | `0` | a relief seam whose edge lies on another relief's face (not along its edge) is joined to that face's relief too (`VgFacePartners`). Off: at the relief gap save of 2026-12-14 it closed nothing seen there and added lit slivers at a rock seam |
| `PathTracing.PrepareBehindLoadingScreen` | `1` | With path tracing, a level's loading screen stays up at the end of the load, the level paused behind it, while the tracer prepares the level (relief maps, loose materials, the virtual geometry's first batch). A bar and a status line are drawn over the game's page (`coop_loading_ready.cpp`: a picture of the page taken at the load's last frame, put back at each `Present`); then the game asks for its key. In co-op the ready handshake waits for the same work. A quickload without a loading screen (F8) is not held |
| `PathTracing.HDR` | `0` | `1`: HDR10 output under path tracing, while the game is in a window or borderless and its display is in Windows' HDR mode (this never changes that setting). See [HDR output](#hdr-output) |
| `PathTracing.HDRPeakNits` | `0` | Nits of the brightest highlight. `0`: what the display reports |
| `PathTracing.HDRPaperWhiteNits` | `0` | Nits of the game's white. `0`: Windows' SDR content brightness for that display, so the game looks as it does in SDR |
| `PathTracing.HDRInterfaceNits` | `0` | Nits of the HUD and menus. `0`: the same as paper white |
| `PathTracing.HDRHighlights` | `1.0` | How far the traced scene's bright parts are lifted towards the peak: `0` only what the game's clip cut off, `1` the full curve, up to `2` |
| `PathTracing.HDRGamma22` | `0` | `1`: the game's frame decoded with gamma 2.2 (darker shadows); `0`: with the sRGB curve, as Windows shows SDR in HDR mode |
| `PathTracingDev.HDRDebug` | `0` | Test bits: `1` shows red where the HUD or a menu drew and green where a highlight was added; `2` writes `pt_dump_hdr.bmp` (the PQ signal, 8 bit) and logs how much of the image went past paper white, at the 300th traced HDR frame; `4` logs the scene's brightness buckets, a 4×4 grid of output nits and how well the rebuilt final pass matches the game's frame, every 600 traced frames; `8` logs the game's exposure and its scene (before exposure and bloom) at seven places and over a 4×4 grid, every 120 final passes, HDR or not, traced or not |
| `PathTracing.TracedLightLevel` | `0` | `1`: the player's light level (the guards' sight, the light meter) comes from the traced lighting. Changes gameplay; read at start. `PathTracing.LightingMode = emissive` runs it whatever this says. See [Traced light level](#traced-light-level) |
| `PathTracing.TracedLightLevelScale` | `0.65` | Scales the traced light level to the game's 0-255 range |
| `PathTracingDev.LogLightLevel` | `0` | Logs the game's light level next to the traced one once a second |
| `PathTracingDev.TimeDemoLightLevel` | `0` | While a timedemo plays or records, the guards see Sam by the game's own light level, so a demo plays the same way under every lighting mode; the traced value is still measured (its cost stays in a benchmark) and logged. `1`: the traced light level is used in timedemos too |
| `PathTracing.LightingMode` | `placed` | `emissive`: the level is lit by its glowing surfaces alone (lamp glass, bulbs and tubes, screens, LEDs, declared fire and spark particles, a flashlight's lens, a flare), not by the lights the game placed and not by its ambient. Each lamp follows its fixture in the game: switched off, shot out, flickering, moved. Strengths and colours per level: the `Emit.` keys of `EnhancedSCCT_PathTracing.ini`; F9 opens the in-game editor for them. A small glow (a lock's LED, a button, a screen) gets less than a lamp by the root of its light (`EmitSmallLight`, `EmitSmallCurve`), so it still lights what is near it. A lamp's light stops growing close to it (`EmitNearLimit`: a white wall beside a lamp shows no more than that, 1 by default), and a lamp's small flat face that looks one way sends a cone about that way (`EmitSpotBeam`, 80 degrees by default; `beam 180` in a lamp's entry: all around). A sheet of glow with no surface of its own (glowing moss on a cave wall) glows to both sides: its lights stand off the sheet by `EmitSheetLift` times their size (1.5 by default) and go all around, so the wall it lies on is lit by it; `0`: to its front only, and the wall under it stays dark. A lamp the game lit with a light alone has no glowing surface: its material can be named (`Emit.<Material> = <strength>`, in the editor: look at it and press "make it a lamp"), and each of its meshes sends one light from its middle; `inside` makes that a small point which the mesh itself shadows, so a cut-out shell casts its shapes. `Emit.<Beginning>* = ...` covers every material whose name begins so (`Emit.Sam* = off` by default: Sam's goggles and radio show and light nothing). A particle material marked `steady` (candle, fire) lights while the game runs its system, in view or not; other particles only while they are drawn. The game's sky lights the scene as the game's sky view lights its own layers (their lights and vertex colours), so a night sky is dark; `PT_DIAG_SKYVIEW=1` in the environment shows the sky as the tracer reads it |
| `PathTracing.EmissiveLightList` | `1` | With the emissive lighting: `1` the glowing surfaces are lights of the direct pass's light list (bounces, fog and glass get them as any light); `0` the earlier lighting from points picked on them (`EmissiveScale`), kept |
| `PathTracing.EmissiveParticles`, `PathTracing.EmissiveGlowCards` | `0` | `1`: every additive particle, or every beam and halo card, lights too (otherwise particles only where the level names them, beams and fog cards never) |
| `PathTracing.EmissiveLitSheets` | `1` | With the emissive lighting: a sheet the game draws with its glass shaders but no reflection pass (a paper note on a door, a label) is a lit surface, its texture's alpha its coverage: the lamps' and the bounce light reach it. `0`: a glass layer as without the emissive lighting, which only the lamps' direct light reaches (the bank washroom's notes were black) |
| `PathTracingDev.LogEmissiveLamps` | `0` | `1`: the log lists the lamps nearest the camera with what each sends, and the game's lights that no glowing surface stands near (they stay dark) |
| `PathTracingDev.FogPerLamp` | `1` | each lamp's `fog <factor>` in its `Emit.` entry scales how much it lights the volumetric fog, after `FogLightMax` and past it (0: the air around it stays dark); its light on surfaces is unchanged. The F9 editor sets it per material or lamp ("in the fog"). `0`: every lamp lights the fog as without an entry |
| `PathTracingDev.FogPerZone` | `1` | the fog's `<key>@<zone>` values in the level's section (EnhancedSCCT_PathTracing.ini) are used. `0`: the level's values everywhere |
| `PathTracingDev.FogZonesByPlace` | `1` | each point of the fog takes the values of the zone it is in (the level's BSP, walked on the GPU), so a zone seen from another keeps its own fog. `0`: the whole fog takes the camera's zone's values. Costs about 0.03 ms (bank, 2026-12-13) |
| `PathTracingDev.FogZoneView` | `0` | debug: an even thin fog coloured by the zone each point of it is in, to see where the zones meet; the colours blend as the fog does (`FogZoneBlend`) |
| `FogZoneBlend` (a level's key, also `@<zone>`) | `200` | units: how far a zone's fog and the next zone's blend into each other at a portal, each side of it. Each fog cell takes its values at two points up to that far from its own, moved each frame, each only where the way there is open (a ray: a wall, a shut door, a pane or water keeps the cell's own zone's), and the cells' history gathers them: at the portal the fog is half of each. The density (after its height falloff), the colour, the lights' scale, the anisotropy and the noise amount mix; the noise's size and drift and the lights' falloff and limit are one point's, mixed by the frames. Only where two zones' values differ: a level with the same fog everywhere looks no further than each cell's own point. `0`: a hard cut at the zone's border |
| `PathTracingDev.FogEditor` | `1` | the Fog tab of the F9 editor (needs `PathTracing.Fog`): the fog's values for the whole level or one zone, each with where it comes from (this zone's, the level's, `[Default]`'s, the game's, built in); unsaved until Save |
| F9 editor: a click on the view | | a left click on the view, off the editor's window, finds what stands there and shows its entry, so a lamp or a beam need not be searched for in the lists. Two things are looked at: the traced surface at the click (the material pick, read at that pixel from then on instead of the screen's middle; `pt_backend_render.cpp` `pickInfo`), and the game's own glow, particle and unlit draws whose triangles cover the point (light beams, halo cards, mist, sparks: no ray meets those, so their vertices are tested on the CPU in the one frame after the click, drawn or hidden for the fog; `pt_capture.cpp` `PickEffectDraw`). The hits are listed above the tabs, the nearest first, each with a button for the list it has a row in. The nearest that is a lamp opens its group on the Lamps tab with the lamp nearest the click marked; otherwise the nearest effect draw is marked in the Fog tab's sources list. A circle marks the click; flying (the right mouse button) puts the pick back at the middle's cross. Checked on 2026-12-14 with lighthouse_fog_lamp's `click` variants (`test_saves/README.md`) |
| `PathTracingDev.FogEditorTest` | `0` | test runs of the Fog tab without input: `1` opens it; `2` also sets `FogDensity` of the camera's zone to 0.5, unsaved; `3` also saves and logs the value read back |
| `PathTracingDev.ZoneProbe` | `0` | logs the level's zone census (zones, BSP nodes, ZoneInfos and their keys) and the camera's zone, BSP against the game's |
| `PathTracingDev.ZoneFly` | `-1` | test runs: once the level is ready, Sam flies (ghost) to this zone's ZoneInfo, `ZoneFlyUp` units above it |
| `PathTracingDev.ZoneFlyAt` | `""` | test runs: the same to a place, `x y z` in world units (with `ZoneFlyUp`); the camera keeps looking the way it did |
| `PathTracingDev.RasterThroughSidecar` | `0` | read at startup: nothing is traced. The game draws its own lit image (as with `GameImage = 1`, no raster layers), and `raster_input.hlsl` hands that image (linear, in the emissive input), its depth and the camera's motion (no jitter: the game's projection has none; no motion vectors for objects that move themselves) to the 64-bit reconstructor, whose upscaler runs on it as on the traced image; the composite writes the result back. With `UpscalerQuality = native` and `Denoiser = 0`: FSR's anti-aliasing alone, for measuring what the sidecar costs. Normal view only (sensor and night vision keep the game's image) |
| `PathTracingDev.FogSources` | `1` | the level's `FogSource.<material>` entries (docs/PathTracing_Fog_Zones_Plan.md topic 3): each such draw is hidden, and where the game draws it its triangles add their density into the fog's cells (`pt_fog.hlsl` `MediaCS`, a few soft spheres per triangle along its longest edge, times its vertices' alpha), read once per cell by `InjectCS`. 0: those materials are hidden only, as `FogHide`'s |
| `PathTracingDev.WholeLevelCullBack` | `0` | with `PathTracing.WholeLevel`, the back of a face the game culls, of a mesh the game did not draw (a room's inward walls seen from outside), for the camera: 0 it sees it as the wall's outside (two-sided: a room seen through a gap in the rock is a closed block that hides the sky behind it; the user, 2026-12-13); 1 it hides itself and everything behind it on that ray, the pixel shows the game's image (`INST_MATERIAL_HIDES_BEHIND`; the faces behind that face the camera stay, black); 2 the ray passes it and meets what lies behind. Shadow, bounce and reflection rays meet it in every mode |
| `PathTracingDev.WholeLevelHideScope` | `0` | with `WholeLevelCullBack = 1`: what such a back face hides besides itself: 0 nothing more, 1 its whole mesh, 2 every undrawn mesh of its zone. 1 and 2 also remove buildings seen from above (the lighthouse top's fort: runs\outside_20261213c, d) |
| `PathTracingDev.WholeLevelHideInterior` | `0` | 1: the camera sees nothing the game did not draw of an interior zone (`ZoneInfo.InteriorZone`); shadow, bounce and reflection rays still meet it. Not enough on its own: the fort's filler faces are not all of interior zones (runs\outside_20261213e) |
| `PathTracingDev.PickAt` | `""` | test runs: `x y` (0..1 of the screen): logs what the camera's ray meets at that pixel while it changes: instance, material, mesh, its anchor and zone, the point met and that point's zone, when the game last drew it, one- or two-sided. About twice a second also the surface the ray shaded behind glass and water there (instance, material, point, distance past the last layer, the share they let through, water above, refracted, the game's surface, PBR) and the direct light there (lights in its cell, the strongest one's weight before shadows, the light after shadows) |
| `PathTracingDev.WholeLevelWinding` | `0` | which winding is a face's front for that culling, in its mesh's own space: 0 counter-clockwise (the game culls clockwise), 1 clockwise. A mirroring transform turns it |
| `PathTracingDev.WholeLevelProbe` | `0` | measurement (docs/PathTracing_Fog_Zones_Plan.md topic 4, step 0): every remembered mesh the game did not draw this frame is traced for the camera too, as if drawn; stand-ins and the sky zone stay as they are. Logs how many |
| `PathTracingDev.EmissiveEditorTest` | `0` | Test runs of the editor without input: `1` opens it, goes to the nearest lamp and triples its strength; `2` also saves; `3`, `4` log the view and close it, put Sam back; `5` has the game's own script switch the nearest lamp off and logs its level |
| `PathTracingDev.ReflectionBuffer` | `1` | What glass, mirrors, a reflective floor coat and water reflect is traced as the scene is (`pt_reflection.hlsl`): the reflected surface lit by the lights with soft shadows and by the light from around it (its own bounces), gathered over neighbouring pixels on the same mirror and over frames, laid over as the game lays its reflection. Only a pixel's frontmost reflection; one behind it is lit as with `0`. `0`: each reflected surface lit where the camera pass meets it, by the game's ambient and a hard shadow ray to each light of its cell, with no light from around (a lamp beside Sam threw his sharp outline across a mirrored room) |
| `PathTracingDev.LogLights` | `0` | Logs the 16 lights nearest the camera (colour, type, radius, position) every 5 seconds |
| `PathTracingDev.Dred` | `1` | D3D12's device removed extended data (DRED). When the GPU removes the device, the log gets the reason, the operation each unfinished command list stopped at, and the allocations at a page fault's address. Costs about 0.07 ms a frame (lighthouse start: the game's GPU work 0.1 ms longer, the tracer's unchanged). Read at start-up. Whether on or off, a lost device closes the game with a message instead of a crash |

## Ocean

The plan and its history: docs/PathTracing_Ocean_Plan.md. Where a level's section turns it on, a stormy ocean is traced in
place of the level's sea:

* **Open sea** (`pt_ocean_fft.hlsl`): three FFT cascades of 256 x 256 (250 m, 37 m and 6.3 m squares) from a JONSWAP
  spectrum with the level's wind, fetch and swell, on a grid of 11 rings round the camera out to the horizon
  (`pt_ocean_grid.hlsl`, one acceleration structure rebuilt each frame). It is shaded by the own water's code: refraction,
  absorption, caustics, Fresnel reflections through the reflection buffer, the ripple grid, the rain's rings.
* **Coast map** (`pt_ocean.hlsl`): once per level, spread over about 160 frames, rays down into the level give for each
  spot the water's depth, the land's height, how open the water is to the sea (a cave's water is calm) and the distance to
  the shore. Water shut off from the open sea (a cellar under the sea level) gets no sea.
* **Seabed**: its own mesh under the water, 10 units under the level's own ground where there is some (so that stays what
  is seen), else falling from the shore at `OceanShelfSlope` to `OceanSeabedDepth`, out to the horizon. Under land it lies
  as deep as the water beside it, so the storm's troughs at a rock's foot never meet it.
* **Surf** (`pt_ocean_surf.hlsl`, `PathTracingDev.OceanSurf`): within about 120 m of the camera the water at the shore is
  simulated: the shallow-water equations on 1024 x 1024 cells of 12 units that follow the camera, up to four steps of
  12 ms a frame. Its bed is its own, by the distance from the shore alone (`ShoreDepth`: the beach's slope down to 3 m,
  then a gentle shelf; not the drawn seabed and not the level's ground, which off the lighthouse's beach is half a metre
  to a metre and a half deep and let no wave through). Further than 2.2 times `OceanSurfWidth` from the shore the water
  is held to the swell, nearer than `OceanSurfWidth` (20 m) it is its own, in between less and less held: the swell
  comes to the surf whole and breaks there, where left to itself from the grid's edge it had worn down to a hand's
  height at the sand. A front carries its speed onto dry ground (a dry cell takes the speed of the wet face behind it,
  up a step no higher than a cell is wide), so a high wave runs far up the beach and drains back. The ocean's mesh and
  the tracing passes take the surface's height, slope and foam from it; where the sheet is thinner than 6 units
  (`SURF_FILM`) its reflection, glints and foam fade with its depth, so its edge on the sand is soft, and it counts as
  dry where the surface is within 0.3 units of the ground.
* **Shore past the surf** (`pt_ocean_shore.hlsli`): the same swell from a formula over the same bed: it grows as the
  water gets shallow, with foam where it would break, and a sheet that washes up the sand (the swash). The open sea's
  long waves fade evenly over the last 100 m to the shore, down to three tenths of their height (`SHORE_FADE`,
  `SHORE_KEEP`), and die in its last 5 m; the wind's short chop keeps seven tenths up to it.
* **Foam**: made where a front breaks (the surface rises faster than 0.45 of the waves' speed there) and where a thin
  sheet runs fast, carried with the water, gone after about 6 s; whitecaps where the open sea's surface folds. It is
  drawn through a lace pattern (`PatternCS`): a broken wave's front is a white sheet with a ragged edge, behind it the
  foam opens into a net of lines that thins out, and thin foam lets the water show through. Rough, as white as
  `OceanFoamColour`, lit by the zone's ambient, the lights reaching the water and a fifth of the sky's mean light
  (`FOAM_SKY`: in full it stood four times as bright on screen as the rock beside it), times `OceanFoamLight`. With
  `OceanFoamFog` the fog's light from everywhere lights it too, as much of it as a sky ray takes through the fog's
  whole depth, which is what the sea beside the foam mirrors. Under a black dome with a bright fog (the cargo ship)
  that is all the light there is: lit by the sky alone its foam was a black matte patch on the sea, at any albedo.
* **The sheet at steep ground**: a vertex of the ocean's mesh on land is put a little over the land, so the water's
  edge is the per-pixel water line and not the grid's triangles. Beside water it is put no higher than a little over
  that water (the highest of the wet vertices round it): up a rock's face it stood as high as the swash may run, and
  the triangle between it and the water was a shard of water standing against the rock. A beach rises less than that
  in a cell and is as it was.
* **Spray**: where waves strike steep ground (land standing high just in from deep water), each wave throws a burst of
  mist into the volumetric fog that rises and thins over the cycle. It shows only where light reaches the fog.
* The game's sky zone no longer draws over far ocean pixels: the ocean writes its depth and a stencil bit after the
  composite (`composite.hlsl` `TransferOceanDepth`, `TransferOceanHorizon`), and the sky zone's painted sea shows past the
  traced ocean's horizon only. The same pass covers every traced solid surface where the game drew nothing in front: the
  ocean under a closed sheet of foam, and meshes of the level the game does not draw (the cargo ship's lower hull
  plates), which the painted sea covered before.
* **A ship at sea** (`OceanVessel = 1`: the cargo ship). No shore: the open sea's waves come whole to the hull, and no
  shore swell, surf or spray bursts are made.
  * Seen from outside the ship (the camera outside its outline at the water's line, `oceanDrift.z` 2) the ocean's
    sheet is whole: the hull ends it where the ship has one. Looked through inside the outline, as it is from inside
    the ship, the sea had holes down to the seabed under the bow's flare and between the ship's blocks.
  * Within 300 units of the hull the mesh has the long waves only, moved up and down only (`VESSEL_CALM`): the chop
    and the crests' sideways pull are in the slopes the water is shaded by, not in the water's line on the plates.
  * The coast map marks the ship's outline at the sea level instead of land: a spot is inside the ship where the level
    has geometry from 40 units under the sea level to 60 over it, where fewer than 4 of 16 level rays get away from it,
    where the sea cannot reach it, or where the ship lies on both sides of it across the map and along it (the cargo
    ship is blocks of rooms with open gaps between them and no hull round them; gaps up to 6 texels wide between two
    parts count as ship wherever they lead). Inside the outline the ocean's sheet is looked through, so holds under the
    water's line stay dry. What lies wholly under the sea level outside it is under the sea, and the waves flatten over
    it.
  * The sea streams aft: the spectrum's phases are shifted by the way made good (`OceanShipSpeed` along
    `OceanShipHeading`), and the foam's pattern moves with it.
  * The wake (`pt_ocean_surf.hlsl` `WakeCS`, `WakeResolveCS`, in the surf's grid round the camera). Foam: made round
    the bow, in a band along the plates that widens aft, and behind the stern, up to a fullness that varies through the
    water; carried aft with the water and pushed out from the bow; a closed sheet dies ten times as fast as lace, so
    the sheet is the bow's wave and the hull's edge and what streams aft of them is lace, over `OceanWakeLife` seconds.
    The surface: the water piled at the stem (`WAKE_BOW_HIGH`) and the bow's wave, one uneven ridge thrown out along
    the ship's first third (`WAKE_RIDGE`), both by where a point lies by the ship (by the hull's plates' directions
    the water stood in steps, a row of teeth on the water's line). The standing waves a ship leaves (Kelvin's trains,
    `WAKE_KELVIN`) are off: on a storm's sea they were a fan of ruled ridges.
  * Spray (`pt_water.hlsli` `OceanSpray`, in the volumetric fog): over the piled water and the bow's wave, in bursts
    as rough patches of the sea meet the hull, thinning upwards to about the bow deck in a strong one (`WAKE_SPRAY`); a
    quarter of the surf's haze over the rest of the wake's foam (`WAKE_HAZE`).
  * The level's own water (what stands in a hold) keeps its own small waves; on other levels own water planes take the
    ocean's.
  * The seabed lies flat at `OceanSeabedDepth` under the ship too, black.
  * Not done: the ship has no hull under the water's line amidships and the sea runs under its rooms there; from
    outside, low over the water, the outline's dry area shows the fog's colour or what the level has under it.

Per level, in its section of `EnhancedSCCT_PathTracing.ini`. The F9 editor's Ocean tab (there where the level has the
ocean) sets them in the game: the sea level by steps of 5 (25 with Ctrl), the rest by sliders, each with where its value
comes from (the level's, `[Default]`'s, built in); nothing is written until "Save to the level's ini". The sea level and
the seabed's two keys start the coast map over when they change (a few seconds, and the surf starts again); the storm's
keys make the open sea's spectrum again; the others take effect at once.

| Key | Default | Meaning |
| --- | --- | --- |
| `Ocean` | `0` | `1`: the ocean on this level |
| `OceanLevel` | `0` | the sea level (world units, 50 a metre; set it per level: the lighthouse's is -805.3). On the lighthouse's beach (slope 0.35) a unit up moves the water's edge about 3 units up the sand |
| `OceanWind`, `OceanWindDirection` | `18`, `0` | the wind (m/s) and the way it blows (degrees) |
| `OceanFetch` | `80` | km of open sea the wind has blown over |
| `OceanWaveHeight`, `OceanChoppiness` | `1`, `1` | scale of the waves' height; how sharp their crests are |
| `OceanSwell`, `OceanSwellDirection`, `OceanSpread` | `0.5`, the wind's, `4` | the long swell's share, its direction, how narrow its spread |
| `OceanShoreWaves`, `OceanShorePeriod` | `1`, `6.5` | how high the breakers at the shore are (scale; higher ones run further up the beach); seconds between them |
| `OceanSurfWidth` | `1000` | units off the shore within which the simulated water is its own (held to the swell past 2.2 times it). Narrower: the waves reach the beach whole and run high up it; wider: they break further out and arrive lower |
| `OceanFoam`, `OceanWhitecaps`, `OceanFoamColour` | `1`, `0.45`, `0.6` | how much foam; how readily the open sea's crests foam; how white it is |
| `OceanFoamLight` | `1` | times the light the foam is lit by (0 to 16) |
| `OceanFoamFog` | `0` | how much of the fog's light lights the foam too (0 to 4; 1: as much as the sea mirrors of it). The cargo ship: `1` |
| `OceanFoamLife` | `6` | seconds the surf's foam lasts on the water |
| `OceanSpray` | `1` | how thick the mist where waves strike rock (`0`: none) |
| `OceanSeabedDepth`, `OceanShelfSlope` | `3000`, `1` | how deep the seabed falls outside the level; how steeply it falls from the shore where the level has no ground under the water |
| `OceanHide`, `OceanHideParticles` | | the level's sea and wave meshes, and splash particle materials, the ocean replaces |
| `OceanVessel` | `0` | `1`: the level is a ship at sea (the cargo ship: `OceanLevel = -3580`, `OceanHide = WaterOcean-01_CAR`, `OceanHideParticles = BoatSmoke_CAR`, `OceanFoamFog = 1`) |
| `OceanShipHeading` | `0` | the way the bow points, degrees (0 along +x, 90 along +y; the cargo ship: -90) |
| `OceanShipSpeed` | `6` | m/s through the water (0 to 30); 0: no wake, the sea does not stream past |
| `OceanWake`, `OceanWakeLife` | `1`, `30` | how much wake: its foam and the bow's wave (0 to 4); the seconds its foam lasts |

## Virtual geometry

With `PathTracing.Relief = triangles`, a relief mesh is traced as real triangles instead of the boxes of `relief.hlsli`.

* **Bake** (`pt_vg_bake.cpp`, a worker thread): once the level's relief meshes are built, they are read back from the arenas. Each mesh is welded, its edges are sorted into smooth edges and seams, and it is split into patches by conforming longest-edge bisection until no patch edge spans more than 256 texels of its relief map. The patches are grouped into sections of 64 (Morton order). The result goes to `EnhancedSCCT\VGCache\<map>.vgc` in the game's folder and is reused while the mesh and the bake settings are unchanged (`BakeVersion` in `pt_vg.hpp`). The level's first batch holds the game behind a progress screen (`pt_capture.cpp`); Lighthouse bakes in under a second and loads from the cache in 0.1 s.
* **Dicing** (`vg.hlsl`): each patch becomes a grid of N segments a side, and each edge gets its own factor, so two patches meet without cracks. The points are displaced by the relief map's mip that matches the segment size. Seams hang a curtain down to the relief's floor. Smooth meshes bulge as PN triangles, only where each corner normal is within 30° of its face (a box with averaged normals stays flat).
* **Level of detail** (`pt_backend_scene.cpp`, `VgUpdate`): per placement and section, triangles of `PathTracing.ReliefTrianglePixels` pixels, at most one per `ReliefSmooth` texels (the level's value in `EnhancedSCCT_PathTracing.ini`, default 3: the relief maps' grain finer than that is smoothed out with a 3×3 median that keeps edges, when the maps are built in `pt_relief_map.cpp`; 0 keeps the maps as given and dices up to one triangle a texel). Relief under half a pixel deep leaves the placement flat. The primary rays record which sections they hit (`VG_SEEN` in the pick buffer, read back a few frames later): a section seen in the last 30 frames gets full detail; one inside the view cone but not seen (behind walls) gets triangles 4× wider; one out of view 8× wider. A section is diced again once its detail is an octave off, nearest first, at most 64 sections and about 2 M triangles a frame. Edges shared with a section that is not rebuilt keep their factor. A placement is traced as relief once all its sections are built. A placed mesh that moves (the game gives it a new instance each frame: its key holds its transform) keeps its place and its sections, which are in its object space; its seams are not joined to those beside it while it moves, and again once it has stood still for 60 frames. A bias, in octaves, keeps the sections between 12% and 85% of the room. A bias step rebuilds every section, and the next step waits until they are built. The baked meshes take up to 384 MB of GPU memory (Bank: 200 MB) and no 32-bit address space.
* **Tracing**: each section is a BLAS of its own in the TLAS, after the stand-ins. The VG table in the light grid buffer maps a hit back to the mesh's own triangle and its barycentrics (`pt_shared.hlsli` `VgResolve`), so shading is unchanged (the normal map on the original surface).

* **Shadows on itself** (`pt_direct.hlsl`, `pt_shared.hlsli` `Visible`): a relief made deeper than its maps show (`ReliefDepth`) keeps that depth but shadows itself as relief `ReliefShadowDepth` deep would (default 1). Relief k times as deep casts the shadow a light k times as steep casts on the shallow one, so a shadow ray from a relief point goes that much steeper until it is above the flat surface, then on its own way. The camera pass leaves the flat surface's normal and the depth below it for the direct pass (`S_BOUNCE_LIFT`, negative on diced relief so the bounce rays ignore it). Other meshes' shadows on relief are as before.

On Lighthouse (RX 9070 XT, 1706×960 internal) VG settles at 8 pixels a triangle, using 2 M of 8 M triangles. GPU time is 12.6 ms a frame against 14.2 ms with box relief.

Later: cluster-level acceleration structures (DXR CLAS) would let sections be rebuilt without full BLAS builds and share diced clusters between placements.

## HDR output

With `PathTracing.HDR = 1` (`pt_hdr_output.cpp`, `hdr_output.hlsl`), the frame is shown in HDR10 (BT.2020, PQ). The game's D3D9 device keeps presenting its 8-bit sRGB frame; at its `Present`, after the HUD, menus and the loading screen's hold have drawn, that frame is mapped to paper white. The game's own final pass (an SM3 shader that `glow_resolution.cpp` hooks) multiplies the scene by its exposure (a 1×1 FP16 texture, about 1.5–2 in dark levels) and adds the bloom before the 8-bit clip. The hook hands both textures over, and the HDR pass rebuilds that sum from the scene colour target as the main view ended (`composite.hlsl` writes it there in its gamma-HDR encoding, which goes past 1). Where the game's frame is at white, what the rebuilt sum held past 1 is added back. Most of a dark scene never reaches the clip, so traced frames are also expanded: linear luminance above 0.35 of paper white is lifted on a curve towards the peak (`k + (1−k)·x·(1 + s·x·(peak/paper − 1))`, hue kept), with `s` = `PathTracing.HDRHighlights`. At the Penthouse save (604-nit display, paper white 240) the brightest spot went from 238 to 598 nits with highlights at 100%, and the dark parts stayed as in SDR. Pixels the HUD or a menu drew on keep the game's frame, at the HUD brightness: the back buffer is copied as the page stack starts (`show_hud.cpp`), and what differs from it at `Present` was drawn by them. Each channel then rolls off from the higher of paper white and 60% of the peak towards the peak, so the brightest highlights go to white as the game's clip makes them.

The result is copied into a flip-model swap chain (R10G10B10A2) on the tracer's D3D12 queue, in a child window that covers the game's client area. The child is disabled and transparent to the mouse, so input still goes to the game's window. Vision modes, fades and the original renderer show the game's frame as it is, mapped to paper white; with path tracing off the child window is hidden. At Lighthouse (2560×1440) the pass and the copy cost about 0.4 ms a frame.

Not in exclusive full screen (`DisplayMode = 0`): the child window cannot cover it, and the game's frame shows as before.

The Enhanced tab has an **HDR** page (`enhanced_hdr.cpp`, `P_EnhancedHdr` in `options_PC.mgm`, next to General, Graphics and Path tracing): HDR on/off, then sliders for peak brightness (AUTO or 400-2000 nits), scene brightness (paper white: AUTO or 80-400 nits), HUD brightness (as the scene or 80-400 nits) and highlights (0-200 %). These are display settings, global for all levels, and take effect on SAVE. While the page is open the look previews at once, and with HDR ready a box below the rows is drawn at the peak setting with a symbol at 10000 nits: raise the peak until the symbol disappears. A line on the page says why HDR is not shown: path tracing off, exclusive full screen, or the display not in HDR mode.

## Traced light level

With `PathTracing.TracedLightLevel = 1` (`pt_light_level.cpp`), the player's light level is taken from the path tracer. The game measures it in the pawn's luminosity update (sample points round robin through `GetPointLuminosity`, averaged into `LuminosityFactor`, 0-255) and hands it out through `GetLuminosity`; both are hooked, for the player's pawn only, and give the traced value instead.

Every third frame the backend copies the box Sam covers on screen out of the tracer's diffuse lighting without the surfaces' colour (direct, which the tracer keeps in the game's units, turned linear, and indirect) and its view depth into a readback buffer. A ring of frames later each pixel is put back in the world: those inside the pawn's collision cylinder are Sam, those in a ring of three collision radii around him, from the floor to his height, are what is around him. The camera mostly sees Sam's back, so a lamp in front of him lights the floor and the walls around him more than what the camera sees of him: the brighter of the two averages counts. It is smoothed over about 0.3 s, a dark toe is taken off, and it is sRGB encoded and scaled (`PathTracing.TracedLightLevelScale`). At Lighthouse's start the traced value follows the game's (dark 0 against 0, at the first lamp about 118 against 120); next to a lit wall it reads somewhat brighter.

When Sam is not on screen (out of view, behind a wall, first person) or path tracing is off, the game's own value comes back after a second. The Enhanced tab's Path tracing page has it as **TRACED LIGHT LEVEL**: turning it off takes effect on SAVE, turning it on at the next start of the game (the row shows RESTART until then). The emissive lighting (`PathTracing.LightingMode = emissive`) runs it whatever the key says: its hooks go in at start with that mode, and the row shows ON and is greyed while LIGHTING shows EMISSIVE. Back on PLACED, the player's own choice shows again (from the next start). The measure costs about 0.3 ms of CPU every third frame.

## Reproducing the gameplay check

Run `splintercell3.exe 01_lighthouse -playtimedemo=01_lighthouse.dem` (or replace `01_lighthouse` with `03_Bank`, `04_Penthouse`, or `05_Displace01`) from the installed game's `System` directory. Both `System\plugins\EnhancedSCCT.log` and `System\plugins\EnhancedSCCT_Reconstruct64.log` report device selection, active FSR/DLSS providers, scene statistics, and composite status. Setting `PathTracingDev.DumpFrame = 120` under `[PathTracingDev]` saves the 120th composite to `System\plugins\pt_frame.bmp`.

`01_lighthouse.dem` is the original release's timedemo (mouse and keys, recorded at about 100 fps). The game replays
each recorded frame with its recorded frame time and skips its frame wait, so it ran as fast as the GPU draws; and the
mod's mouse look (linear gain, sub-unit turns carried) and movement normalisation turned the recorded mouse and keys
into another path, so Sam faced the wrong way from the start. While a timedemo plays (`-playtimedemo=` on the command
line) both are the original game's. It still runs as fast as it draws, as a benchmark: the game steps by the recorded
times, so the path stays right. `[General] TimeDemoRealTime = 1` holds each frame for the time it was recorded with
(the demo at the speed it was played). The user's mouse sensitivity setting still scales the recorded turns.

The same holds while a demo records (`-recordtimedemo=`), so a demo recorded with the mod plays back the same with it.
`[General] TimeDemoInvincible = 1` (the default) makes Sam invincible in each level a demo plays or records (the game's
`invincible` cheat, at the first input once he has his pawn), so nothing on the way ends a run early.
The traced light level (`PathTracing.TracedLightLevel`, always on with emissive lighting) is not handed to the game
while a demo plays or records (`PathTracingDev.TimeDemoLightLevel`): with it the guards reacted differently and Sam
left the recorded path (the lighthouse demo, from frame 5200).
`[General] TimeDemoTrace = N` logs where Sam stands every N replayed frames (`TimeDemoTrace: frame ...`): playback is
deterministic, so two runs' traces match to the unit, and where a run's trace parts from another's it left the path.

`01_lighthouse_full.dem` (2026-12-13) is a run through the level recorded with the mod, the benchmark's demo
(`test_saves/tools/bench_demo.ps1`, results in `docs/PathTracing_Performance.md`). A recording needed two fixes:
the game runs the menu uncapped while recording (about 119000 frames of no time before the level), whose clicks then
miss on playback, so the original demo's first 237 frames (its menu clicks) stand in front of the recording from its
level-load frame on; and Sam drifts off the recorded path at the rocks below the fort, so it is cut at frame 8700
(158 s). A cut demo must end as a recording does, with a frame that presses Escape (`1b 01 00 00 80 3f`) before the
stop record (a time, then `8a` and five zero bytes), or the game waits at its end.

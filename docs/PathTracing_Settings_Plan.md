# Path tracing settings: ini layout and in-game menu plan

Status 2026-12-13: **part 1 (the ini) and part 2 (the in-game menu) are done**. Part 2 is not committed yet; its menu frames
(`test_saves\menu_*.candidate.png`) wait for the user's approval.

## Part 1: the ini (done)

The path tracer's settings moved out of `[Graphics]` in `EnhancedSCCT.ini` into two sections of their own, and their keys lost the `PathTracing` prefix:

* **`[PathTracing]`**: what a player may set. The shipped ini groups the keys with `;` comment headers: Quality, Lighting (both modes), Lighting (placed mode), Lighting (emissive mode), Surfaces/water/air, Relief and HDR.
* **`[PathTracingDev]`**: debug views, logs, test switches, the kept old paths and the speed switches. The shipped ini lists only the ones it listed before (`DebugView`, `Timing` and three relief speed switches). The rest are in `docs/PathTracing.md`.
* **`[Graphics]`**: keeps only `SMAA` and `TurnOffDistanceScale`, which also apply without path tracing.

The code reads only the new names. There is no fallback to the old keys. The game folder's ini was converted by hand and the test scripts were updated.

Two 0/1 pairs became one choice each:

| Old keys | New key | Values |
| --- | --- | --- |
| `PathTracingEmissiveLighting` | `LightingMode` | `placed` (default), `emissive` |
| `PathTracingDisplacement` + `PathTracingVirtualGeometry` | `Relief` | `off` (default), `on` (box relief), `triangles` (virtual geometry) |

### The two lighting modes in the ini

The section is flat, and a key's prefix says which mode it belongs to:

* **Both modes:** `LightingMode`, `Exposure`, `TracedLightLevel`, `TracedLightLevelScale`.
* **Placed mode only:** `PlacedLightBrightness`, `PlacedLightRange`, `PlacedLightsFromGameLists`.
* **Emissive mode only:** `EmissiveParticles`, `EmissiveGlowCards`, `EmissiveLitSheets`, `EmissiveLightList`.

`LightingMode = emissive` runs only while the traced light level runs. The game's own light level goes by its placed lights, so it would disagree with an emissive scene (`pt_lights.cpp` `EmissiveLighting`). The traced light level's hooks go in at start-up, so a change of mode takes effect after a restart.

A level's look stays per level in `EnhancedSCCT_PathTracing.ini`. That includes the emissive lamps (`Emit.*` entries, the F9 editor) and the per-level light, fog, water and relief values. No global setting is added for those.

### Key map

| Old `[Graphics]` key | New key |
| --- | --- |
| `PathTracing` | `[PathTracing] Enabled` |
| `PathTracingLoadingHold` | `[PathTracing] PrepareBehindLoadingScreen` |
| `PathTracingWarned` | `[PathTracing] NoticeAccepted` |
| `PathTracingBounces` | `[PathTracing] Bounces` |
| `PathTracingSamples` | `[PathTracing] SamplesPerPixel` |
| `PathTracingDenoiser` | `[PathTracing] Denoiser` |
| `PathTracingUpscaler` | `[PathTracing] Upscaler` |
| `PathTracingUpscaleQuality` | `[PathTracing] UpscalerQuality` |
| `PathTracingSharpness` | `[PathTracing] Sharpening` |
| `PathTracingEmissiveLighting` | `[PathTracing] LightingMode` |
| `PathTracingExposure` | `[PathTracing] Exposure` |
| `PathTracingLightLevel` | `[PathTracing] TracedLightLevel` |
| `PathTracingLightLevelScale` | `[PathTracing] TracedLightLevelScale` |
| `PathTracingLightScale` | `[PathTracing] PlacedLightBrightness` |
| `PathTracingLightDistance` | `[PathTracing] PlacedLightRange` |
| `PathTracingGameLightLists` | `[PathTracing] PlacedLightsFromGameLists` |
| `PathTracingEmissiveParticles` | `[PathTracing] EmissiveParticles` |
| `PathTracingEmissiveGlowCards` | `[PathTracing] EmissiveGlowCards` |
| `PathTracingEmissiveSheets` | `[PathTracing] EmissiveLitSheets` |
| `PathTracingEmissiveLights` | `[PathTracing] EmissiveLightList` |
| `PathTracingRasterAlbedo` | `[PathTracing] GameShadedSurfaces` |
| `PathTracingNativeWaterGlass` | `[PathTracing] GameDrawsWaterAndGlass` |
| `PathTracingGlassShadows` | `[PathTracing] ShadowsThroughGlass` |
| `PathTracingWater` | `[PathTracing] TracedWater` |
| `PathTracingWaterCaustics` | `[PathTracing] WaterCaustics` |
| `PathTracingWaterReflection` | `[PathTracing] WaterReflectedCaustics` |
| `PathTracingFog` | `[PathTracing] VolumetricFog` |
| `PathTracingSky` | `[PathTracing] PhysicalSky` |
| `PathTracingDisplacement`, `PathTracingVirtualGeometry` | `[PathTracing] Relief` |
| `PathTracingDisplacementPixels` | `[PathTracing] ReliefStepPixels` |
| `PathTracingVirtualGeometryPixels` | `[PathTracing] ReliefTrianglePixels` |
| `PathTracingVirtualGeometryTriangles` | `[PathTracing] ReliefTriangleBudget` |
| `PathTracingVirtualGeometrySmooth` | `[PathTracing] ReliefRoundCurvedMeshes` |
| `PathTracingVirtualGeometryCorners` | `[PathTracing] ReliefCutCorners` |
| `PathTracingHdr` | `[PathTracing] HDR` |
| `PathTracingHdrPeakNits` | `[PathTracing] HDRPeakNits` |
| `PathTracingHdrPaperWhite` | `[PathTracing] HDRPaperWhiteNits` |
| `PathTracingHdrUiNits` | `[PathTracing] HDRInterfaceNits` |
| `PathTracingHdrHighlights` | `[PathTracing] HDRHighlights` |
| `PathTracingHdrGamma22` | `[PathTracing] HDRGamma22` |
| `PathTracingDebugView` | `[PathTracingDev] DebugView` |
| `PathTracingTiming` | `[PathTracingDev] Timing` |
| `PathTracingDumpFrame` | `[PathTracingDev] DumpFrame` |
| `PathTracingParity` | `[PathTracingDev] Parity` |
| `PathTracingGameImage` | `[PathTracingDev] GameImage` |
| `PathTracingDred` | `[PathTracingDev] Dred` |
| `PathTracingSelfTest` | `[PathTracingDev] SelfTest` |
| `PathTracingFogSurvey` | `[PathTracingDev] FogSurvey` |
| `PathTracingHdrDebug` | `[PathTracingDev] HDRDebug` |
| `PathTracingLightLog` | `[PathTracingDev] LogLights` |
| `PathTracingLightLevelLog` | `[PathTracingDev] LogLightLevel` |
| `PathTracingEmissiveLog` | `[PathTracingDev] LogEmissiveLamps` |
| `PathTracingEmitEditorTest` | `[PathTracingDev] EmissiveEditorTest` |
| `PathTracingMaterialSpecular` | `[PathTracingDev] SpecularEveryFrame` |
| `PathTracingLevelSky` | `[PathTracingDev] LevelSky` |
| `PathTracingReliefSeamFade` | `[PathTracingDev] ReliefSeamFade` |
| `PathTracingReliefCarve` | `[PathTracingDev] ReliefCarve` |
| `PathTracingVirtualGeometryJoin` | `[PathTracingDev] ReliefJoin` |
| `PathTracingVirtualGeometrySectionPatches` | `[PathTracingDev] ReliefSectionPatches` |
| `PathTracingVirtualGeometryProbe` | `[PathTracingDev] ReliefProbe` |
| `PathTracingVirtualGeometrySkipCrossing` | `[PathTracingDev] ReliefSkipCrossing` |
| `PathTracingVirtualGeometryOwnMarkers` | `[PathTracingDev] ReliefOwnMarkers` |
| `PathTracingVirtualGeometryNoBoxPasses` | `[PathTracingDev] ReliefNoBoxPasses` |
| `PathTracingVirtualGeometryOutOfViewCoarse` | `[PathTracingDev] ReliefOutOfViewCoarse` |

## Part 2: the in-game menu (done)

### As built

* **Pages.** The Graphics page keeps PATH TRACING, SMAA and SHADOW DISTANCE (and its message boxes). A new page,
  `P_EnhancedPathTracing` (`src/features/enhanced_pathtracing.cpp`), holds the twelve path tracing rows at the stock row
  spacing (23). The bottom bar of the Graphics, Path tracing and HDR pages has three buttons, one for each other page; the
  General page keeps its GRAPHICS button. A page opened by a bar button focuses its first row (it focused BACK before,
  where the arrow keys lead nowhere).
* **Shared code.** `src/features/enhanced_page.cpp` holds what the three pages share: the patterns, rows, checkboxes,
  dropdowns, sliders and the bar's labels.
* **Sliders.** One line each, like the dropdowns: a narrow track (`A_SliderTrackNarrow`, 90 wide, from `A_surface`) at
  x 350 and the value text at 488. On the Path tracing and HDR pages the checkboxes sit at 458 with their value at 488 too,
  so RESTART fits in all five languages. Ranges: sharpness 0-100 % in 5 % steps, bounces 1-4, samples 1-8, exposure
  0.25-2.00 in 0.05 steps, relief detail 15 steps (`ReliefStepPixels` 4-0.5 px with ON, `ReliefTrianglePixels` 8-1 px with
  TRIANGLES, coarse at the left). HDR: peak AUTO or 400-2000 nits, paper white AUTO or 80-400, HUD as the scene or 80-400
  (10-nit steps), highlights 0-200 % in 5 % steps.
* **Live or restart, checked in the code.** `SamplesPerPixel` and `Exposure` are read each frame, `ReliefStepPixels` goes
  into each frame's instance records and `ReliefTrianglePixels` into each frame's dicing: all four are live. LIGHTING and
  RELIEF are at restart, and their button reads "<value> (RESTART)" while the shown value differs from the running one.
* **Emissive and the light level: the hooks follow the mode.** With `LightingMode = emissive` at start, the light level's
  hooks go in whatever `TracedLightLevel` says (`pt_light_level.cpp` `Wanted`), and the mode is latched for the session
  (`PathTracing_LightingEmissiveAtStart`). The row shows ON and greyed while LIGHTING shows EMISSIVE; with PLACED it shows
  the player's own choice, and RESTART where that differs from what runs.
* **The menu file** was built by a script from the file as it was: new page, narrow track area, rebuilt Graphics and HDR
  pages, the neighbour links chained (tabs, rows, bar), the top-level count corrected (it was one too high before).
* **Check.** `test_saves\menu_pages.ps1` drives the pages by the keyboard and takes four frames (test_saves README); a full
  `run_saves.ps1` ends with it. Mouse dragging of the sliders was not tried (the menu cursor ignores a moved Windows cursor).

The plan as it was written follows.


### What exists

* **Pages.** The Enhanced tab has a Graphics page (`P_EnhancedGraphics`, `src/features/enhanced_graphics.cpp`) and an HDR page (`P_EnhancedHdr`, `src/features/enhanced_hdr.cpp`). Their layout is Magma menu data in `data/System/Enhanced/Data/Magma/DataPC/options_PC.mgm`. The labels are in `data/System/Enhanced/Data/System/Localization/Enhanced.{int,deu,fra,ita,esp}`, under `[PathTracing]`.
* **Widgets on these pages.** Checkboxes with a value text, and dropdowns (a `B_` button and an `Lst_` list).
* **Sliders.** The menu toolkit has real value sliders (`<SLIDER>`, range, snapping, horizontal). The sound page uses them (`S_Voice` and its neighbours, 0-100). The mod already drives one, the joystick sensitivity slider (`S_JoySensitivity`, `src/features/controller_sensitivity.cpp`), through the game's `SetValue` and its value field (`Slider_Value`, +0x8C).
* **How a change is applied.** A row edits the page's shown copy, and SAVE calls each changed setter (`Config::Write` patches the key's line). A row whose running value differs shows RESTART. Rows are greyed while path tracing is off (`TracerRows`).

### Graphics page: rows

| Row | Key | Control | Takes effect | Shown in |
| --- | --- | --- | --- | --- |
| Path tracing | `Enabled` | checkbox (exists) | restart | always |
| Upscaler | `Upscaler` | dropdown (exists) | live | PT |
| Quality | `UpscalerQuality` | dropdown (exists) | live | PT |
| Denoiser | `Denoiser` | checkbox (exists) | live | PT |
| Sharpening | `Sharpening` | **slider** 0-100 %, replacing the 5-step dropdown | live | PT |
| Bounces | `Bounces` | **slider** 1-4, replacing the dropdown | live | PT |
| Samples per pixel | `SamplesPerPixel` | **slider** 1-8 (new) | live (verify) | PT |
| Lighting | `LightingMode` | **dropdown** Placed / Emissive (new) | restart | PT |
| Exposure | `Exposure` | **slider** 0.25-2.0 (new) | live (verify) | PT, both modes |
| Traced light level | `TracedLightLevel` | checkbox (exists) | off live, on at restart | PT. With Emissive: shows ON and greyed |
| Relief | `Relief` | **dropdown** Off / On / Triangles, replacing the checkbox | restart | PT |
| Relief detail | `ReliefStepPixels` (On), `ReliefTrianglePixels` (Triangles) | **slider** (new) | live (verify) | PT, Relief not off |
| Volumetric fog | `VolumetricFog` | checkbox (exists) | live | PT |

### HDR page

The peak, paper white, interface nits and highlights rows (`HDRPeakNits`, `HDRPaperWhiteNits`, `HDRInterfaceNits`, `HDRHighlights`) become sliders in place of their fixed-step dropdowns. The page's live preview and the peak calibration box stay as they are.

### How the two modes show in the menu

* **The Lighting row is the switch.** It sits at the top of the lighting rows.
* **Emissive greys out the light level row.** With Emissive picked, the Traced light level row shows ON and is greyed, because emissive mode cannot run without it. Before part 2 the code did not turn it on by itself: `LightingMode = emissive` with `TracedLightLevel = 0` ran as placed (`pt_lights.cpp` `EmissiveLighting`). There were two ways to do it; the user chose the second (2026-12-13):
  * SAVE with Emissive also writes `TracedLightLevel = 1`.
  * Better: the light level's hooks also go in when `LightingMode = emissive` (`pt_light_level.cpp`, the PreInit feature and `PathTracing_LightLevelRunning`). The ini then needs no second key, and the player's own light level choice comes back with Placed.
* **No row only for one mode.** The modes differ in look values, which are per level (the ini's level sections and the F9 editor), not in player choices. Exposure is the brightness control for both modes.
* **RESTART** shows on the Lighting row while the running mode differs from the saved one.

### Kept in the ini only

* **Lighting tuning:** `PlacedLightBrightness`, `PlacedLightRange`, `PlacedLightsFromGameLists`, and every `Emissive*` switch. Tuning goes per level and through the F9 editor.
* **Surfaces:** `GameShadedSurfaces`, `GameDrawsWaterAndGlass` (End switches it in game), `ShadowsThroughGlass`, `TracedWater`, `WaterCaustics`, `WaterReflectedCaustics`, `PhysicalSky`.
* **Relief tuning:** `ReliefTriangleBudget`, `ReliefRoundCurvedMeshes`, `ReliefCutCorners`.
* **Other:** `TracedLightLevelScale`, `HDRGamma22`, `PrepareBehindLoadingScreen`, `WholeLevel` (added 2026-12-13, on by default; the page has no room for a 13th row).
* **Everything in `[PathTracingDev]`.**

### Work per row

1. **`options_PC.mgm`.**
   * A slider row is a label, an `S_` slider (copied from `S_Voice`) and a value text.
   * A dropdown row is a label, a `B_` button, a value text and an `Lst_` list.
   * Rows are placed by hand, and the page's room for six more rows has to be checked first. The page may need to scroll or split, for example a third "Path tracing" page next to Graphics and HDR.
2. **Localization.** Add the label to `Enhanced.int` and the four other languages, under `[PathTracing]`.
3. **`enhanced_graphics.cpp` or `enhanced_hdr.cpp`.**
   * Add the row (`Rows`, `Dropdowns` or `TracerRows`), a `Values` field, `Saved()`, `ShowAll` and `Apply`.
   * A slider also needs value read and write through `SetValue` and the value field, as `controller_sensitivity.cpp` does. Its moves need handling in `OnEvent`.
   * The greying rule for the light level row under Emissive.
4. **`button_prompts.cpp`.** Add the pad's pairs for the new dropdowns and sliders.
5. **Getter and setter.** Each new key needs a getter and setter next to its `Config` object, declared in `pathtracing.hpp`. They follow the existing setters: write the ini, then set the live value where it is read live.
6. **Live or restart.** For each new row, verify whether it is live or needs a restart before its value text promises either: `SamplesPerPixel`, `Exposure`, and both relief detail keys.
7. **Regression save.** Add a regression save and a README entry for the new rows (`test_saves`).

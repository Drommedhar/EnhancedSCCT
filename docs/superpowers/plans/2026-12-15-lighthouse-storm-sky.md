# Lighthouse Storm Sky Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add an art-directed, volumetric storm sky selected only for 01_Lighthouse, with level/zone weather, moon shadows, captured lightning, rain haze, and no gameplay light-meter change.

**Architecture:** Keep `PathTracing.PhysicalSky` intact. Add a separate storm mode selected from `LevelSettings::Key("Sky")`, render its low-resolution radiance into the existing sky map for escaped rays and a camera sky-view pass, and add captured game lightning as a separate direct-diffuse contribution after the light-meter readback.

**Tech Stack:** C++17, Direct3D 12, HLSL Shader Model 6.5, DXC, MSBuild, game's timedemo/frame-capture script.

**Spec:** `docs/MapRemake.md` — Sky section.

## Global Constraints

- Commit each finished working step; every commit message ends with `Co-Authored-By: Codex <noreply@openai.com>`.
- Preserve the physical sky for every level and leave its implementation intact behind its switch.
- `[01_Lighthouse]` alone selects `Sky = storm`; weather values are 0..1, with `SkyWeather@<zone>` overriding `SkyWeather` through `LevelSettings::ZoneKey`.
- The storm sky is dark and close to current Lighthouse outdoor exposure; its sky map provides the environment seen by diffuse/indirect and ocean rays.
- Keep the cloud-flash contribution out of both light-meter source buffers; the user's light meter/gameplay must not change with lightning.
- Keep RDNA4 scratch at zero; no dynamically indexed local arrays in shader passes.
- Do not alter the user's game ini during runs; restore the run-script backup on interruption.

## Review Focus

- Missing or invalid `Sky` key: mode stays unchanged for all levels except the explicitly configured Lighthouse section.
- Weather values outside 0..1 and missing zone overrides: clamp and fall back to the level setting.
- No sky zone or game translucency: disable the replacement safely and preserve the existing renderer path.
- No captured `GFX_CloudFlash_Add` draw: flash illumination decays to zero and never runs on a timer of its own.
- Lightning present while traced light level is on: the meter readback excludes the storm flash contribution.

---

### Task 1: Per-level storm selection and weather values

**Files:**
- Create: `src/features/pathtracing/pt_storm_sky.hpp`
- Create: `src/features/pathtracing/pt_storm_sky.cpp`
- Modify: `src/features/pathtracing/pt_backend_render.cpp`
- Modify: `src/features/pathtracing/pt_backend_render.cpp` frame constants
- Modify: `EnhancedSCCT.vcxproj`
- Modify: `data/System/plugins/EnhancedSCCT_PathTracing.ini`
- Modify: `src/features/pathtracing/pt_capture.cpp` only if a sky-zone key must be surfaced

**Interfaces:**
- Consumes: `pt::LevelSettings::Key`, `ZoneKey`, and `pt::Zones::Camera` / `pt::Zones::Find`.
- Produces: `pt::StormSky::Mode()`, `Weather(zoneKey)`, and frame values for the storm sky; mode names `off` and `storm`.

- [ ] **Step 1: Add level-scoped defaults** — in `[01_Lighthouse]`, set `Sky = storm` and `SkyWeather = 1`; do not add a `[Default]` storm key.
- [ ] **Step 2: Implement mode parsing and weather resolution** — accept case-insensitive `storm`, clamp parsed values to 0..1, prefer a non-empty `SkyWeather@<zone>` value, and otherwise use `SkyWeather`.
- [ ] **Step 3: Wire frame constants and mode bits** — poll level settings before choosing the sky mode; keep the existing physical-sky branch for all other cases and only activate storm replacement with a valid sky view.
- [ ] **Step 4: Review settings behavior** — inspect logs/config reads for no key, invalid text, out-of-range weather, and a zone override; build the plugin.
- [ ] **Step 5: Commit** — commit only the settings, ini, and backend changes for this task.

### Task 2: Storm sky map and camera view

**Files:**
- Create: `tools/pathtracing/pt_storm_sky.hlsli`
- Create: `tools/pathtracing/pt_storm_sky.hlsl`
- Modify: `tools/pathtracing/pt_shared.hlsli`
- Modify: `tools/pathtracing/common.hlsli`
- Modify: `tools/pathtracing/pt_sky.hlsl` or add storm entry points to the new shader and register them in `compile.bat`
- Modify: `tools/pathtracing/compile.bat`
- Modify: `src/features/pathtracing/pt_backend_render.cpp`
- Regenerate: `src/features/pathtracing/pt_shaders.h`

**Interfaces:**
- Consumes: storm mode, weather, camera position, sky time, current sky-map memory layout, sky-view output, and existing sky transfer.
- Produces: `StormSkyRay(dir)`, storm moon radiance/shadow, `StormMapCS`, and `StormViewCS`; storm mode bypasses all painted sky-zone layers.

- [ ] **Step 1: Implement the storm density and lighting functions** — stable world-space layered cumulonimbus/scud density, wind drift, moon transmittance, cloud phase lighting with a bounded multiple-scattering approximation, rain/horizon attenuation, and weather interpolation.
- [ ] **Step 2: Implement low-resolution map and half-resolution camera passes** — reuse the sky-map and sky-view resources; preserve temporal stability with frame-to-frame blending and fixed spatial jitter.
- [ ] **Step 3: Route escaped rays and sky-zone replacement** — `SkyRay`, moon-light, ocean reflection, and final camera composition select storm behavior only when the storm mode bit is active; the storm skips all painted zone layers.
- [ ] **Step 4: Compile shaders** — run `tools/pathtracing/compile.bat` separately and inspect its complete output; commit generated `pt_shaders.h` with shader sources.
- [ ] **Step 5: Build and inspect initial frames** — run the requested MSBuild command, take an upward view and sea-horizon view, and compare them with both saved references and the original game sky.
- [ ] **Step 6: Commit** — commit the sky implementation and generated shaders.

### Task 3: Captured lightning and gameplay-safe scene flash

**Files:**
- Modify: `src/features/pathtracing/pt_capture.cpp`
- Modify: `src/features/pathtracing/pt_scene.hpp` or the existing capture/backend frame contract
- Modify: `src/features/pathtracing/pt_backend_render.cpp`
- Modify: `src/features/pathtracing/pt_backend_internal.hpp`
- Create: `tools/pathtracing/pt_storm_flash.hlsl` or add a focused entry point to the storm shader
- Modify: `tools/pathtracing/compile.bat`
- Modify: `src/features/pathtracing/pt_light_level.cpp` only if verification shows source buffers cannot remain separate until after the probe
- Regenerate: `src/features/pathtracing/pt_shaders.h`

**Interfaces:**
- Consumes: main-view draw capture for material `GFX_CloudFlash_Add`, its world transform/available draw parameters, storm weather, and the storm sky's directional flash.
- Produces: a smoothed flash event and separate direct-diffuse flash contribution added after light-meter source copies.

- [ ] **Step 1: Observe the captured game flash** — recognize `GFX_CloudFlash_Add` before `OceanHides` suppresses its draw; record only the current frame's observed event and available location/strength data. No independent random lightning timer.
- [ ] **Step 2: Add cloud-interior flash to the sky** — use the captured event to brighten a broad storm-cloud region and create a brief, stable flash envelope.
- [ ] **Step 3: Add scene illumination after meter readback** — evaluate the flash as a large, directional area light into the direct-diffuse buffer only after the existing player probe copies direct/indirect sources; preserve the ordinary moon/cloud illumination path.
- [ ] **Step 4: Compile and build** — regenerate shader header, inspect compile output, and run MSBuild.
- [ ] **Step 5: Lock and run the game** — acquire `D:\git\EnhancedSCCT\.wt\game.lock` with the specified retry policy; run Lighthouse with captured turning, upward, and lightning frames; release the lock even on failure.
- [ ] **Step 6: Compare frames** — inspect the printed `pt_dump_final*.bmp` files against the reference images and baseline game sky; inspect a lightning-on/off pair and verify the light-meter log stays unchanged by the flash.
- [ ] **Step 7: Commit** — commit capture, scene flash, and generated shaders; ensure the user's ini was restored and the worktree is clean.

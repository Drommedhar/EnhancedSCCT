# Map remake

The original maps get new meshes, textures, materials and sky; the game logic (actors, AI, triggers, scripts,
objectives) stays as it is. The traversable space stays the same: new geometry never reaches into the space Sam,
the AI or the camera move through. 01_Lighthouse is the first map.

## Decisions (2026-12-15)

- The remake is a separate map file of the same mission, saved as `Data\Maps\Remake\01_Lighthouse.scl`. Keep the
  package name `01_Lighthouse`; `[MapRemake] Enabled=1` redirects the file while localization, sound banks, loadout,
  per-level path tracing and old saves keep their stock identity.
- The map file is edited (with the mod's editor) for what the game must know: collision of new walkable parts, blocking
  where new visuals stand, new sections. The look comes from the path tracer.
- Assets: CC0 libraries (Poly Haven, ambientCG), generated images (Codex), procedural meshes from headless Blender.
  No Fab (its licence forbids redistributing the files).
- Sky: hand-built, stormy, dynamic rain and water; an extended map may calm the weather along its route. Not the
  physical sky.
- Per-level values of the path tracer are re-tuned for the remade map; other maps keep theirs.

## Setting: Lighthouse

Punta Blanco lighthouse outside Talara, Peru, the night of 23 June 2007 (southern winter, moon a little past first
quarter, cold Humboldt sea). A Spanish-colonial stone fort on a raised marine terrace (tablazo): wave-cut sedimentary
cliffs (sandstone, siltstone, shale, shelly limestone caps), flat rock shelves at the waterline, sea caves. The fort is
local stone with lime mortar, salt-washed; guerrilla additions in concrete, corrugated tin, canvas, timber, cable.
The lighthouse stands on its own rock across a wet timber bridge. A rare winter storm: rain, wind, lightning, surf.

## Sky

The original Lighthouse sky is painted on the sky-zone dome. Keep `PathTracing.PhysicalSky` unchanged and add a separate
art-directed storm mode selected by `Sky = storm` in `[01_Lighthouse]`; every other level remains on its current sky.
The storm mode replaces the whole sky-zone backdrop, including distant sky-zone geometry. The remake will provide its own
distant coast later. Reuse the renderer's sky-view transfer and low-resolution sky map for camera rays, ocean reflections,
and diffuse/indirect light, but build the storm cloud field and its lighting independently of the physical sky.

The target is a low, layered cumulonimbus deck: a nearly black base, wind-driven scud, thin breaks with cold moonlit
clouds, rain curtains above a spray-softened sea horizon, and sparse sheet lightning inside the cloud. Use ray-marched
density and a small multiple-scattering approximation. Keep the unflashed night close to Lighthouse's current outdoor
exposure, with readable silhouettes. Keep procedural noise stable in world space; refresh the low-resolution ray sky
every four frames (immediately during a flash) and evaluate the half-resolution camera view each frame. The moon's
direct scene light follows the drifting cloud shadow; diffuse rays gather the cloud-attenuated sky map.

The date's Moon was about 59% illuminated. At 22:30 local on 23 June 2007, place the authored moon roughly west-northwest
(about 285 degrees azimuth and 48 degrees elevation at Talara), partly occluded by the cloud deck; this keeps the date's
waxing half-moon while making the break legible from the lighthouse. The exact direction is an art-directed approximation
to the ephemeris and can be nudged to suit the fixed playable views. References: [wide storm](sky_refs/storm-sky-wide.png),
[cloud flash](sky_refs/storm-sky-lightning.png), and real storm-at-night [ocean photography](https://www.pexels.com/photo/dramatic-lightning-storm-over-ocean-at-night-38826420/).

Use `SkyWeather = 1` for the level's storm amount, clamped to 0..1, with `SkyWeather@<zone>` overrides read through
`LevelSettings::ZoneKey`. At 0, raise and thin the clouds, open the sky around the moon, and remove lightning and most rain;
at 1, use the storm described above. The first map uses the level value everywhere; later route sections can add zone
overrides to calm weather progressively.

Drive visible lightning from the level's `XLightningCloud` / `GFX_CloudFlash_Add` event seen by capture, rather than a
second random timer, so the sky flash follows the game's thunder. Render its scene illumination through a separate flash
contribution that is composited after the traced-light-meter probe; lightning must not change the game's or traced meter.
The existing Lighthouse `OceanHideParticles` rule may keep the particle hidden while still allowing capture to observe it.
Keep the ordinary moon/cloud light in the usual lighting and meter path. Preserve the existing physical-sky option and its
behavior on other levels.

Route (insertion to extraction): Zodiac on the cove's rocks, shore floodlight pole, crevice up a rock ramp, the
bioluminescent smugglers' cave (tunnelled further by hand, bats, a boot), the rope bridge and two guards, the hidden
cave with spotlight and ladder, the generator room through the wall crack, the cells and shooting range, the torture
room, the cell block door behind a floodlight, the courtyard (tents, generator, gazebo with tin roof, balcony and
quarters with fireplace, whiteboard sketch of the lighthouse), the upper walls with cannons, the welder's rubble gate
and the zip line, the timber bridge, the lighthouse grounds, the radio room, the spiral stair, the lantern room with
the two rotating lights and the power switch, the gallery for extraction.

Realism rules: natural openings (sea caves, fissures, collapse) follow rock structure and water; man-made openings
(arches, windows, tunnels, vents) follow masonry logic (lintels, voussoirs, tool marks). Light enters only where an
opening exists. Water runs downhill: wet streaks below roofs, sills and cracks; salt crust on the sea side; moss and
lichen only where water stays. The cave opens to the sea, so the ocean enters it.

## Pieces

1. **Level dump** (`PathTracingDev.LevelDump`): the traced scene of the level as it stands (every instance, drawn or
   only surveyed, world transform, material and texture names, flags) and every actor (class, name, location,
   rotation, collision, mesh, navigation points and their links), written to `EnhancedSCCT/LevelDump/<map>/`.
   The layout cage for authoring and the walkable space for checks come from it.
2. **Materials** (below): typed materials with texture channels and custom HLSL.
3. **Remake scene layer**: a level's remake folder lists glTF files placed in world space; the path tracer adds them as
   instances, hides the original geometry they replace, keeps everything dynamic (characters, doors, movers, pickups,
   breakables, particles).
4. **Map file**: the separate .scl, its loading in place of the original, the editor round trip.
5. **Content**: terrain and cliffs, cave with the sea opening, fort kit, bridge, lighthouse, props, vegetation, sky.
6. **Checks**: clearance of new geometry against the walkable space (navigation points, collision, camera), frame
   comparisons at fixed spots, performance.

## Remake scene layer

Runtime remakes are per-level overlays configured with `Remake = <folder>` in that map's path-tracing ini section.
Relative folders resolve from `System\plugins`; `scene.json` lists placed-world-space glTF files and hide rules. An
overlay is loaded by the loose asset workers, its glTF materials are uploaded as mesh-owned loose materials, and each
part is traced as a static instance that the game never draws. Remake geometry uses the same opaque PBR ray path and
shadow behavior as loose replacement meshes, while retaining each glTF material name for `.ptmat` binding.

Hide rules apply only to static original meshes and world-space BSP pieces. They may target a mesh path, a path near an
anchor, a material name, a BSP material, or an instance key. Dynamic actors, skinned geometry, movers, particles,
ocean/seabed and sky remain visible. Rule hits are counted once at level load; unmatched rules are warned about.

The remake static geometry arena reserves roughly six million additional vertices and twenty-four million indices.
The game-side scene reports actual remake geometry use at load. The first verification overlay is a textured displaced
sea slab and a lighthouse-side pillar, with one original rock hidden; both assets stay clear of walkable space.

Remake instances refresh their seen frame each update, since the ordinary undrawn-mesh mask otherwise drops persistent
instances from camera rays after the initial build. The Release build and the in-game lighthouse timedemo both passed:
the scene loaded two meshes (5.4 MB of geometry, plus their uploaded material maps), and the key hide rule removed one
original instance. A level-start camera capture shows both remakes in the traced scene with the embedded rock textures.

## Map file

The map stays named `01_Lighthouse.scl`, so mission localization, sound banks, loadout and per-level path tracing
settings continue to use the stock package name. With `[MapRemake] Enabled=1`, the game redirects any `.scl` file
opened from `Data\Maps` to the same filename under the configured subfolder. `Folder=Remake` means
`Data\Maps\Remake\01_Lighthouse.scl`; change `Folder` to another relative subfolder under `Data\Maps` as needed.
An existing candidate is required; when it is absent, the original path is opened. The redirect hooks the game's
`CreateFileA` and `CreateFileW` imports, and `EnhancedSCCT.log` records each redirected path once. The appended Havok
block is part of that same file open, so the engine reads the redirected package and its Havok data together. Old
saves remain full level snapshots and do not depend on this source file redirect.

**Redirect and editor round-trip proof (2026-12-15):** the Release Win32 build produced
`bin\Release\EnhancedSCCT.asi`. The redirect was first checked with a stock map copy. The editor automation then
loaded `Data\Maps\01_Lighthouse.scl`, saved it unchanged as `Data\Maps\Remake\01_Lighthouse.scl`, and exited. Both
`Exec('MAP LOAD ...')` and `Exec('MAP SAVE ...')` returned `1`; the command file ended in `.done`. The saved map is
3,621,663 bytes, retains the Unreal package version 100 / licensee 124 header and an appended `hkWorld` block. The
game subsequently selected that file through the redirect, captured a level frame, walked forward, quicksaved and
reloaded. See `artifacts/map-remake/lighthouse_editor_roundtrip_quit/EnhancedSCCT.log`,
`artifacts/map-remake/lighthouse_roundtrip/01_Lighthouse.scl`, and
`artifacts/lighthouse_remake_roundtrip/EnhancedSCCT.log` plus the before/after PNG captures.

**Editor automation:** `editor_launch.cpp` accepts `[Editor] CommandFile=EditorCommands.txt`. The UTF-8 command
file is read relative to `System\plugins`, claimed as `.running`, and processed on the editor UI thread. Blank lines
and lines starting with `#` or `;` are ignored. Each command and return value is logged; completion produces `.done`
or `.done.failed`. `QUIT` posts a thread quit message after the commands finish. The ASI waits until the editor has
ticked 60 times and startup modal dialogs are closed. It reads `GEditor` from `SCCTEd.dll`, locates the secondary
`FExec` interface at object offset `+40`, verifies vtable slot 0 against the DLL's `Exec` address, and passes the
`FOutputDevice` object stored in the game's `GLog` global.

**SCCTEd builds:** `SCCTEd.dll` is prebuilt and exports only `SCCTEd_Register` and `SCCTEd_Report`, and its builds
differ: the GitHub release `Enhanced-SCCT-v1.0.7z` (what EnhancedLauncher.exe installs, 3,449,344 bytes, PE timestamp
`6B1CDBC0`) moved every function of the earlier preview build (3,437,056 bytes, `6B135FFC`). `sced_locate.hpp` finds
`GEditor`, `UEditorEngine::Exec`, `MakePatrolInfo`, the `STATICMESH ADD NAV=TRUE` nav mesh factory and the brush CSG
entry by code patterns both builds share. A pattern that misses in a known build falls back to that build's table
entry, with a warning. An unknown build with a missed pattern logs `unsupported SCCTEd.dll build`, and the features
that need the missing address stay off. Every build's addresses are logged once as `EditorLaunch: SCCTEd.dll ...`.
`tools/sced_locate_test.exe [SCCTEd.dll ...]` checks synthetic images and, given SCCTEd.dll files, that the patterns
find the table's addresses. It reads the files as data and never loads them. This interface adjustment is necessary; calling slot 56
on the primary vtable passed the wrong `this` pointer and hung inside `Exec`.

The reusable runner is `tools/run_editor_map_commands.ps1`. Its default command file is:

```text
MAP LOAD FILE=..\Data\Maps\01_Lighthouse.scl
MAP SAVE FILE=..\Data\Maps\Remake\01_Lighthouse.scl
QUIT
```

Run it from the worktree with `powershell -File tools\run_editor_map_commands.ps1 -Asi bin\Release\EnhancedSCCT.asi`.
Use `-CommandFile <path>` or `-Commands <line1>,<line2>` for another operation and `-Label <name>` to preserve a
run's log and backups. It installs the worktree ASI and temporary `[Editor] Enabled=1` settings, starts
`System\UnrealEd.exe`, closes startup `#32770` dialogs through `DialogGuard`, captures both logs, and restores the
installed ASI, INI and log before releasing the game lock.

**Step 4 status (not proven):** `data/MapRemake/RemakeBox.ase` is a small bright red box based on the editor's
`TexPropCube.ase` fixture. Two editor imports crashed during the first import log call. The dump showed the call
through `FOutputDevice::Serialize` using the address of the `GLog` global slot as an object, so its apparent vtable
was actually data. `EditorOutputDevice()` now dereferences the global slot to pass the stored object pointer and logs
the object's vtable and first `Serialize` entry before each command. The corrected build succeeded, but runtime
confirmation is still required: the shared `D:\git\EnhancedSCCT\.wt\game.lock` remained present with no
`splintercell3.exe` process for the full 30-minute retry window. `run_editor_map_commands.ps1` timed out before
acquiring it and made no install changes. Do not treat the ASE import, package save, visible actor, or collision as
proven. Retry `artifacts/map-remake/EditorCommands.addbox.txt` through
`tools/run_editor_map_commands.ps1` after the lock is released, then test the saved map in game by walking into the
box. AI patrol and old-save reload also remain unchecked. Editor saves rewrite package offsets and rebuild Havok;
the earlier quicksave/reload proves the unchanged round-trip block loaded for that run, but does not prove navigation
rebuilds correctly or cover other AI routes and save states.

**Files added to the game install for the editor:** `System\UnrealEd.exe`, `System\EdSplash.bmp`,
`System\plugins\SCCTEd.dll`, and `System\plugins\SCCTUcc.dll`, copied from `build\game-validation\System`.
Remove these four files to undo the editor installation. The original `System\plugins\EnhancedSCCT.asi` and
`EnhancedSCCT.ini` were backed up and restored after testing. The temporary `Data\Maps\Remake\01_Lighthouse.scl`
copy was removed, so the redirect currently falls back to the original until a remake map is placed there.
The verification run also replaced `System\plugins\EnhancedSCCT.log`; its original contents were not backed up, so that
generated log could not be restored. All other modified install configuration and plugin files were restored.

## Materials

### Implementation notes (2026-12-15)

- The existing `pt::loose::ParseJson` parser and `LoadMap` image decoder are the material loader's shared building blocks;
  material textures should enter through the existing bindless texture allocator so the game's 32-bit address-space and
  texture-budget limits remain in force.
- Material records use index zero as the no-material sentinel. The instance record and shader record layouts must be
  updated together and checked at compile time before the buffer is bound in every tracing pass.
- The custom shader path is a runtime enhancement: a compile failure or unavailable 64-bit dxc must leave the bundled
  shader active, while the built-in material factors and textures remain available.
- Scene-level source material names are matched case-insensitively. glTF names are looked up against the material library
  before their own decoded maps are used.
- Implemented: CPU `.ptmat` records and bindless map uploads; per-frame GPU buffers; glTF-name and per-level game-material
  bindings; the shared material evaluator in primary, bounce, glass, alpha-test and shadow paths; offline shader embedding;
  and the 64-bit runtime dxc/cache/PSO-swap path. The default custom-material switch is empty, so offline builds need no
  custom HLSL.
- Included CC0 ambientCG Rock030 and Bricks008 maps with source IDs in the Materials README. Rock030 has the rain-wet
  custom HLSL sample. The game test confirmed `BeachRock01_LGH`, `BeachSand_LGH`, `FortConcreteBrick2_LGH`,
  `oldcement_01_LGH`, and `lightHouseStones_LGH` as real 01_Lighthouse material names.
- Relative `MaterialPath` entries are rooted at the game's `System` directory. The shipped material folder is under
  `data/System/plugins/EnhancedSCCT/Materials`; this repository has no separate installer manifest to update.
- `01_Lighthouse` binds `BeachRock01_LGH` to Rock030 and `FortConcreteBrick2_LGH` plus `lightHouseStones_LGH` to
  Bricks008. The first path test exposed that the configured material folder was being rooted at the wrong directory;
  after correcting it, the level load reported both records and uploaded their maps. Their height maps also built
  relief meshes through the existing loose relief path.
- End-to-end game verification used `run_game_test.ps1` with this worktree's ini and material folder copied into the
  game install (the script's `-RepoLevelIni` reads the main checkout, so that option was omitted). The committed
  build's bound final frame is
  `C:\Users\domin\AppData\Local\Temp\claude\s\930857706995\scratchpad\captures\materials_final_committed_bound.final.png`;
  its no-binding comparison is
  `C:\Users\domin\AppData\Local\Temp\claude\s\930857706995\scratchpad\captures\materials_helpers_unbound.final.png`.
  Both are the Lighthouse timedemo view. The bound albedo layer shows Rock030 across the foreground shore, and its log
  confirms both loaded records, all three bindings, relief builds, custom compilation and 14 pipeline swaps. The log is
  `materials_final_committed_bound.log` beside the captures.
- The runtime compiler uses the 64-bit Windows SDK dxc or `System\plugins\EnhancedSCCT\dxc\dxc.exe`, writes its
  generated source and hash-keyed blobs beneath `System\plugins\EnhancedSCCT\ShaderCache`, and leaves the bundled
  shaders in use until a complete set of pass blobs is ready. This run exercised a cache build and frame-boundary PSO
  replacement, including the emitter passes.
- The custom shader helpers normalize triplanar projection weights and use full 3D lattice noise; the Rock030 streak
  function samples world height through `PtNoise3`. After those helper fixes, offline shader compile and Release Win32
  MSBuild passed again. The committed build's Lighthouse run exercised a hash-keyed cache hit and emitted the complete
  final frame above.
- A separate temporary game probe loaded and bound `masked`, `glass`, `water`, `foliage`, and `emissive` records to
  Lighthouse materials. Its complete frame is
  `C:\Users\domin\AppData\Local\Temp\claude\s\930857706995\scratchpad\captures\materials_type_probe_warn_once.final.png`;
  its log records each probe type and binding. Probe `.ptmat` files stayed in the ignored `build` directory and were
  removed from the game install after the run. `Material.*` names are checked after the initial scene has had 120 frames
  to expose streamed materials, and an unmatched key is reported once.
- The glTF-name path was exercised in game with a temporary one-triangle replacement at
  `01_LightHouse_OBJ.Terrain.BeachRock01_LGH.gltf`, whose glTF material is named `Rock030`. The log reports
  `loose assets on (textures on, meshes on)`, `loose mesh 01_LightHouse_OBJ.Terrain.BeachRock01_LGH: Rock030`, and
  `loose mesh material ...:Rock030`; the scene writer resolves that name through `MaterialByName` to the same loaded
  record used by `Material.BeachRock01_LGH`. Its final frame is
  `C:\Users\domin\AppData\Local\Temp\claude\s\930857706995\scratchpad\captures\materials_gltf_name_binding_verified.final.png`
  and the corresponding log is `materials_gltf_name_binding_verified.log` beside it. The temporary glTF and its binary
  were removed from the game install after the check.
- `LooseAssets` and `LooseMeshes` are read from the per-level `EnhancedSCCT_PathTracing.ini`; `run_game_test.ps1`'s
  `-ExtraPathTracing` writes the general plugin ini instead, so the mesh check set those two switches in the lighthouse
  section directly. The original installed per-level ini was restored after the run.
- Verification: `tools/pathtracing/compile.bat` and Release Win32 MSBuild both pass after the shared evaluator, relief,
  emissive and foliage integration changes. Game-tested behavior covers the opaque PBR materials, their custom HLSL,
  relief mapping, runtime cache and pipeline replacement, both original-material and glTF-name binding paths, and live
  routing for each material type.
- An earlier startup attempt reported `E_OUTOFMEMORY` while making the fog PSO. A later run with the same build succeeded;
  per-PSO memory instrumentation showed pipeline setup stayed within the 32-bit process address space, so the failure
  appears transient. The temporary per-PSO logs were removed.

A material is a file `<Name>.ptmat` (JSON) in a material folder, optionally with `<Name>.hlsl`.

```json
{
  "type": "opaque",            // opaque | masked | glass | water | foliage | emissive
  "textures": {                // file names next to the .ptmat (dds or png); all optional
    "albedo": "Rock_albedo.png", "normal": "Rock_normal.png", "height": "Rock_height.png",
    "roughness": "Rock_rough.png", "metallic": "Rock_metal.png", "orm": "Rock_orm.png",
    "opacity": "Leaf_opacity.png", "emissive": "Lamp_emit.png"
  },
  "factors": {
    "albedo": [1, 1, 1], "roughness": 1, "metallic": 0, "opacity": 1, "emissive": [0, 0, 0],
    "normalStrength": 1, "heightScale": 2.0, "ior": 1.5, "transmission": 0, "alphaRef": 0.5
  },
  "uv": { "scale": [1, 1], "offset": [0, 0], "space": "mesh" },   // mesh | triplanar (then "triplanarScale" cm)
  "relief": true,              // trace the height channel as relief where the renderer can
  "hlsl": "Rock.hlsl",         // optional custom code, below
  "params": [[0, 0, 0, 0]]     // up to 8 float4, i.params[n] in the HLSL
}
```

The HLSL defines one function. The output arrives filled from the textures and factors; the code changes what it wants:

```hlsl
void Material(in PtMaterialInput i, inout PtMaterialOutput o)
{
    float wet = saturate(i.rain * (1 - i.shadingNormal.z * 0.5));
    o.albedo   *= lerp(1, 0.55, wet);
    o.roughness = lerp(o.roughness, 0.08, wet);
}
```

`PtMaterialInput`: world position (cm), shading and geometric normal, tangent frame, uv, vertex colour, time, rain
(0..1), ray kind (primary, bounce, shadow), params, the material's texture slots with `PtSample(i, slot, uv)` and
`PtTriplanar(i, slot, scale)`, noise helpers. `PtMaterialOutput`: albedo, normal (tangent space), height, roughness,
metallic, opacity, emissive, transmission, specular (dielectric F0 scale).

Types: **opaque** PBR surface; **masked** cut where opacity < alphaRef; **glass** thin glass tinted by albedo, opacity
its cover; **water** the traced water (refraction, ripples, caustics); **foliage** masked, two-sided, light through it
by transmission; **emissive** opaque with emission that feeds the emissive surface lights.

Binding: a glTF material name of the remake scene names its `.ptmat`; `Material.<game material> = <ptmat>` in a
level's section binds a material of the original level.

Custom HLSL is compiled at level load, off the game's thread, by a 64-bit dxc process, into the path tracer's passes;
the result is cached by the hash of the sources. Until it is ready the materials show their textures and factors.
Materials with the same HLSL file share one function. The pipelines are made one a frame; the driver compiles them
inside the 32-bit game, and the first time a set is new to it that takes about 1.2 GB of address space for a while.
When that runs out, the log says "PSO creation failed" and the built-in passes stay (textures and factors, no custom
code); the set is then remembered (ShaderCache\last.txt) and made at the next start, before a level takes the room.
A set that was live is remembered too: the next start makes its pipelines instead of the built-in ones, so a level
with the same materials needs no compile.

Where each channel is read (the traced passes have no registers to spare: a pass that spills to scratch returns
blocks of garbage on RDNA4, so every evaluation reads only what its caller uses, `PT_EVAL_` bits in
pt_material.hlsli; a map not read leaves its channel at the factor, so the custom function sees a value in each):

- The camera's surface: albedo, normal and height where it is met, roughness and metallic where it is lit: the custom
  function runs for each. The material replaces the game's maps there (no game normal map or parallax under it).
- Glow: the camera and bounces show the material's emissive colour, which goes into its instance's own emissive on the
  CPU. An emissive map, and what the custom function writes to `o.emissive`, light the scene only through the
  emissive surface lights (type emissive).
- Alpha tests of every ray (type masked): the opacity map (else the albedo's alpha) at the mesh uv, times the opacity
  factor, against alphaRef. Not triplanar, not the custom function.
- Glass layers and panes a shadow ray crosses: albedo and opacity, with the custom function. Bounces: albedo,
  roughness, metallic, opacity and emissive at mip 2, with the custom function; no normal and no height map (the
  function sees a height of 0.5). The height map read in the bounce faulted the GPU on RDNA4 (2026-12-15: the
  driver's code took the texture's address from a register holding a float; the DXIL was right), and only in the
  passes compiled with custom functions, where the read is live (`PT_EVAL_BOUNCE`).
- Triplanar maps take one of the three planes per sample, drawn by their blend weights (stochastic triplanar): only
  in the narrow blend band does it change from frame to frame, and the denoiser blends it. The mip follows the pixel's
  footprint on the camera's surface (`i.lod`).

### Faults found while bringing it up (2026-12-15)

- The material table is root parameter 11 of every signature built on `PT_RS_BASE`, which moved each pass's own
  parameters up by one. The ocean's and the water's root constants stayed at 12, on their descriptor tables: the
  GPU read through a broken table (a page fault a few seconds into the level, with no material bound). They are at 13.
- A device removed report names the pass: every pass's end sets a marker (pt_backend_timing.cpp TimeStamp), and the
  report counts the markers the GPU passed (`DRED: N markers passed of M; the whole list: ...`): 1 begin, 2-4 vg,
  5 scene, 6 emitters, 7 water, 8 primary, 9 direct, 10 caustics, 11 indirect diffuse, 12 indirect specular,
  13 reflection, 14 fog. The log also gives the bindless textures' GPU address, to read a fault's address against.

## Open after merging the sky and the editor work (2026-12-15)

The merged branch (remake materials plus `Sky = storm`, `SkyWeather = 1`) ran three lighthouse saves without a GPU
fault (run `test_saves\runs\remake_merged`). Open points:

- **Cold custom compile still runs out of address space.** A shader change makes the remembered set stale, so the first
  start compiles it in game: `PtPrimaryCS` failed with 8007000E at 197 MB free, the set was remembered, and a later
  29 MB readback failed and turned path tracing off for that session. The next start made all 14 passes from the set.
  With the set, the open-sea save still ends at 67 MB free after screenshots: the remake leaves little room.
- **Fog does not follow the storm sky.** Fogged remake cliff and sea stay lavender while the storm sky behind them is
  dark grey-green, so the cliff's silhouette is a hard bright edge against the clouds.
- **A dark vertical sliver** sits in the remake cliff in the open-sea view; it is not in the run before the sky merge.
- Not merged: the sky worktree's uncommitted moon disc (`smoothstep(0.30, 0.34, moonAngle)`, a fixed 17-degree disc)
  and the editor's collision-box tooling (WIP commit on `remake/scl`, unproven).

## Playable Lighthouse geometry through SCCTEd

Use `tools\mapedit` with the matching EnhancedSCCTEngine build. See its `docs/map-editing.md` for the walkthrough and `docs/map-bundle.md` for the v1 manifests. The workflow changes collision and the saved level. The renderer's material overrides remain separate.

1. Reserve the shared install, close the game and editor, then run `game_install.ps1 -Install` with a clean snapshot and Release Win32 build. The scripts use machine-specific paths and a disposable profile. Keep the reservation until restore verifies both the install and profile.
2. Run `export_bundle.ps1 -Map 01_Lighthouse`. Import `build\mapedit\bundle\01_Lighthouse` into EnhancedEditor. The base is locked. Use the edits layer, then **Map → Export edits**. Keep the bundle local. Missing OPSAT and fan meshes affect preview only.
3. Run `apply_edits.ps1 -Edits <project>\edits -After build\mapedit\after.t3d`. Keep the source level.t3d available so the tool can preserve the three trigger movers. Compare the reload with `python tools\mapedit\bundle.py actors build\mapedit\bundle\01_Lighthouse\level.t3d build\mapedit\after.t3d`. The output is `Data\Maps\Remake\01_Lighthouse.scl`.
4. Use `run_game.ps1 -LevelStart -Demo '' -Remake 1 -SettleSec 20 -Walk w:3500 -SaveLoad -Label ramp -TimeoutSec 300` in PowerShell 7. Check the redirect and TraceSam positions in `build\mapedit\game\ramp.log`. Start through the menus. An older save restores its own level. Use `-Remake 0` for stock comparisons and `-TraceAI 500` for path samples when guards are active.
5. For a template use `-Folder Template -Name 01_Lighthouse` on apply and `-RemakeFolder Template` on the game run. Verify the reloaded doors with `python tools\mapedit\check_template.py build\mapedit\bundle\01_Lighthouse\level.t3d build\mapedit\after.t3d` before testing saves. Keep the runner active until it closes SCCTEd. Apply command files leave shutdown to the runner because QUIT can crash after saving either kind of map.
6. Run `game_install.ps1 -Restore` immediately after a crash or when finished. Generated SCLs inside the install disappear on restore. Keep projects and evidence in the worktree.

### Compare guard paths on Lighthouse

Use the Release plugin from this branch. Start from the menu on each run with the ramp applied under Remake. In PowerShell 7 launch a separate runner for each test. Check that the first run finishes cleanly before starting the second.

```powershell
$common = @('-LevelStart','-Demo','','-SettleSec','20','-TimeoutSec','300','-PathTracing','1',
            '-ExtraDev','ZoneFlyAt = 4476 -1243 388','-AfterLoadKeys','^^',
            '-Walk','d:1600,a:900,w:800','-AfterMs','16000','-TraceAI','100','-DisplayMode','1',
            '-ReliefWaitSec','0','-Burst','1','-DumpFrame','0')
pwsh -NoProfile -File tools/mapedit/run_game.ps1 @common -Remake 0 -Label cave_stock
pwsh -NoProfile -File tools/mapedit/run_game.ps1 @common -Remake 1 -Label cave_ramp
python tools/mapedit/compare_ai.py build/mapedit/game/cave_stock.log build/mapedit/game/cave_ramp.log --prefix 600
```

This route requires path tracing for the existing ZoneFlyAt test setting. It starts Sam near EInfoPoint59, above the cave entrance. Look for the flight to roughly (4416, -1243, 348), followed by the two Page Up inputs that return him to walking. The approach from the beach gave no path samples even after 90 seconds. Loading an old save bypasses the map under test.

The comparison checks the redirect and pairs active pawns by actor name. Review the endpoints, distance travelled and ordered separation in game units (100 per metre). The separation is the smallest maximum distance between matched samples when both tracks are followed in order, allowing different speeds. Sampling and timing can change the last point. This measures the existing guard paths, without adding navigation to the ramp.

For a second patrol in the courtyard, change the target to `ZoneFlyAt = 4180 -2112 960`, the walk to `s:1450,d:400`, and `-AfterMs` to `8000`. Use fresh labels. Patrol activation can vary. A run with no samples is inconclusive. The optional `--prefix 600` also compares the first six metres when the recordings end at different points. The report always includes the full lengths and separation.

## Gameplay authoring tests on 01_Lighthouse

The companion editor on eng/gameplay-live calls `tools/mapedit/play_from_here.ps1` from PowerShell 7. Build the Release Win32 plugin, prepare the disposable test install with game_install.ps1 and close the docked SCCTEd session. Supply the mod worktree root and the original bundle directory in the editor. `-ValidateOnly` skips the game. Restore the test install when finished and immediately after any crash.

The runner consumes edits.json, paste.t3d and camera.txt. For each patrol it selects one exported navigation surface covering the guard and all stops. The template retains those source meshes. PLUGIN BIND repairs the references by tag after paste. PLUGIN PATROL builds the ordered LevelInfo array with SCCTEd's own patrol tool. PLUGIN STARTAT moves the sole player start on the separate map. The runner reloads that map to check references, patrol order, waits and start, then checks SCCTEd's NAVMESH BUILD report. Leave stock BSP and lighting intact for gameplay-only edits. A full world rebuild changed the existing cave patrol. Scripts and illumination for new geometry need separate verification.

`build/mapedit/play_<pid>` holds SCCTEd logs. The corresponding game log and frames are under `build/mapedit/game`. TraceSam samples on input events. It also logs soldier coordinates and gameplay state at most twice per second. TraceAI steering samples are independent of these snapshots. TraceObjectives status 1 records objective completion. The sound trigger visited flag records activation, without measuring sound output.

For this layout the west-facing door has yaw -16384 and code 5. The camera approaches toward positive X. Walk steps for the verified Lighthouse interaction were `w:1810,shot:400,use:2800,w:1400,shot:700,use:2300,mouse:-100,shot:200,click:400,shot:100,shot:1500,w:2300,shot:1000,use:2700,shot:200,w:1600,s:12`. The template used `w:1250,shot:400,use:2800,w:630,shot:700,use:2300,mouse:-100,shot:200,click:400,shot:100,shot:1500,d:230,shot:800,use:2700,shot:200,w:1600,s:12`. These timings and the mouse delta depend on camera alignment, movement speed and input settings. Inspect the shot frames and confirm the player passes the hinge after door status changes to 1.

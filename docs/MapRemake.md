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
`FOutputDevice` object stored in the game's `GLog` global. This interface adjustment is necessary; calling slot 56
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
    float wet = saturate(i.rain * (1 - i.normal.z * 0.5));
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

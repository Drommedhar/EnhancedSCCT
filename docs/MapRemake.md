# Map remake

The original maps get new meshes, textures, materials and sky; the game logic (actors, AI, triggers, scripts,
objectives) stays as it is. The traversable space stays the same: new geometry never reaches into the space Sam,
the AI or the camera move through. 01_Lighthouse is the first map.

## Decisions (2026-12-14)

- The remake is a separate map file of the same mission (`01_Lighthouse_Remake.scl`), loaded instead of the original
  when the mod's setting is on. The original file and old saves stay intact.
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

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

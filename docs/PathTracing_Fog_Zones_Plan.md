# Path tracing plan: per-lamp fog, fog in F9 per zone, fog from the game's effects, whole level traced

Status 2026-12-13: the user answered the questions (end of the file) and gave the go. **Built and committed:** topic 1,
2A and 2B (2B taken right after 2A, before topic 4: the BSP lookup it needs was already there from 2A), topic 4 step 0
and topic 4 parts 1, 3, 4 and the first half of 5 (see "As built" in topic 4), and topic 3 (see "As built" there).
**Next:** the user's look at both and the saves the plan asks for on other maps. `PathTracing.WholeLevel` is a player
setting, on by default (the user, 2026-12-13); run_saves passed on it (runs\full_20261213_topic34c).

What the build found, for the record:

* **Zones.** SCCT's model has no zone table (UE2's `FZoneProperties` with its visibility sets is not there). The zone
  count is at model+0x118 and goes past 64 (lighthouse 41, bank 56, cargo 68, penthouse 75, Hokkaido 80). A point's
  zone comes from the model's BSP (the node array at model+0x58, 128 bytes a node: plane at +0, back/front child at
  +40/+44, back/front zone bytes at +92/+93), walked from the root; the last node's front zone is the point's zone. The
  scene node's `ViewZone` reads 0 on most frames before the render, so the camera's zone is the BSP walk at the view
  origin too (both agree where `ViewZone` is set). The zones' actors are the ZoneInfos, by their `Region.ZoneNumber`.
* **Zone keys (Q5).** A zone is keyed by its ZoneInfo's name where that ZoneInfo is its alone (`EZoneInfo11`), else
  `Zone<N>`. Lighthouse: the beach by the fog lamp is zone 28 `EZoneInfo11`, the cave tunnel zone 21 `EZoneInfo6`.
* **2B on the GPU.** The fog reads a buffer of the zones' values (256 rows) and the BSP nodes (32 bytes each), and
  walks the BSP per fog cell with a plain loop: no scratch (RGA: 0), 0.03 ms on the bank save.
  `PathTracingDev.FogZoneView = 1` colours the fog by zone.
* **Not done yet in 2A:** the survey's `ZoneWalk` still clamps the zone count to 64 (`pt_capture.cpp`), which topic 4
  changes.

## Decisions (the user's answers, 2026-12-13)

| # | Decision | What changes in the plan |
| --- | --- | --- |
| Q1 | The lamp's factor acts **after** the cap and may go past it | A lamp's fog light is `factor × min(light, FogLightMax)`. Its sample clamp `FOG_SAMPLE_MAX` is scaled by the same factor. |
| Q2 | No level default: 1 for every lamp without an entry | No `EmitFog` key |
| Q3 | Each zone's fog **in its own space** | 2B is in the plan (after topic 4). 2A stays as the editor step. |
| Q4 | Every fog key may differ per zone except `FogRange`, `FogHide` and the sources | As proposed |
| Q5 | Key naming decided from the game's zones | See the naming rule in 2A |
| Q6 | F9 opens in placed mode too | Only the Fog tab shows there |
| Q7 | A source adds **density only** | No `colour` on `FogSource.` and no tint in the density volume |
| Q8 | Only materials with a `FogSource.` entry feed the fog. **F9 lists the candidate materials.** | A "Fog sources" list in the Fog tab (topic 3) |
| Q9 | A hidden beam that no longer glows as a card is expected | As planned |
| Q10 | The leak: **you can look into the cave from outside** | Topic 4: culling back faces is required, not an extra. The zone set alone can't stop it while the cave mouth is in view. |
| Q11 | Stand-ins are declared per level, with **`MOCKUP` as the default** | `MOCKUP` matches are stand-ins unless the level says otherwise. `TraceSkip` adds names. |
| Q12 | "Whole map" = every zone of the loaded level | As planned |
| Q13 | Every switch starts in `[PathTracingDev]` | It moves to `[PathTracing]` once approved |

How this plan was made: three planners read the code on their own, Claude (Opus), Codex (gpt-6-luna) and Gemini
(Antigravity, pro tier). This file merges them. Where they disagreed, the choice taken and the reason are given. The
code claims that carry the design were checked by hand. They are marked *checked*, and anything not checked is marked
*unverified*.

The four topics, in the user's words:

1. Per emissive vol fog multiplier/divider
2. Fog control in F9 menu (with per game zone setting per level)
3. Ingame Fog/Mist/Lightbeam particles drive the volumetric fog and by itself are invisible
4. Keep whole map loaded without standins and make sure that indoor scenes that only have inside walls dont show stuff
   behind it (like the lighthouse cave)

Rules every topic keeps:

* Look values go per level, and now per zone, in the one `EnhancedSCCT_PathTracing.ini`. There are no global look
  sliders and no new ini.
* Light comes only from emissive surfaces.
* Each feature has its own switch, and the code stays in.
* Path tracing or the original renderer, never a hybrid.
* Work is spread over frames rather than costing frame rate.
* The given data is loaded as given; anything that is skipped is written to the log.
* Scratch memory stays at 0 on RDNA4.
* Each feature gets a regression save, and `run_saves.ps1` runs before every commit.

---

## 1. A fog factor for each emissive lamp

**What it does.** Each `Emit.` entry can carry a factor for how much that lamp lights the volumetric fog. A factor
below 1 divides, above 1 multiplies, and 0 leaves the fog dark around the lamp. How bright the lamp makes surfaces
does not change. The level's `FogLights`, `FogLightMax` and `FogLightFalloff` stay as they are, and the factor sits on
top of them.

**Ini.** A new word, `fog <factor>`, in the existing entry syntax:

```ini
Emit.CeilingLight-03_CAR = 1.6 colour 1 0.92 0.6 fog 0.25
Emit.GlowON@ELantern4 = on fog 3
```

The usual lookup order applies: the `@<Lamp>` entry, then the material entry, then the `<Beginning>*` wildcard, then
the default of 1. It applies to every kind-3 surface light, including flashlight, flare, `steady` particles and
`inside` lamps.

**Data flow.**

* **Settings.** `EmitSettings::Value` gets `std::optional<float> fog`, handled by `Parse`, `Text` and `Given()`
  (`pt_emit_settings.hpp:39-51`, `pt_emit_settings.cpp:66-112, 258-276`).
* **Lights.** `pt::Light` gets `fogScale = 1` (`pt_scene.hpp:237-262`). `AddSurfaceLights` and `AddLampLight` set it
  (`pt_backend_scene.cpp:4414-4653`), and `WriteLights` writes it (`:5251-5261`).
* **GPU record.** The value goes into the light record's free word. The record stays 144 bytes. *Checked:*
  `LightRecord::reserved` (`pt_backend_internal.hpp:249`, `common.hlsli:155`) is read by no shader. `cookieU.y` would
  also be free for kind 3, because kind 3 reads only `cookieU.x` (`pt_shared.hlsli:1044`). Use `reserved`: it is
  plainer.
* **Fog shader.** In `InjectCS` (`pt_fog.hlsl:167-214`) the factor multiplies the light before the weight that picks
  among candidate lights, so a lamp at 0 is never picked and costs nothing.

**F9 editor.** A "lights the fog ×" slider in `EditValue` (`pt_emit_editor.cpp:222-311`). It is logarithmic from 0 to
10, shows "(default 1)" while unset, and is there for material and lamp entries alike.

**Switch.** `[PathTracingDev] FogPerLamp = 1`. At 0, every lamp's factor is 1.

**Cost.** One extra float read for each candidate light. Nothing needs to be spread over frames.

**Limits.**

* The factor multiplies after the cap (Q1): `factor × min(light, FogLightMax)`, so a factor above 1 can go past the
  cap. That lamp's `FOG_SAMPLE_MAX` clamp (`pt_fog.hlsl:26, 212`) is scaled the same way, or the clamp would hold it
  back again.
* The old picked-point emissive path (`EmissiveLightList = 0`) has no light records, so the factor does nothing
  there. The log says so once.

**Test.** `lighthouse_fog_lamp` (emissive variant) and `lighthouse_emissive_cave_lamp` with the lamp at `fog 0`,
default and `fog 4`. The fog glow goes, stays, then grows, and the walls stay the same. New save:
`lighthouse_fog_per_lamp`.

---

## 2. Fog in the F9 editor, per level and per zone

### 2A. The editor and the camera's zone (first step)

**What it does.**

* F9 gets two tabs, **Lamps** (as today) and **Fog**.
* The Fog tab edits every `Fog*` key live, either for the whole level or for one zone of the level, and saves into the
  map's section.
* F9 opens whenever the volumetric fog is on, not only in emissive mode (Q6). In placed mode only the Fog tab shows.
* Today F9 opens only with `EmissiveSurfaceLights()` (`pt_emit_editor.cpp:92, 653-655`).

**Zone identity.**

* A zone is its BSP zone number.
* The editor labels it with its ZoneInfo actor's name (`Lights::ActorName`, `pt_lights.cpp:1668`) and shows
  `InteriorZone`.
* **Naming rule (Q5): decided from the game's zones.** The first build step logs a zone census of all 11 maps: zone
  number, ZoneInfo name, `InteriorZone`, and how many zones share each name. Zones without a ZoneInfo all report
  `LevelInfo0` (`pt_lights.cpp:360-367`). The rule I will apply unless the census says otherwise:
  * a zone whose ZoneInfo is its own is keyed by that name (`FogDensity@ZoneInfo4`);
  * a zone that shares its actor (`LevelInfo0`) is keyed by its number (`FogDensity@Zone7`).

  The census and the rule taken go into this file before the keys are written.
* The camera's zone comes from the main view's `ViewZone` (`pt_capture.cpp:81`). *Unverified:* whether that field
  holds the BSP zone index. The first build step logs it while walking from the beach into the lighthouse cave.

**Ini.** Same `@` convention as the Emit entries:

```ini
[01_Lighthouse]
FogDensity = 0.08
FogDensity@Zone7 = 0.01        ; the cave (ZoneInfo name in a comment the editor writes)
FogColour@Zone7 = 14 16 20
```

* Each key is looked up in this order: the map's `key@ZoneN`, then the map's `key`, then `[Default]`, then the game's
  own ZoneInfo fog.
* This goes in `LevelSettings::Key(key, zone)` (`pt_level_settings.cpp:74-88`).
* `FogRange`, `FogHide` and the topic 3 sources stay per level. A per-zone `FogRange` would reset the fog cells'
  history and make the fog pop.

**Changes inside.**

* **One shared ini writer.** The section rewriter in `EmitSettings::Save` (`pt_emit_settings.cpp:352-475`) moves to
  `LevelSettings::WriteSection(map, edits)`, and Lamps and Fog both save through it.
* **Unsaved edits overlay.** `LevelSettings` gets an overlay of unsaved edits with its own generation counter. Without
  it, dragging a slider would change `Generation()` every frame and make `EmitSettings::Sync` read the file every frame
  (`pt_emit_settings.cpp:144-148`).
* **Per-zone values.** `pt_volume_fog.cpp` keeps one resolved `Level` for each zone it has seen, and `Resolve`
  (`:179-227`) takes the camera's zone.
* **Zone changes.** When the camera crosses a portal, the values switch at once. The fog cells keep 90% of their
  history each frame (`FOG_KEEP`, `pt_fog.hlsl:233`), so the switch shows as a fade of about 20 frames. Gemini
  proposed an extra CPU blend of about 0.75 s. Leave it out unless the switch is seen to pop.

**Fog tab.**

* At the top: the map, the zone the camera is in (with its name and Interior flag), and the choice between **this
  zone** and **whole level**.
* One control per `Fog*` key, each showing where its value comes from (zone, level, `[Default]` or the game). A
  "remove zone value" button per key.
* "From game" buttons for density and colour, and "camera height" for `FogBaseHeight`.
* A list of the level's zones with "go to", reusing the editor's fly-to.
* One Save button for both tabs.

**Switch.** `[PathTracingDev] FogEditor = 1`. `FogPerZone = 1` decides whether `@ZoneN` keys are read at all. A
`FogEditorTest` test switch drives the tab the way `EmissiveEditorTest` does (`pt_emit_editor.cpp:487-588`).

**Cost.** CPU only, and only while editing.

### 2B. Fog by place, not by the camera's zone (the user chose this: Q3)

With 2A, the camera's zone decides the fog everywhere on screen. Standing on the beach, the cave mouth shows beach fog.
For each zone's fog to sit in its own space:

* **Zone grid.** A coarse 3D grid of zone numbers over the level's bounds (for example 256-unit cells), filled at level
  start by the game's own point-to-zone lookup. In UE2 this is `UModel::PointRegion`; *unverified* in SCCT, and its
  address has to be found. The grid fills a slice per frame, behind the loading hold or spread over the first seconds.
* **Per-zone table.** The per-zone values go up as a small table on the GPU, with 64 zones at most in UE2.
* **Fog shader.** `Density()` and the colour terms in `pt_fog.hlsl` read the cell's zone and then its row: one texture
  read and one buffer read, with no loop and no scratch.
* 2B needs topic 4's zone work (the point-to-zone lookup is shared), so it comes after topic 4.

**Test (2A and 2B).**

* `lighthouse_fog_lamp` (beach) and `lighthouse_emissive_cave_lamp` (cave) with `FogDensity@Zone<cave> = 0`. The cave
  is clear and the beach keeps its fog. In 2B, the beach view of the cave mouth is clear inside the mouth as well.
* An editor-test run that edits, saves and checks the ini diff.
* New save at the cave mouth, `lighthouse_fog_zone_edge`.

---

## 3. The game's fog, mist and beam effects feed the volumetric fog and are not shown

**What it does.** Today `FogHide` only hides named draws (`pt_volume_fog.cpp:139-150, 229-281`, skipped in
`pt_capture.cpp:2631, 2681`). With this topic, a named effect (smoke and mist sprites, fog sheets, beam meshes) is
still hidden, but where it was it adds density, and optionally a tint, to the volumetric fog. The scene's lights then
light that medium, with shadows. The effect never becomes a light of its own, in keeping with the
emissive-surfaces-only rule.

**Ini.**

```ini
FogSource.GFX_SmokeBain_HOK_Brighten = 0.6                   ; density added at full alpha
FogSource.BeamLightHouse_LGH = 0.3 thickness 0
FogSource.LightBeam01_BH = hide                              ; hidden only, as FogHide today
```

* `FogHide` stays as it is: hidden, no fog. Only materials with a `FogSource.` entry feed the fog. This is declared
  data only: nothing that is only hidden today starts adding fog (Q8).
* Density only (Q7). The fog's colour stays the level's or the zone's.
* **F9 list (Q8).**
  * The Fog tab gets a "Fog sources" list of the level's candidate materials: the blended draws the fog survey's hook
    has seen in this level (sheets, sprites, beam meshes), with their material class and whether each is now a
    source, hidden only, or drawn.
  * Each row has a "source" toggle, a density slider and `thickness`, plus "go to" the nearest place the material was
    drawn.
  * Save writes `FogSource.` lines.
  * This needs the survey's per-material hook to run with the editor open. It is skipped today while hiding is on
    (`pt_capture.cpp:3460`), so the two have to work side by side.
* `thickness` gives a flat sheet a depth; 0 means the mesh's own volume.
* `FogSurvey` (`pt_fog_survey.cpp`) is the tool for finding the material names.

**Capture.**

* While the hide hook is inside a source material (`pt_volume_fog.cpp:254-264`), `CaptureDraw` and
  `CaptureTranslucentDraw` build the packet with `fogSource = true`. The packet keeps its vertex colour and texture and
  never takes `glow`. The draw stays hidden as now.
* Source instances get InstanceMask 0, so no ray ever hits them (`pt_backend_scene.cpp:3901`).
* Particles stay on the GPU, as they are already gathered there (`OnDynamicDraw`). *Checked:* reading a dynamic vertex
  buffer back on the CPU costs about 2 ms a draw (`pt_capture.cpp:471-473`), so the CPU never reads them.

**GPU, three steps, all in the same frame with no readback.** Gemini's layout is used for steps 2 and 3, Claude's for
the shape in step 1.

1. **`FogSourceCS`, shapes.**
   * A particle quad becomes a soft sphere: its centre, a radius from the quad's size, and its density times its
     alpha.
   * A static beam or sheet becomes one profile along its long axis: 8 bins of radial extent, which fits a beam cone,
     a sheet with `thickness`, or a card, plus mean alpha from its texture and vertices.
   * Static profiles are computed once for each piece of geometry and then only moved by their transform, so a turning
     lighthouse beam follows.
2. **`FogMediaCS`, density volume.** Each shape adds its density into a 3D density volume of the fog cells' size, one
   `R16_FLOAT` channel (density only, Q7), cleared every frame. Each shape touches only the cells its screen box covers.
   Over-dense stacks are softly capped.
3. **`InjectCS`, one read.** `InjectCS` reads that volume once per cell (`sigma += media`). There is
   no loop over sources inside it, so its scratch stays 0. Claude's per-tile lists with a loop in `InjectCS` were not
   taken for that reason.

**Switch.** `[PathTracingDev] FogSources = 1`. At 0, a `FogSource.` material is hidden only, as `FogHide` is today.

**Cost.**

* Small: a few thousand sources, and only the cells they cover.
* If `FogMediaCS` shows up in the timing overlay, it runs on half the slices each frame (even and odd), and the cells'
  90% history evens it out.

**Limits.**

* **Hook slots.** The hide hooks cover only material-class slots 26, 32 and 34 (`pt_volume_fog.cpp:232`). A source
  drawn through another class is neither hidden nor captured, and the log names it.
* **Particles off screen.** A particle system the game stops drawing off screen stops feeding the fog. That only
  matters at the screen edges, because the fog cells cover only the view anyway.
* **Survey.** `InstallHide` is skipped while `FogSurvey = 1` (`pt_capture.cpp:3460`, *unverified line*). The log says
  so.
* **Hidden glowing beams.** A hidden beam with a glow material (`Lobby_LightBeam01GLOW_BNK`) stops showing as a glow
  card. Under the emissive-mode rules, beams are already off as lights (side fade), so no light is lost. Q9 asks
  whether that is what the user expects.
* **Tied to lamp factors.** The beams only show where a real emissive lamp lights them, so topic 1's `fog` factor on
  the beacon is how they are made brighter.

### As built (2026-12-13, `PathTracingDev.FogSources`, default 1)

* **Entries.** `FogSource.<material> = <density> [thickness <units>]` or `= hide`, the level's section (or
  `[Default]`), read through `LevelSettings::KeysWith`. A source is hidden as `FogHide`'s (the same hooks: slots 26, 32,
  34). The log lists each entry.
* **Capture.** Inside a hidden source's draw (`VolumeFog::DrawingSource`), `pt_capture.cpp` `CaptureFogSource` takes
  the draw's position, indices and vertex colour only, as a packet with `fogSource` (mask 0: no ray meets it). Drawn
  after the composite (particles), it is the next frame's, as glows are. Static and dynamic (particles, gathered on the
  GPU) alike; the CPU reads no vertices.
* **Table.** `PlanFogSources` lists the sources the game drew this frame (a turning beam's remembered copies add
  nothing), up to 2048 draws and 65536 triangles, with their density and object-to-world rows.
* **GPU.** `pt_fog.hlsl` `MediaCS`, one thread group a triangle, its 64 threads sharing each sphere's cells: soft
  spheres along its longest edge that touch (up to 16; radius at least half its height, half the thickness and 4 units,
  and wide enough to close the gaps between them), each adding density × alpha × (1 - d²/r²)² into an R32_UINT volume
  of the fog's cells (`S_FogMedia`, fixed point, `InterlockedAdd`). A sphere over more than 16384 cells goes instead to
  a coarse volume of 8×8 cells across and 4 slices deep (`S_FogMediaCoarse`, cleared by `MediaClearCS`), which
  `InjectCS` reads trilinearly; only past 16384 coarse cells (a sphere around the camera) does it take every n-th, from
  a corner each axis picks anew each frame. `InjectCS` reads each cell once, softly capped (`MEDIA_CAP`, 10 per 1000
  units), and clears it. RGA: `MediaCS` 0 scratch, 28 VGPRs; `InjectCS` 0 scratch, 86 VGPRs; `MediaClearCS` 6.
  Cost on `lighthouse_top_view.sources` (5 draws, 586 triangles): fog 0.86 ms against 0.73 ms without sources.
* **Streaks (fixed 2026-12-13).** The first version took every n-th cell of a big sphere with one shift shared by
  all three axes, so it only ever filled the cells on a diagonal (fixed stripes), and set small spheres apart along
  long thin triangles (beads); the beam on the lighthouse top showed both. Then a dotted grid stayed where many
  big spheres overlapped; the coarse volume removed it.
  This is the plan's density volume without the per-shape profiles: the triangles themselves are the shape.
* **F9.** The Fog tab has a "Fog sources" list: every glow, particle and unlit material the level drew, its state
  (source, hidden only, hidden by `FogHide`, drawn), a toggle, density and thickness. Not built: "go to".
* **Seen.** `lighthouse_fog_lamp.sources`: the hidden smoke under the lamp is a lamp-lit cloud of fog;
  `lighthouse_top_view.sources`: the hidden lighthouse beam is a lit band of fog, lit by the beacon. Density 2 in both
  is a test value.

**Test.** One new save for each kind of source, each run with the switch on and off:

* `lighthouse_fog_beam` (`BeamLightHouse_LGH`, a turning beam)
* `bank_fog_lobby_beam` (`Lobby_LightBeam01GLOW_BNK`)
* `bathhouse_fog_beams` (`LightBeam01_BH`)
* `battery_fog_smoke` (`GFX_SmokeBain2_HOK_Particle`). `07_Battery` needs an entry in `run_saves.ps1`'s map ids.

---

## 4. The whole level traced, no stand-ins, interiors don't show what is behind their walls

**What it does.**

* Primary rays see every mesh the tracer remembers from the level survey, not only what the game drew this frame.
* Low-detail stand-ins are never traced.
* A room built only from inward-facing walls, such as the lighthouse cave, must not show geometry from the zones
  around it.

Here "whole map" means every zone of the loaded level. It does not mean loading the mission's other map files (Q12).

**Today.**

* Shadow, bounce and reflection rays already see undrawn geometry (`MASK_SECONDARY 0x09`, `pt_shared.hlsli:343`).
  Primary rays skip it: undrawn instances go to bits 0x08 and 0x10 (`pt_backend_scene.cpp:3908-3916`).
* A stand-in is removed only while undrawn (`:5790`, *checked*), and is found by the name rule `MOCKUP`
  (`pt_lights.cpp:713`, *checked*).
* Every instance has `TRIANGLE_CULL_DISABLE` (`:3923`, *checked*).

### Step 0: measure first and look at the cave leak

The feature plan's item 13 says to measure first.

* **Test switch.** `[PathTracingDev] WholeLevelProbe` moves every undrawn instance to the primary bits, with no other
  change.
* **Frames.** The cave save, the open-sea save and the bank glass door save, each as a still and with a pan.
* **What the log records:**
  * the count of promoted instances and their triangles;
  * primary GPU ms against today;
  * which meshes show in the cave, and whether each is BSP or a static mesh, front face or back face, in the cave's
    zone or another.

This decides which of the parts below the cave actually needs. Gemini's list of possible causes:

1. exterior meshes reaching into the cave's space;
2. back faces of the outer shell;
3. gaps in the cave's walls;
4. the cave's back faces, seen from outside.

### The design (all parts behind `[PathTracingDev] WholeLevel`, later a player switch)

The user's case (Q10): from outside, you can look into the cave. With the cave mouth in view, the cave's zone is
visible to the camera, so the zone set (part 1) lets the cave's meshes through. Where the cave's inward walls reach
past the hill's outside, the camera sees them from behind, and through them into the cave. Parts 1 and 3 are therefore
both required, and part 6 is the exact fix if step 0 still shows leaks.

1. **Zone visibility decides what primary rays see.**
   * An undrawn instance counts as drawn for the mask only if its zone can be seen from the camera's zone. Otherwise it
     stays secondary-only.
   * `WriteInstance` already rewrites every mask each frame (`:5787-5797`), so there is no shader change and no new
     acceleration structure build.
   * The visible-zone set comes from the level's own data: UE2's per-zone visibility and connectivity sets in the
     model's zone table (after `ModelNumZones`, `pt_capture.cpp:98`). The layout is *unverified* in SCCT and is
     checked first.
   * Fallback: the zones the game's portal walk reached over the last frames (the `ZoneWalk` hook,
     `pt_capture.cpp:2977-2985`, already installed). This is the game's own decision, not a guess, but it is still
     tied to the view, so it is the weaker choice.
2. **A zone for each instance.**
   * Static meshes: read `Region.ZoneNumber` next to `Region.Zone` in `MapMeshZones` (`pt_lights.cpp:717-722`).
   * BSP and terrain draws are in world space with no anchor (`inWorldSpace`), so they have no zone today. If step 0
     shows the cave's leak is BSP, BSP has to be split per zone at capture, because the game draws BSP per zone node.
     How is *unverified*.
   * Until then, geometry with no zone keeps today's drawn-only rule, and its count goes to the log.
3. **Back faces culled for primary rays only. Required for the user's case.**
   * One-sided instances (`!inst.twoSided`, `pt_capture.cpp:1256`) drop `TRIANGLE_CULL_DISABLE` and set the winding
     flag from the transform's determinant.
   * Primary rays pass `RAY_FLAG_CULL_BACK_FACING_TRIANGLES`. Shadow and bounce rays stay unculled, so one-sided walls
     still block light.
   * Risk: a wrong winding sign removes real walls, so the mirror-transform cases are checked on `bank_glass_door_light`
     and `bank_washroom_mirror`.
4. **No stand-ins.**
   * With the switch on, a stand-in gets mask 0 even when drawn.
   * Its game draw is also skipped at capture, so it writes no depth or raster albedo the traced view might take.
   * Which meshes are stand-ins (Q11):
     * By default, every mesh whose name has `MOCKUP` in it, as today (`pt_lights.cpp:713`).
     * A level adds more with `TraceSkip = <mesh>, ...`.
     * The log lists every stand-in and the rule that took it.
5. **The raster layers and the composite.**
   * `RasterSurface` takes the game's albedo at the pixel without checking that the hit is the drawn instance
     (`pt_primary.hlsl:1000-1015`). An undrawn hit in front of a drawn one would take the wrong texture.
   * "Not drawn" therefore needs to reach the hit. The flags word is full (`common.hlsli:79-135`), so it needs another
     spare bit, to be found. Raster data is skipped for such hits.
   * Where the game's depth is far, its sky zone draws over newly traced distant surfaces. The composite has to keep
     the traced pixel there (`composite.hlsl:302-311`; see the sky-zone stencil note).
6. **Hits checked against portals. Only if step 0, with parts 1 and 3 in place, still shows the cave from outside.**
   * A primary ray accepts a hit in another zone only after it has crossed a portal into that zone.
   * The level's zone portals are traced as a separate instance group. Rays go through them, and each one carries
     the pair of zones it joins.
   * The ray steps from portal to portal in a short `RayQuery` loop with at most 4 steps and no local arrays, so
     scratch stays 0.
   * This is exact, but it costs extra traversal wherever portals are in view. It is measured before it is kept.

### As built (2026-12-13, `PathTracing.WholeLevel`, first in `[PathTracingDev]`; a player setting on by default since the user said so the same day)

* **Zones (part 1).** SCCT has no zone table with visibility sets (see the status at the top), so the rule is the
  portals: at level start the zones joined by portals to the camera's zone are walked (`pt_zones.cpp` `Join`, zone 0
  always joined). An undrawn mesh in a joined zone is traced for the camera; one in a zone no portal joins stays
  secondary-only. Zones apart on each map: lighthouse 26 (sky), 30, 33 (the OPSAT's green structure, which the user
  asked to keep out); bank 13, 14, 55; bathhouse 22, 31, 39; cargo 8, 9, 21; Hokkaido 40, 45, 46; Kokubo 34, 53, 55;
  penthouse 54, 56, 57; Seoul 2, 3, 4. The survey's `ZoneWalk` clamp went from 64 to 256 zones.
* **Instances' zones (part 2).** Static meshes by the BSP at their anchor. BSP and terrain (world space) keep no zone
  and are promoted as before; step 0 found no leak that needs them split.
* **Back faces (part 3).** `WholeLevelCullBack` (default 1): one-sided instances (the game culls them, skinned too)
  drop `TRIANGLE_CULL_DISABLE`, front counter-clockwise in the mesh's space (`WholeLevelWinding` 0, turned by a
  mirroring transform), and the camera's ray passes `RAY_FLAG_CULL_BACK_FACING_TRIANGLES`. Only in the primary pass's
  no-box variant (virtual geometry, `Relief = triangles`): in the box-relief variant any culling (runtime or template
  flag) spills it to scratch (RGA: 672 bytes at 256 VGPRs). Checked: the opposite winding removes the floor, the guard
  and the fort on `lighthouse_top_view`, so the sign is right.
* **Stand-ins (part 4).** With the switch, a stand-in gets mask 0 even when drawn, and its game draw is skipped (no
  depth prepass, no raster layer: `pt_capture.cpp` `StandInDraw`). `MOCKUP` in the name and the level's
  `TraceSkip = <mesh>, ...`; the log gives each and its rule. Lighthouse: `MOCKUP_Lighthouse`, `MOCKUP_Fort`,
  `MOCKUP_Tower`.
* **Raster layers (part 5, first half).** A promoted hit carries bit 8 of `materialType` (`INST_MATERIAL_UNDRAWN`; the
  flags word is full) and takes nothing of the game's raster layers. The composite's sky case did not show on the
  lighthouse saves (the real fort draws over the sky zone there), so it is not changed.
* **Cost.** About 1600 meshes (140 K triangles) promoted on the lighthouse; primary under 0.1 ms more (step 0).
* **Seen.** `lighthouse_top_view.whole`: the real fort and the beach lamp's house instead of the mock-ups. The cave and
  tunnel saves are unchanged. The black rectangle of the probe run is gone.

**Cost.**

* The acceleration structure already holds every surveyed instance, so only masks change and there is still one
  primary hit per pixel. The cost is the longer rays outdoors, which step 0 measures.
* Relief sections that come newly into view are diced by the existing per-frame budget (64 sections a frame).
* The visible-zone set changes only when the camera's zone changes.

**Test.**

* `lighthouse_emissive_cave_lamp`: nothing of the beach shows through.
* `lighthouse_open_sea`: the real fort, no `SM_MOCKUP_Fort`.
* `window_interior_rooms` and `bank_glass_door_light`.
* A new turning-burst save for pop-in at the screen edges.
* New saves `lighthouse_cave_isolation` and `lighthouse_whole_map_fort`.

---

## Order

Recommended: **1 → 2A → 4 (step 0 first) → 2B → 3.**

* **1** is small and stands alone, and it is the knob topic 3's beams will need.
* **2A** builds the shared ini writer, the unsaved overlay, the editor tabs and the camera-zone number that the other
  topics reuse.
* **4** builds the zone for each instance and the zone sets. Its step 0 may change the plan, so it is better done
  before more fog work.
* **2B** needs 4's point-to-zone work.
* **3** is the largest, and tuning it is easier with the Fog tab and lamp factors already there.

How the planners differed on the order: all three put 1 and 2 first. Codex and Gemini put 4 last because it has the
most risk of visual regressions. Claude put 4 before 3 because of the shared zone work.

## Questions for the user

1. **Topic 1, the cap.** Should a lamp's `fog` factor act before the `FogLightMax` cap (a lamp already at the cap
   can't get brighter) or after it (the factor also raises that lamp's cap)?
    after and further then cap
2. **Topic 1, a level default.** Do you want a per-level `EmitFog` default for lamps without an entry, or is 1
   always right?
   1
3. **Topic 2, the zone rule.** Is fog by the camera's zone (2A) enough, or do you want each zone's fog in its own space,
   seen through doorways (2B)?
   own space
4. **Topic 2, which keys.** Which keys may differ per zone? Proposed: all except `FogRange`, `FogHide` and the sources.
  perfect
5. **Topic 2, the key's name.** Is the zone number with the name in a comment fine (`FogDensity@Zone7`), or do you want
   ZoneInfo names (`FogDensity@ZoneInfo4`)? Names fail where several zones share `LevelInfo0`.
    Decide based on zones in game
6. **Topic 2, placed mode.** Should F9 open in placed mode too, showing the Fog tab only?
  yes
7. **Topic 3, what a source adds.** Density only, or density and a tint of the fog's colour?
  density
8. **Topic 3, today's FogHide.** Should materials in today's `FogHide` lists start feeding fog when the switch is on,
   or only those you give a `FogSource.` entry?
   fogsource and give me a list of such materials in f9
9. **Topic 3, hidden beams.** Is a hidden beam that no longer glows as a card what you expect in emissive mode?
  yes
10. **Topic 4, the cave leak.** What exactly leaks in the lighthouse cave: outside meshes inside the cave, faces seen
    through the walls, or gaps? A screenshot or your save at the spot would let me test your case first.
    can look into the cave from the outside for example
11. **Topic 4, naming stand-ins.** Should stand-ins be declared per level (`TraceSkip = ...`), with the `MOCKUP` name
    rule only as log suggestions?
    yes and use mockup as a default
12. **Topic 4, "whole map".** Does it mean every zone of the loaded level (as planned), or also keeping the mission's
    other map parts loaded?
    the level
13. **Switches.** Do they all start in `[PathTracingDev]`, and move to `[PathTracing]` once you have approved each
    one?
    for now yes

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The emissive lighting's values per glowing material (plugins\EnhancedSCCT_PathTracing.ini, the map's section over
// [Default], pt_level_settings.hpp):
//   Emit.<Material> = <strength>               its lamps' light: what a white wall 100 units from one, facing it, shows
//   Emit.<Material> = off                      it sends no light (on: it does, with the default strength)
//   Emit.<Material> = <strength> beam <angle>  ...in a beam that many degrees wide about its facing (a flashlight's lens;
//                                              180: all around, where it would be a spot's cone by default)
//   Emit.<Material> = ... colour <r> <g> <b>   ...of this colour (0..1 each) in place of its surface's
//   Emit.<Material> = ... inside               its light comes from one small point in the middle of its mesh, and what
//                                              stands around it shadows it sharply: a lamp's cut-out shell casts its
//                                              shapes (a star lamp), a lantern's cage its bars. On a glowing material
//                                              the glowing mesh itself still casts no shadow (its pattern is not cast)
//   Emit.<Material> = ... steady               a particle material's: its systems burn all the time (a candle's flame, a
//                                              fire), so each one the game runs lights whether the game draws it or
//                                              not (it draws a system only while it is in view). Without it a particle
//                                              lights only while it is drawn (sparks, an explosion, lightning)
//   Emit.<Material>@<Lamp> = ...               one lamp's own (its actor's name, or where it stands: x,y,z)
// A material that does not glow can be named too (a lamp the game lit with a light alone: its shade, its paper shell):
// its meshes are lamps then, each with one light at its middle that its own mesh does not shadow (inside: does), of the
// strength given (on: EmitStrength), white where no colour is given, following its fixture's state as any lamp.
//   Emit.<Beginning>* = ...                    every material whose name begins so, where it has no entry of its own
//                                              (Emit.Sam* = off: Sam's goggles' and radio's lights show and light nothing)
// and the defaults of what has no entry (EmitStrength, EmitUnlitStrength, EmitParticleStrength, EmitSmallLight, EmitSmallCurve,
// EmitSaturation, EmitNearLimit, EmitSpotBeam, EmitSheetLift, EmitFlashlightStrength, EmitFlashlightBeam, EmitFlareStrength). A
// flashlight's lens goes by the
// material Flashlight, a thrown flare's burning end by Flare. The
// editor (pt_emit_editor.cpp) changes them while the game runs and saves them into the map's section, the rest of the
// file kept as it is.
namespace pt::EmitSettings
{
    struct Value
    {
        std::optional<bool>  emits;      // not given: by what it is (pt_material.cpp GlowLights)
        std::optional<float> strength;   // not given: the default of its kind, less for a small surface
        float                beam = 0.0f;   // degrees across; 0: not given (by its shape); 180: all around
        std::optional<std::array<float, 3>> colour;   // not given: its surface's, as pale as EmitSaturation makes it
        bool                 inside = false;   // one light inside its mesh, which shadows it
        bool                 steady = false;   // a particle system's: lit while the game runs the system, drawn or not
        // How much it lights the volumetric fog, times what it would (after the fog's FogLightMax, which it may pass);
        // 0: the fog around it stays dark. Not given: 1. Its light on surfaces is the same either way
        std::optional<float> fog;

        bool Given() const { return emits || strength || beam > 0.0f || colour || inside || steady || fog; }
        // It names its material a lamp: a material that does not glow sends light only with such an entry
        bool Lights() const { return emits ? *emits : strength ? *strength > 0.0f : inside; }
    };

    struct Defaults
    {
        float lamp = 1.5f;        // EmitStrength: a glow material's lamp
        float unlit = 0.5f;       // EmitUnlitStrength: an unlit surface without a glow (a screen, a sign)
        float particle = 0.6f;    // EmitParticleStrength: fire, a flare, a spark
        // EmitSmallLight: the light (luminance times area, square units) of a surface that gets half the default; less
        // light gets less in proportion (an LED, a button), more nears the whole of it
        float smallLight = 40.0f;
        // EmitSmallCurve: how fast the default falls for a smaller light: the default times (light / (light +
        // EmitSmallLight)) to this power. 1: in proportion to its light (an LED then gets a hundredth of a lamp's and
        // lights nothing one can see); 0.5: by its root, so a lock's LED, a button or a screen still lights what is
        // near it, and no lamp is outshone
        float smallCurve = 0.5f;
        // EmitSaturation: how much of its surface's colour a lamp's light keeps (1 all of it, 0 white). A lamp's glass
        // and its glow are stronger in colour than the light the eye sees in the room they light (it takes that light
        // for white), and the game's own lights were paler than its lamps for it
        float saturation = 0.5f;
        // EmitNearLimit: the most a white surface shows by one lamp, however near it is (the wall a lamp hangs on, a
        // soffit beside its spot): about what the lamp's own glass shows. A point's light grows without end towards
        // it; a lamp's does not. 0: no limit
        float nearLimit = 1.0f;
        // EmitSpotBeam: a lamp's small flat face that looks one way (a recessed spot's disc) sends its light in a cone
        // this many degrees across about that way, where no entry gives its beam: a spot's housing lets none of it out
        // sideways, which its glowing disc alone does not tell. 0: by its facing alone, as a flat panel's
        float spotBeam = 80.0f;
        // EmitSheetLift: a sheet of glow alone (moss on a rock wall: the game draws it over the wall, it has no surface
        // of its own) glows to both sides, so each of its lights stands this much of its own size off the sheet and
        // goes all around: the wall the sheet lies on is lit by it. 0: in the sheet's plane and to its front only, as
        // a lamp's panel (the wall under it stays as dark as the rest of the room leaves it). Nearer than 1.5 the
        // facets of a folded wall that turn from the nearest light stay dark, with hard edges (01_Lighthouse's cave)
        float sheetLift = 1.5f;
        // EmitFlashlightStrength, EmitFlashlightBeam: a flashlight's lens (Emit.Flashlight gives every flashlight's,
        // Emit.Flashlight@<its name> one's)
        float flashlight = 8.0f, flashlightBeam = 45.0f;
        // EmitFlareStrength: a thrown flare's burning end (Emit.Flare gives every flare's, with its colour)
        float flare = 6.0f;
    };

    // A material's entry; with a lamp, the lamp's own entry over it
    Value Find(std::string_view material, std::string_view lamp = {});
    // Whether any entry of the material (its own, one of its lamps', one by its name's beginning) may make it a lamp:
    // what a material that does not glow is asked before its meshes are looked at
    bool Names(std::string_view material);
    // The entry of exactly this name (material, or material@lamp), not given where the file has none
    Value Own(std::string_view material, std::string_view lamp = {});
    const Defaults& Default();
    // Goes up whenever a value changes: the file, the map, the editor
    uint32_t Generation();

    // The editor: sets (or with a value not Given, removes) an entry of the map's section, at once; Save writes them
    void Set(std::string_view material, std::string_view lamp, const Value& value);
    bool Unsaved();
    bool Save();
    // An entry's text as the file holds it ("2.5 beam 40", "off")
    std::string Text(const Value& value);
}

#pragma once

#include <d3d9.h>

// The emissive lighting's editor (PathTracing.LightingMode): a window in the game, opened and closed with
// F9, that lists the level's lamps (the glowing surfaces that send light, pt_backend_scene.cpp SurfaceLights) by
// material, the nearest first. Each material's light is set with a slider and an edit box and changes at once: its
// strength, a beam, a colour, or off; a lamp can have a value of its own. "Go to" takes Sam to a lamp, flying (the
// game's ghost cheat; holding the right mouse button gives the game the input, to move and look); Save writes the
// values into the level's section of plugins\EnhancedSCCT_PathTracing.ini (pt_emit_settings.hpp). While it is open
// the game gets no input and the mouse has a cursor. Drawn with Dear ImGui (external\imgui).
// A left click on the view (off the editor's windows) finds what stands there: the traced surface (the material pick,
// read at the click's point) and the game's glow, beam and particle draws that cover it (pt::Capture::EffectPick). The
// nearest of them with an entry is shown: a lamp's row on the Lamps tab, or a beam's on the Fog tab's sources list; the
// others are listed with a button each. Flying (the right mouse button) puts the pick back at the screen's middle.
namespace pt::EmitEditor
{
    // Every frame the scene is traced, where the overlays are drawn (pt_capture.cpp)
    void Draw(IDirect3DDevice9* device);
    void OnDeviceLost();
    bool Open();
    // The point of the view the material pick reads while the editor is open and a click marked one (fractions of the
    // view, from its top left); false: the middle
    bool PickPoint(float& x, float& y);
}

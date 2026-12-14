#pragma once

#include "pt_scene.hpp"

#include <functional>
#include <string>

// The Fog tab of the F9 editor (pt_emit_editor.cpp): every Fog* key of the level (pt_volume_fog.cpp), for the whole
// level or for one of its zones (pt_zones.hpp: FogDensity@EZoneInfo4 and so on in the level's section), set while the
// game runs. A value changes the fog at once and stands over the file's until Save writes it into the level's section
// of plugins\EnhancedSCCT_PathTracing.ini. Each control shows where its value comes from: the zone's own, the level's,
// [Default]'s, the game's fog or the code's.
namespace pt::FogEditor
{
    // The tab is offered (PathTracingDev.FogEditor, on by default, with the volumetric fog on)
    bool Enabled();
    // The tab's contents, inside the editor's window. say: a line for the editor's status
    void Tab(const Float3& eye, float fontHeight, const std::function<void(std::string)>& say);
    // Test (PathTracingDev.FogEditorTest): 1 opens the editor on the Fog tab, 2 also gives the camera's zone a density of
    // its own, 3 also saves it; open opens or closes the editor
    void Test(const std::function<void(bool)>& open);
    // The tab the test wants shown (1..3), so that its frame shows the tab
    bool TestWantsTab();
    // The sources list opens at this material's row and marks it (a click on it in the view, pt_emit_editor.cpp)
    void Focus(const std::string& material);
}

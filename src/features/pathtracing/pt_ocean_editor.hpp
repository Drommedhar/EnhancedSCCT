#pragma once

// The Ocean tab of the F9 editor (pt_emit_editor.cpp): the Ocean* keys of the level (pt_ocean.cpp), set while the game
// runs. A value changes the sea at once (the sea level and the seabed's keys once the control is let go: the coast is
// mapped again for them, a few seconds) and stands over the file's until Save writes it into the level's section of
// plugins\EnhancedSCCT_PathTracing.ini.
namespace pt::OceanEditor
{
    // The tab is offered: the level has the ocean and it is on
    bool Enabled();
    // The tab's contents, inside the editor's window
    void Tab(float fontHeight);
}

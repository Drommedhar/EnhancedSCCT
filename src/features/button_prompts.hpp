#pragma once

// Each frame, with the local player's controller
void ButtonPrompts_Update(void* localPlayer);

// True while the sticky camera's view is the top page
bool ButtonPrompts_OnStickyCamera();

// True when the given top page should not see this key's press or release
bool ButtonPrompts_IgnoresKey(uint8_t* page, int key);

// True when a menu key on the given top page was taken, and its release should be too
bool ButtonPrompts_PadKey(uint8_t* page, int key);

// The key to send the menus in place of a pad key that presses a button on the given top page, or 0
int ButtonPrompts_MenuKey(uint8_t* page, int key);

// Pushes (as a top-level page) or pops a menu page
bool ButtonPrompts_ShowPage(void* menus, void* page, bool show);

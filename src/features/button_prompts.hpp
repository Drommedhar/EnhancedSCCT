#pragma once

// Each frame, with the local player's controller
void ButtonPrompts_Update(void* localPlayer);

// True while the sticky camera's view is the top page
bool ButtonPrompts_OnStickyCamera();

// True in a net session, where both machines run every player's menus from the same replayed keys
bool ButtonPrompts_InNetSession();

// True when the given top page should not see this key's press or release
bool ButtonPrompts_IgnoresKey(uint8_t* page, int key);

// True when a menu key on the given top page was taken, and its release should be too
bool ButtonPrompts_PadKey(uint8_t* page, int key);

// The key to send the menus in place of a pad key that presses a button on the given top page, or 0
int ButtonPrompts_MenuKey(uint8_t* page, int key);

// After the menus took a key: a D-pad or stick press that moved the focus onto a button the page hides for the pad,
// or one a pad key presses (a tab), puts it back where it was
void ButtonPrompts_AfterDirection(uint8_t* page, uint8_t* focusBefore, int key);

// After the menus took the key ButtonPrompts_MenuKey sent, on the same top page
void ButtonPrompts_AfterMenuKey(uint8_t* page);

// Pushes (as a top-level page) or pops a menu page
bool ButtonPrompts_ShowPage(void* menus, void* page, bool show);

std::wstring_view ButtonPrompts_Current(uint8_t* page, int side);

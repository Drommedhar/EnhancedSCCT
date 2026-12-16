#pragma once

void MenuCursor_Update(uint64_t lastPadInput);

// Each menus tick, with those menus
void MenuCursor_Tick(void* menus);

bool MenuCursor_Visible();

void MenuCursor_Suppress(bool suppress);

#pragma once

// 0 fullscreen, 1 borderless, 2 windowed. Returns the mode currently shown.
int32_t DisplayMode_Current();

// Switches the running game and saves the mode to EnhancedSCCT.ini.
// width and height are the video menu resolution used for fullscreen and windowed modes.
bool DisplayMode_Change(int32_t mode, int32_t width, int32_t height);

// Keeps the video menu resolution in the client's fullscreen pair.
// Windowed startup uses this pair. Changes made while windowed use the windowed pair.
void DisplayMode_KeepResolution(int32_t width, int32_t height);

// Borderless mode uses the monitor dimensions even when the video menu lists a smaller resolution.
bool DisplayMode_NativeSize(int32_t& width, int32_t& height);

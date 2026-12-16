#pragma once

#include <windows.h>

// The game window's input as the raw input feature (raw_input.cpp) has it, for an overlay that takes the mouse and the
// keyboard while it is open (pathtracing/pt_emit_editor.cpp)
namespace GameInput
{
    // While held the game reads no mouse, keyboard or pad and the cursor is free
    void Hold(bool hold);
    bool Held();
    // Sees every message of the game's window before the game does; true: the game does not get that one
    using Tap = bool (*)(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void SetTap(Tap tap);
    // A second tap, ahead of the first, for the game UI presenter's input in exclusive fullscreen (game_ui_composite.cpp)
    void SetUiTap(Tap tap);
    // The game's window, once the game has read input through it; nullptr before
    HWND Window();
}

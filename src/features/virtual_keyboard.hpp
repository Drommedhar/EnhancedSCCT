#pragma once

#include <cstdint>
#include <string_view>

// A menu key on the given top page; true when the name-entry wheel took it (and its release should be swallowed)
bool VirtualKeyboard_Key(void* interaction, uint8_t* top, int key);

// Each menus tick, with the menus and their top page
void VirtualKeyboard_Tick(uint8_t* menus, uint8_t* top);

// The wheel's prompts for its current letter set
const wchar_t* VirtualKeyboard_Prompts();

struct VirtualKeyboardState {
    std::wstring_view name, letters;
    int selection;
};
VirtualKeyboardState VirtualKeyboard_Current(const uint8_t* page);

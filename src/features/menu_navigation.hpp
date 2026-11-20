#pragma once

#include <cstdint>

// The page on top of the menus a magma interaction draws, or nullptr if there is none (or MenuNavigation is off).
uint8_t* MenuNavigation_TopPage(void* interaction);

// True while a mission's HUD page is open under whatever is on top (pause menu, OPSAT, etc).
bool MenuNavigation_InMission(void* interaction);

// True while page is anywhere in the menus' page stack.
bool MenuNavigation_InStack(void* interaction, const uint8_t* page);

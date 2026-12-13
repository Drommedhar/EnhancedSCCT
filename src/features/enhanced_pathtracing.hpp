#pragma once

#include <cstdint>

// The Enhanced tab's Path tracing page (P_EnhancedPathTracing in options_PC.mgm), reached from the Graphics and HDR
// pages. enhanced_settings.cpp builds its handler from the same settings class as the General page's and runs it beside
// that one; this file is the page itself.

// Puts the page's functions into a copy of the settings class's vtable. False if the page's game functions were not
// found, and then the page gets no handler.
bool EnhancedPathTracing_FillVTable(uintptr_t* vtable);

// The page's id, the CRC-32 of its name
uint32_t EnhancedPathTracing_PageId();

// Each tick the page is on top (button_prompts.cpp): the rows are greyed again when PATH TRACING was checked or
// unchecked on the Graphics page
void EnhancedPathTracing_Shown(uint8_t* page);

#pragma once

// Records the 4:3 movie WidescreenBink opened in place of a missing _Widescreen file, so its sides are drawn.
// Null forgets the last one, every BinkOpen does that first, since a new movie can reuse the address.
void WidescreenSides_Opened(const char* name, void* bink);

#pragma once

// RandomizeLockpick as stored in EnhancedSCCT.ini.
bool RandomizeLockpick_Enabled();

// Applies RandomizeLockpick from the next lock picked, and writes it to EnhancedSCCT.ini.
void RandomizeLockpick_Set(bool randomize);

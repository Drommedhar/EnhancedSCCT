#pragma once

// SkipIntro as stored in EnhancedSCCT.ini. The videos are played once at startup.
bool SkipIntro_Enabled();

// Writes SkipIntro to EnhancedSCCT.ini for the next start.
void SkipIntro_Set(bool skip);

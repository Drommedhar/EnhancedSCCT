#pragma once

// SkipIntro as stored in EnhancedSCCT.ini. The videos are played once at startup.
bool SkipIntro_Enabled();

// Changes in EnhancedSCCT.ini take effect on the next launch.
void SkipIntro_Set(bool skip);

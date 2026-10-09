#pragma once

// ShowHUD as stored in EnhancedSCCT.ini.
bool ShowHUD_Enabled();

// Shows or hides the HUD from the next frame, and writes it to EnhancedSCCT.ini.
void ShowHUD_Set(bool show);

// ShowGoggleBorder as stored in EnhancedSCCT.ini.
bool ShowGoggleBorder_Enabled();

// Shows or hides the goggles border on every page from the next frame, and writes it to EnhancedSCCT.ini.
void ShowGoggleBorder_Set(bool show);

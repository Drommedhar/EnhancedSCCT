#pragma once

// SMAA as it is running now.
bool Smaa_Enabled();

// Turns SMAA on or off from the next frame and writes it to EnhancedSCCT.ini. False if it is not installed.
bool Smaa_Set(bool on);

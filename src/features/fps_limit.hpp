#pragma once

// 0 = uncapped, negative = just under the monitor's refresh rate.
int32_t FPSLimit_Current();

// Applies from the next frame and saves to EnhancedSCCT.ini. False if the cap is not installed.
bool FPSLimit_Set(int32_t fps);

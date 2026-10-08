#pragma once

// UnlockAllMissions as stored in EnhancedSCCT.ini.
bool UnlockAllMissions_Enabled();

// Lists every mission regardless of profile progression, and writes UnlockAllMissions to EnhancedSCCT.ini.
void UnlockAllMissions_Set(bool unlock);

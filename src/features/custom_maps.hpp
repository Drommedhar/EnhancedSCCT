#pragma once

// Appends every custom map the profile does not have yet to its solo or co-op list. True when the
// profile changed.
bool CustomMaps_AddMissions(uint8_t* profile);

// True for a map that the stock MapRotation.ini does not name.
bool CustomMaps_IsCustom(int32_t identity);

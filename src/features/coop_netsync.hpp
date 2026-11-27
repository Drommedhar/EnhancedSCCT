#pragma once

// [Coop] TickRate and InputDelayFloorMs as stored in EnhancedSCCT.ini. TickRate 0 is the game's 35.
int32_t CoopNetSync_TickRate();
int32_t CoopNetSync_InputDelayFloorMs();

// The running session's ceiling, the host's on a client; both machines use the same
int32_t CoopNetSync_SessionTickRate();

// Saves to EnhancedSCCT.ini. A host's values are read when it creates its session.
void CoopNetSync_SetTickRate(int32_t rate);
void CoopNetSync_SetInputDelayFloorMs(int32_t floorMs);

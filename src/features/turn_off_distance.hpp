#pragma once

// Light and shadow turn-off distances multiplied by scale.
// 0 = unlimited, 1 = stock
float TurnOffDistance_Scale();

// Sets the scale, for the lights in play and those spawned later, and writes it to EnhancedSCCT.ini.
bool TurnOffDistance_Set(float scale);

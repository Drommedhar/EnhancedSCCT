#pragma once

// Rumble the gamepad through SDL for all SDL-supported devices
// low/high are 0..1 motor strengths
void SDLController_Rumble(float lowFreq, float highFreq);

// True while the pad, not the keyboard or mouse, is the input last used
bool SDLController_InUse();

// The left stick, -1..1 with y down; false without a pad
bool SDLController_LeftStick(float& x, float& y);

// True while A or Start is held on the SDL pad
bool SDLController_SkipButtonDown(void* viewport);

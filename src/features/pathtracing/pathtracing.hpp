#pragma once

#include <cstdint>

// True when the current device can render a traced frame.
bool PathTracing_Enabled();

// The saved setting, which may differ from what is running until the game restarts.
bool PathTracing_Setting();

// Whether path tracing sets the game's own graphics settings at the start of the game and locks their menu rows
// (pathtracing.cpp ForcedSettings, advanced_page.cpp). Off: the player sets them in the game's menus.
bool PathTracing_ForcesGameSettings();

// Writes the renderer selection for the next launch.
// False if the GPU or OS cannot run it.
bool PathTracing_Set(bool on);

// Live path tracing quality & reconstruction settings (take effect immediately and persist to EnhancedSCCT.ini).
// Upscaler: 0=Auto, 1=FSR, 2=DLSS
uint32_t PathTracing_Upscaler();
bool     PathTracing_SetUpscaler(uint32_t mode);

// Upscale quality: 0=Native, 1=Quality, 2=Balanced, 3=Performance, 4=Ultra Performance
uint32_t PathTracing_UpscaleQuality();
bool     PathTracing_SetUpscaleQuality(uint32_t quality);

// Ray bounces: 1..4
uint32_t PathTracing_Bounces();
bool     PathTracing_SetBounces(uint32_t bounces);

// Official AI denoiser (FSR Ray Regeneration / DLSS Ray Reconstruction)
bool PathTracing_Denoiser();
bool PathTracing_SetDenoiser(bool on);

// Upscaler sharpening (0.0..1.0)
float PathTracing_Sharpness();
bool  PathTracing_SetSharpness(float sharpness);


// Real relief (Graphics.PathTracingDisplacement): the saved setting, and whether the running tracer has it (it is
// read when the tracer starts, so a change takes effect at the next start of the game)
bool PathTracing_Relief();
bool PathTracing_ReliefRunning();
bool PathTracing_SetRelief(bool on);

// Volumetric fog (Graphics.PathTracingFog), live
bool PathTracing_Fog();
bool PathTracing_SetFog(bool on);

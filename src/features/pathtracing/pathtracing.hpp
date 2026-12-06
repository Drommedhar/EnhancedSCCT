#pragma once

#include <cstdint>

// True when the current device can render a traced frame.
bool PathTracing_Enabled();

// The saved setting, which may differ from what is running until the game restarts.
bool PathTracing_Setting();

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

// Render mode: 0 = Hybrid (Original SCCT shading + PT GI/RTAO/Reflections), 1 = Full Path Tracing
uint32_t PathTracing_RenderMode();
bool     PathTracing_SetRenderMode(uint32_t mode);

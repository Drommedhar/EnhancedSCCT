#pragma once

// The Shader Options page (P_ShaderAdvanced) while it is on top: with path tracing on, its HDR row is locked, as path
// tracing runs on the SM3.0 HDR path (pathtracing.cpp sets it at the start of the game).
void AdvancedPage_ShaderOptionsShown(uint8_t* page);

#pragma once

unsigned ShadowResolution_Width(uint8_t* renderer);
bool ShadowResolution_Resize(uint8_t* renderer, int level, bool (*save)(int));

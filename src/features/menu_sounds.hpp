#pragma once

#include <cstddef>
#include <cstdint>

// One of the magma interaction's menu sounds (a Sound property, by its offset), as the menus' listener plays them
void MenuSounds_Play(uint8_t* menus, ptrdiff_t soundOffset);

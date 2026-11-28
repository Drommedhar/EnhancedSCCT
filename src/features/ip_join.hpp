#pragma once

#include <string>

// Joins host as IP join's CONNECT does, as soon as the Games List is up. Any thread, a later request replaces it.
// name (UTF-8) is who invited, for the box that asks to leave a mission; without one the box says "your friend".
// host is neither shown nor saved to the ini: a failed join names who invited instead.
void IpJoin_Request(const std::string& host, const std::string& name = {});

// Once per frame on the game thread: a requested join walks the menus back to GAME MODE and on to the Games List,
// which joins it; in a single-player mission it first asks to quit to the main menu. In a co-op lobby or mission, it
// waits until you leave.
void IpJoin_Advance(void* interaction);

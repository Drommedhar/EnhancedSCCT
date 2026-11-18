#pragma once

#include <string>

// Joins host as IP join's CONNECT does, as soon as the Games List is up. Any thread, a later request replaces it.
void IpJoin_Request(const std::string& host);

// Once per frame, the game thread initiates any requested join from any menu page
// while in JOINING, without displaying the Games List, and advances the join
// process. If currently in a mission, it waits.
void IpJoin_Advance(void* interaction);

#pragma once
#include <string>

// True once after the game played "<map>_intro.bik" full screen (watched or skipped), within the last ten minutes.
bool VideoSkip_IntroShown(const std::string& map);

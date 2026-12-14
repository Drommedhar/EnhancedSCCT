#pragma once

#include <string>

namespace pt::StormSky
{
    bool Enabled();
    float Weather(const std::string& zone);
}

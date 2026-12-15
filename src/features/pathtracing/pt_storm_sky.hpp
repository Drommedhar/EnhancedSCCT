#pragma once

#include <string>

namespace pt::StormSky
{
    bool Enabled();
    float Weather(const std::string& zone);
    void ObserveCloudFlash(float x, float y, float z);
    float Flash(float& x, float& y, float& z);
}

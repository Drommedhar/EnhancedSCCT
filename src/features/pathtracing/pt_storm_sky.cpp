#include "stdafx.h"
#include "pt_level_settings.hpp"
#include "pt_storm_sky.hpp"

#include <algorithm>
#include <cctype>

bool pt::StormSky::Enabled()
{
    auto mode = LevelSettings::Key("Sky");
    if (!mode)
        return false;
    std::transform(mode->begin(), mode->end(), mode->begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return *mode == "storm";
}

float pt::StormSky::Weather(const std::string& zone)
{
    const auto value = zone.empty() ? std::nullopt : LevelSettings::ZoneFloat("SkyWeather", zone);
    const auto level = value ? value : LevelSettings::Float("SkyWeather");
    return std::clamp(level.value_or(1.0f), 0.0f, 1.0f);
}

#include "stdafx.h"
#include "pt_level_settings.hpp"
#include "pt_storm_sky.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace
{
    ULONGLONG flashObservedAt = 0;
    float flashPosition[3]{};
}

bool pt::StormSky::Enabled()
{
    static uint32_t cachedGeneration = ~uint32_t{};
    static bool enabled = false;
    const uint32_t generation = LevelSettings::Generation();
    if (generation == cachedGeneration)
        return enabled;

    auto mode = LevelSettings::Key("Sky");
    if (mode)
    {
        std::transform(mode->begin(), mode->end(), mode->begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        enabled = *mode == "storm";
    }
    else
        enabled = false;
    cachedGeneration = generation;
    return enabled;
}

float pt::StormSky::Weather(const std::string& zone)
{
    const auto value = zone.empty() ? std::nullopt : LevelSettings::ZoneFloat("SkyWeather", zone);
    const auto level = value ? value : LevelSettings::Float("SkyWeather");
    return std::clamp(level.value_or(1.0f), 0.0f, 1.0f);
}

void pt::StormSky::ObserveCloudFlash(float x, float y, float z)
{
    static bool logged = false;
    if (!logged)
    {
        spdlog::info("PathTracing: captured GFX_CloudFlash_Add for the storm sky");
        logged = true;
    }
    flashPosition[0] = x;
    flashPosition[1] = y;
    flashPosition[2] = z;
    flashObservedAt = GetTickCount64();
}

float pt::StormSky::Flash(float& x, float& y, float& z)
{
    x = flashPosition[0];
    y = flashPosition[1];
    z = flashPosition[2];
    if (flashObservedAt == 0)
        return 0.0f;
    const ULONGLONG age = GetTickCount64() - flashObservedAt;
    return age < 700 ? std::exp(-static_cast<float>(age) / 180.0f) : 0.0f;
}

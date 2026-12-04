#include "stdafx.h"
#include "feature.hpp"

// The patrol step truncates RealRotationSpeed * dt to whole rotator units, so at high frame rates the two sweep directions
// differ in speed and every frame that moves 0 units restarts the rotation sound. Above 30 fps it steps once per 1/30 s.
// fGrower holds the time between steps: only s_Test uses it, and s_Test resets it on entry.

constexpr bool bSensorPatrolStep = true;

namespace
{
    constexpr float StepTime = 1.0f / 30.0f;

    constexpr ptrdiff_t Sensor_fGrower = 0x4A0;

    SafetyHookInline g_rotateIntoValidRange{};
    SafetyHookInline g_tankRotateIntoValidRange{};

    bool GatherStep(uint8_t* sensor, float& deltaTime)
    {
        float& elapsed = *reinterpret_cast<float*>(sensor + Sensor_fGrower);
        elapsed += deltaTime;
        if (elapsed + deltaTime * 0.5f < StepTime)
            return false;

        deltaTime = elapsed;
        elapsed = 0.0f;
        return true;
    }

    void __fastcall RotateIntoValidRange_Hook(uint8_t* sensor, void*, float deltaTime)
    {
        if (GatherStep(sensor, deltaTime))
            g_rotateIntoValidRange.thiscall<void>(sensor, deltaTime);
    }

    void __fastcall TankRotateIntoValidRange_Hook(uint8_t* tank, void*, float deltaTime)
    {
        if (GatherStep(tank, deltaTime))
            g_tankRotateIntoValidRange.thiscall<void>(tank, deltaTime);
    }
}

FEATURE(PreInit, SensorPatrolStep)
{
    if (!bSensorPatrolStep)
        return;

    auto rotateIntoValidRange = hook::pattern("83 EC 24 53 56 8B F1 DB 86 7C 04 00 00 8D 86 B0 04 00 00 8B C8 8B 11 D8 4C 24 30");
    if (rotateIntoValidRange.size() != 1)
    {
        spdlog::error("SensorPatrolStep: pattern not found, not installed");
        return;
    }

    g_rotateIntoValidRange = safetyhook::create_inline(rotateIntoValidRange.get_first(0), RotateIntoValidRange_Hook);
    if (!g_rotateIntoValidRange)
    {
        spdlog::error("SensorPatrolStep: hook failed to install");
        return;
    }

    spdlog::info("SensorPatrolStep: sensor patrol steps at most 30 times a second");

    auto tankRotateIntoValidRange = hook::pattern("83 EC 18 56 8B F1 80 BE 5C 04 00 00 01 57 74 12 8B 44 24 24 50 E8 ? ? ? ? 5F 5E 83 C4 18 C2 04 00");
    if (tankRotateIntoValidRange.size() != 1)
    {
        spdlog::error("SensorPatrolStep: tank pattern not found, tank not installed");
        return;
    }

    g_tankRotateIntoValidRange = safetyhook::create_inline(tankRotateIntoValidRange.get_first(0), TankRotateIntoValidRange_Hook);
    if (!g_tankRotateIntoValidRange)
    {
        spdlog::error("SensorPatrolStep: tank hook failed to install");
        return;
    }

    spdlog::info("SensorPatrolStep: tank patrol steps at most 30 times a second");
}

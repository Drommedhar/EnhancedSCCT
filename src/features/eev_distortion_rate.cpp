#include "stdafx.h"
#include "feature.hpp"

// The EMF vision distortion texture is drawn at a new random rotation every rendered frame, so at high FPS the
// rotations blend into a smooth haze. A new rotation is now rolled at most every 1/30 seconds.

constexpr bool bEEVDistortionRate = true;

namespace
{
    constexpr double StepTime = 1.0 / 30.0;

    using RandFn = int(__cdecl*)();
    RandFn g_rand = nullptr;

    int    g_angle = 0;
    double g_last = -1.0;

    double Now()
    {
        static const double frequency = []
        {
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return static_cast<double>(f.QuadPart);
        }();
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return static_cast<double>(now.QuadPart) / frequency;
    }

    int __cdecl HeldRand()
    {
        const double now = Now();
        if (g_last >= 0.0)
        {
            const double elapsed = now - g_last;
            if (elapsed >= 0.0 && elapsed < StepTime)
                return g_angle;
            g_last = elapsed < 1.0 ? g_last + std::floor(elapsed / StepTime) * StepTime : now;
        }
        else
            g_last = now;

        g_angle = g_rand();
        return g_angle;
    }
}

FEATURE(PreInit, EEVDistortionRate)
{
    if (!bEEVDistortionRate)
        return;

    auto pattern = hook::pattern("6A 12 8B CF FF 92 20 01 00 00 6A 00 8B D8 E8 ? ? ? ? 8B 97 A4 01 00 00 89 44 24 10 DB 44 24 10 8B 86 58 08 00 00");
    if (pattern.size() != 1)
    {
        spdlog::error("EEVDistortionRate: pattern not found, not installed");
        return;
    }

    uint8_t* call = pattern.get_first<uint8_t>(0x0E);
    g_rand = reinterpret_cast<RandFn>(injector::GetBranchDestination(call).as_int());
    injector::MakeCALL(call, reinterpret_cast<void*>(&HeldRand), true);

    spdlog::info("EEVDistortionRate: EMF distortion rotation rolls at 30 Hz");
}

#include "stdafx.h"
#include "feature.hpp"

// The night vision, thermal and EMF noise overlays draw a new random rotation and offset every rendered
// frame, so at high FPS the grain changes too fast. Each overlay now rolls new values at 30 Hz, and
// repeats them in between.

constexpr bool bVisionNoiseRate = true;

namespace
{
    constexpr double StepTime = 1.0 / 30.0;

    using FrandFn = float(__cdecl*)();
    FrandFn g_frand = nullptr;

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

    // Each overlay asks for an angle followed by two offsets. The angle call decides whether to roll new ones.
    struct Overlay
    {
        float  values[3] = {};
        double last = -1.0;

        void Refresh()
        {
            const double now = Now();
            if (last >= 0.0)
            {
                const double elapsed = now - last;
                if (elapsed >= 0.0 && elapsed < StepTime)
                    return;
                last = elapsed < 1.0 ? last + std::floor(elapsed / StepTime) * StepTime : now;
            }
            else
                last = now;

            for (float& value : values)
                value = g_frand();
        }
    };

    // Night vision, thermal vision, EMF vision
    Overlay g_overlays[3];

    template <int O, int I>
    float __cdecl HeldFrand()
    {
        if constexpr (I == 0)
            g_overlays[O].Refresh();
        return g_overlays[O].values[I];
    }

    using HeldFn = float(__cdecl*)();
    constexpr HeldFn Held[3][3] =
    {
        { &HeldFrand<0, 0>, &HeldFrand<0, 1>, &HeldFrand<0, 2> },
        { &HeldFrand<1, 0>, &HeldFrand<1, 1>, &HeldFrand<1, 2> },
        { &HeldFrand<2, 0>, &HeldFrand<2, 1>, &HeldFrand<2, 2> },
    };

    // Per overlay: the angle call, then the call pair for the two offsets
    struct Calls
    {
        const char* anglePattern;
        ptrdiff_t   angle;
        const char* offsetPattern;
        ptrdiff_t   first;
        ptrdiff_t   second;
    };

    constexpr Calls OverlayCalls[3] =
    {
        { "D9 5C 24 18 E8 ? ? ? ? D9 54 24 10 83 EC 08 DD 1C 24 E8", 0x04,
          "83 C4 08 E8 ? ? ? ? D8 4C 24 18 D9 5C 24 1C E8 ? ? ? ? D8 4C 24 20", 0x03, 0x10 },
        { "53 55 E8 ? ? ? ? D9 54 24 20 83 EC 08 DD 1C 24 E8", 0x02,
          "D9 E0 89 44 24 28 D9 5C 24 2C E8 ? ? ? ? D8 4C 24 18 8B 4C 24 20 8B 54 24 24 C7 44 24 34 00 00 00 00 D9 5C 24 30 89 4C 24 38 89 54 24 3C E8 ? ? ? ? D8 4C 24 1C", 0x0A, 0x2F }, // 10C9AD7C
        { "D9 5C 24 08 E8 ? ? ? ? D9 54 24 0C 83 EC 08 DD 1C 24 E8", 0x04,
          "FF 92 04 01 00 00 E8 ? ? ? ? D8 4C 24 08 D9 5C 24 14 E8 ? ? ? ? D8 4C 24 3C", 0x06, 0x13 },
    };

    bool CallsFrand(const uint8_t* call)
    {
        return call[0] == 0xE8 && call + 5 + *reinterpret_cast<const int32_t*>(call + 1) == reinterpret_cast<const uint8_t*>(g_frand);
    }
}

FEATURE(PreInit, VisionNoiseRate)
{
    if (!bVisionNoiseRate)
        return;

    auto frand = hook::pattern("51 E8 ? ? ? ? 89 04 24 DB 04 24 D8 0D ? ? ? ? 59 C3");
    if (frand.size() != 1)
    {
        spdlog::error("VisionNoiseRate: pattern not found, not installed");
        return;
    }
    g_frand = reinterpret_cast<FrandFn>(frand.get_first(0));

    uint8_t* sites[3][3] = {};
    for (int o = 0; o < 3; o++)
    {
        auto angle  = hook::pattern(OverlayCalls[o].anglePattern);
        auto offset = hook::pattern(OverlayCalls[o].offsetPattern);
        if (angle.size() != 1 || offset.size() != 1)
        {
            spdlog::error("VisionNoiseRate: overlay {} pattern not found, not installed", o);
            return;
        }
        sites[o][0] = angle.get_first<uint8_t>(OverlayCalls[o].angle);
        sites[o][1] = offset.get_first<uint8_t>(OverlayCalls[o].first);
        sites[o][2] = offset.get_first<uint8_t>(OverlayCalls[o].second);
        for (uint8_t* site : sites[o])
        {
            if (!CallsFrand(site))
            {
                spdlog::error("VisionNoiseRate: overlay {} call at {} is not appFrand, not installed", o, static_cast<void*>(site));
                return;
            }
        }
    }

    for (int o = 0; o < 3; o++)
        for (int i = 0; i < 3; i++)
            injector::MakeCALL(sites[o][i], reinterpret_cast<void*>(Held[o][i]), true);

    spdlog::info("VisionNoiseRate: night vision, thermal and EMF noise roll at 30 Hz");
}

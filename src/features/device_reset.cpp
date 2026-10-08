#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// Reset the device in place so overlays can survive. If Reset fails,
// fall back to releasing and recreating the device.

constexpr bool bDeviceReset = true;

FEATURE(PreInit, DeviceReset)
{
    if (!bDeviceReset)
        return;

    auto gate = hook::pattern("39 1D ? ? ? ? 8B CE 74 0E 8D 86 FC 4C 00 00 50 E8 ? ? ? ? EB 05 E8 ? ? ? ? 39 9E 3C 4D 00 00 75 2D"); // 10CA3F04
    if (gate.size() != 1 || *gate.get_first<int*>(2) != &scct::GIsEditor)
    {
        spdlog::error("DeviceReset: pattern not found, not installed");
        return;
    }

    // The GIsEditor test in front of the Reset arm
    injector::MakeNOP(gate.get_first(8), 2, true);

    spdlog::info("DeviceReset: SetRes resets the device in place instead of recreating it");
}

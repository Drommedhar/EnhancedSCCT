#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "fps_limit.hpp"

#include <bit>

// The cap is a minimum frame time the main loop waits out (stock 0.01, 100 fps). Co-op sessions use the
// netcode's step instead. The loaded value is replaced each frame rather than the constant, so the Display
// page's FPS Limit can change it live.

static Config::Value nFPSLimit("General", "FPSLimit", 100);

namespace
{
    // Leaves headroom for present jitter, so the cap never blocks on vsync or leaves the VRR range
    constexpr int32_t RefreshMargin = 3;

    SafetyHookMid g_loadMaxDelta{};
    int32_t       g_fps      = 100;
    float         g_minDelta = 0.01f;   // for a fixed cap

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    // A null window means the primary monitor
    int32_t RefreshRate(HWND window)
    {
        MONITORINFOEXW monitor{};
        DEVMODEW mode{};
        monitor.cbSize = sizeof(monitor);
        mode.dmSize = sizeof(mode);

        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY), &monitor) ||
            !EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode) ||
            mode.dmDisplayFrequency <= 1)
            return 0;

        return static_cast<int32_t>(mode.dmDisplayFrequency);
    }

    // Checked once a second, to follow a fullscreen mode change or a move to another monitor
    void LoadMaxDelta_Hook(SafetyHookContext& ctx)
    {
        if (g_fps >= 0)
        {
            ctx.edx = std::bit_cast<uint32_t>(g_minDelta);
            return;
        }

        static int64_t frequency = 0;
        static int64_t next = 0;
        static int32_t refresh = -1;
        static float   minDelta = 0.0f;

        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);

        if (now.QuadPart >= next)
        {
            if (!frequency)
            {
                LARGE_INTEGER f;
                QueryPerformanceFrequency(&f);
                frequency = f.QuadPart;
            }
            next = now.QuadPart + frequency;

            // Without focus there is no window to ask, so the last rate stands.
            // Before the first window, the primary monitor's rate is used.
            HWND window = GetActiveWindow();
            int32_t rate = window || refresh <= 0 ? RefreshRate(window) : refresh;
            if (rate != refresh)
            {
                refresh = rate;
                int32_t cap = std::max(rate - RefreshMargin, 0);
                minDelta = cap ? 1.0f / static_cast<float>(cap) : 0.0f;

                if (cap)
                    spdlog::info("FPSLimit: monitor refresh rate is {} Hz, capping at {}", rate, cap);
                else
                    spdlog::error("FPSLimit: monitor refresh rate unreadable, frame rate uncapped");
            }
        }

        ctx.edx = std::bit_cast<uint32_t>(minDelta);
    }
}

int32_t FPSLimit_Current()
{
    return g_fps;
}

bool FPSLimit_Set(int32_t fps)
{
    if (!g_loadMaxDelta)
        return false;

    g_fps = fps;
    g_minDelta = fps > 0 ? 1.0f / static_cast<float>(fps) : 0.0f;
    nFPSLimit.value = static_cast<float>(fps);
    Config::Write(nFPSLimit);

    if (fps > 0)
        spdlog::info("FPSLimit: frame rate capped at {}", fps);
    else
        spdlog::info("FPSLimit: frame rate {}", fps ? "capped under the monitor refresh rate" : "uncapped");
    return true;
}

bool EditorLaunchRequested();

FEATURE(PreInit, FPSLimit)
{
    // The editor caps its own frame rate in UnrealEd.ini, so the stock 100 fps wait goes too
    const bool editor = EditorLaunchRequested();
    int32_t fps = nFPSLimit;
    if (editor)
        fps = 0;

    // Loads MinDelta, then MaxDelta
    auto pattern = hook::pattern("8B 15 ? ? ? ? A1 ? ? ? ? 89 54 24 10 89 44 24 18"); // 1090BF4E
    if (pattern.size() != 1)
    {
        spdlog::error("FPSLimit: pattern not found, frame cap not changed");
        return;
    }

    auto minDelta = *pattern.get_first<uintptr_t>(2);
    if (!BytesAre(minDelta, { 0x0A, 0xD7, 0x23, 0x3C }))   // 0.01f
    {
        spdlog::error("FPSLimit: unexpected bytes at {:08X}, frame cap not changed", minDelta);
        return;
    }

    g_fps = fps;
    g_minDelta = fps > 0 ? 1.0f / static_cast<float>(fps) : 0.0f;
    g_loadMaxDelta = safetyhook::create_mid(pattern.get_first(6), LoadMaxDelta_Hook);
    if (!g_loadMaxDelta)
    {
        spdlog::error("FPSLimit: hook at {:08X} failed, frame cap not changed", reinterpret_cast<uintptr_t>(pattern.get_first(6)));
        return;
    }

    if (editor)
        spdlog::info("FPSLimit: off under the editor, its Max FPS caps the frame rate");
    else if (fps < 0)
        spdlog::info("FPSLimit: frame rate capped {} under the monitor refresh rate", RefreshMargin);
    else if (fps)
        spdlog::info("FPSLimit: frame rate capped at {} (minimum frame time {:.6f} s)", fps, g_minDelta);
    else
        spdlog::info("FPSLimit: frame rate uncapped");
}

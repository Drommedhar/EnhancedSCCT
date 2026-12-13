#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "fps_limit.hpp"

#include <bit>
#include <timeapi.h>

// The cap is a minimum frame time the main loop waits out (stock 0.01, 100 fps). Co-op sessions use the
// netcode's step instead. The loaded value is replaced each frame rather than the constant, so the Display
// page's FPS Limit can change it live.

static Config::Value nFPSLimit("General", "FPSLimit", 100);
// A timedemo (-playtimedemo=) replays each recorded frame with its recorded frame time and skips the frame wait, so it
// runs as fast as the machine draws (Sam's path stays right: the game steps by the recorded times). 1: each frame takes
// the time it was recorded with (the demo as it was played)
static Config::Value bTimeDemoRealTime("General", "TimeDemoRealTime", false);

void TimeDemoFrame();   // console_restore.cpp: each replayed frame

namespace
{
    // Leaves headroom for present jitter, so the cap never blocks on vsync or leaves the VRR range
    constexpr int32_t RefreshMargin = 3;

    SafetyHookMid g_demoDelta{};
    SafetyHookMid g_demoPace{};
    bool          g_demoFrame = false;
    int64_t       g_demoDue = 0;   // QPC ticks: when the next replayed frame may start
    SafetyHookMid g_loadMaxDelta{};
    SafetyHookMid g_frameWait{};
    int32_t       g_fps      = 100;
    float         g_minDelta = 0.01f;   // for a fixed cap
    HANDLE        g_timer    = nullptr;
    double        g_margin   = 0.001;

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

    // The main loop's demo branch, about to take this frame's time from the recording
    void DemoDelta_Hook(SafetyHookContext&)
    {
        g_demoFrame = true;
        TimeDemoFrame();
    }

    // Where both branches meet, the frame's time at esp+0xC: a replayed frame is held until its recorded time has passed
    // since the last one's (a frame that drew too slowly does not make the next ones faster than recorded)
    void DemoPace_Hook(SafetyHookContext& ctx)
    {
        if (!g_demoFrame)
            return;
        g_demoFrame = false;
        const float dt = *reinterpret_cast<const float*>(ctx.esp + 0xC);
        static int64_t frequency = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (!(dt > 0.0f) || dt > 1.0f)
        {
            g_demoDue = now.QuadPart;
            return;
        }
        if (g_demoDue == 0 || now.QuadPart > g_demoDue + frequency / 4)
            g_demoDue = now.QuadPart;
        g_demoDue += static_cast<int64_t>(static_cast<double>(dt) * static_cast<double>(frequency));
        const double remaining = static_cast<double>(g_demoDue - now.QuadPart) / static_cast<double>(frequency) - g_margin;
        if (remaining > 0.0)
        {
            LARGE_INTEGER due;
            due.QuadPart = -static_cast<int64_t>(remaining * 1e7);
            if (g_timer && SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(g_timer, INFINITE);
        }
        do
            QueryPerformanceCounter(&now);
        while (now.QuadPart < g_demoDue);
    }

    // The stock wait yields with Sleep(0) until the frame is long enough, which holds a core for the whole
    // wait. Sleeping all but the margin leaves that loop only the end of the frame, still timed by its clock.
    void FrameWait_Hook(SafetyHookContext& ctx)
    {
        auto frame = reinterpret_cast<const float*>(ctx.esp + 0x10);   // DeltaTime, MinDelta
        double remaining = static_cast<double>(frame[1]) - frame[0] - g_margin;
        if (remaining <= 0.0)
            return;

        LARGE_INTEGER due;
        due.QuadPart = -static_cast<int64_t>(remaining * 1e7);
        if (SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE))
            WaitForSingleObject(g_timer, INFINITE);
    }
}

bool TimeDemoPlayback()
{
    static const bool playing = []
    {
        const wchar_t* cmd = GetCommandLineW();
        std::wstring line(cmd ? cmd : L"");
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(L"playtimedemo=") != std::wstring::npos;
    }();
    return playing;
}

// A timedemo being played or recorded: both take the game's own input (mouse look and movement as the original game
// handles them), so a demo recorded with the mod plays back the same with it, and the original release's demos play right
bool TimeDemoStockInput()
{
    static const bool demo = []
    {
        const wchar_t* cmd = GetCommandLineW();
        std::wstring line(cmd ? cmd : L"");
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(L"playtimedemo=") != std::wstring::npos || line.find(L"recordtimedemo=") != std::wstring::npos;
    }();
    return demo;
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
    auto pattern = hook::pattern("8B 15 ? ? ? ? A1 ? ? ? ? 89 54 24 10 89 44 24 18");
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

    // Before Windows 10 1803 there is no high resolution timer, a regular one needs the 1 ms period and a wider margin
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!g_timer)
    {
        timeBeginPeriod(1);
        g_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        g_margin = 0.002;
    }

    // Wine accepts the high resolution flag, but its timers may wake on whole milliseconds
    if (GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version"))
        g_margin = 0.002;

    auto wait = reinterpret_cast<uintptr_t>(pattern.get_first(0x7A));
    if (!g_timer || !BytesAre(wait, { 0x53, 0xD9, 0x5C, 0x24, 0x10, 0xE8 }))
        spdlog::error("FPSLimit: frame wait not found at {:08X}, the cap keeps the stock busy wait", wait);
    else if (!(g_frameWait = safetyhook::create_mid(pattern.get_first(0x7F), FrameWait_Hook)))
        spdlog::error("FPSLimit: frame wait hook at {:08X} failed, the cap keeps the stock busy wait", wait + 5);
    else
        spdlog::info("FPSLimit: frame wait sleeps until {:.1f} ms before the frame ends", g_margin * 1000.0);

    if (TimeDemoPlayback())
    {
        // The demo branch: push eax; call [edx+0xC0] (the input's recorded frame time); and where it rejoins: mov eax,[esp+0xC]; mov edx,[edi]
        // The first counts the replayed frames (General.TimeDemoTrace); with General.TimeDemoRealTime, the second holds each
        auto delta = reinterpret_cast<uintptr_t>(pattern.get_first(0x40));
        auto join = reinterpret_cast<uintptr_t>(pattern.get_first(0xB7));
        if (!BytesAre(delta, { 0x50, 0xFF, 0x92, 0xC0, 0x00, 0x00, 0x00 }) || !BytesAre(join, { 0x8B, 0x44, 0x24, 0x0C, 0x8B, 0x17 }))
            spdlog::error("FPSLimit: the timedemo branch is not as expected at {:08X} / {:08X}, the demo runs as fast as it draws", delta, join);
        else if (!(g_demoDelta = safetyhook::create_mid(pattern.get_first(0x40), DemoDelta_Hook)) ||
                 (bTimeDemoRealTime && !(g_demoPace = safetyhook::create_mid(pattern.get_first(0xB7), DemoPace_Hook))))
            spdlog::error("FPSLimit: timedemo hooks failed, the demo runs as fast as it draws");
        else if (bTimeDemoRealTime)
            spdlog::info("FPSLimit: timedemo playback: each frame takes the time it was recorded with (General.TimeDemoRealTime)");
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

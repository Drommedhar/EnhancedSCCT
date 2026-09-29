#include "stdafx.h"
#include "feature.hpp"

#include <array>
#include <cmath>
#include <unordered_map>

// The camera's hit, tilt and shake effects step once per frame, and shake and tilt only fade on the frame they
// reach their swing target, so at high FPS each swing takes many frames and a fall-damage shake lasts ~17x
// longer (0.27 s at 30 FPS, 4.6 s at 800). The effects now step at 30 Hz, the console rate, and each frame
// is drawn between the last two steps.

constexpr bool bCameraShake = true;

namespace
{
    constexpr float StepTime  = 1.0f / 30.0f;
    constexpr int   MaxSteps  = 4;      // a longer hitch drops the rest
    constexpr float ResumeGap = 1.0f;

    // AEPlayerCam effect ints, m_hitRoll .. m_shakeFadeOut
    constexpr ptrdiff_t Cam_Effects = 0x124C;
    enum Effect { HitRoll, HitFadeOut, TiltPitch, TiltTarget, TiltSpeed, TiltFadeOut, ShakeRoll, ShakeTarget,
                  ShakeSpeed, ShakeFadeOut, EffectCount };
    using Effects = std::array<int32_t, EffectCount>;

    constexpr ptrdiff_t Actor_Level       = 0x78;
    constexpr ptrdiff_t Level_TimeSeconds = 0x430;

    struct Cam
    {
        Effects sim{};      // after the last step
        Effects left{};     // as written back after the last call, to spot script writes
        Effects back{};     // before the last step
        float accumulator = 0.0f;
        float lastTime    = 0.0f;
    };

    SafetyHookInline g_apply{};
    std::unordered_map<uint8_t*, Cam> g_cams;

    Effects& Fields(uint8_t* cam)
    {
        return *reinterpret_cast<Effects*>(cam + Cam_Effects);
    }

    float Approach(float current, float target, float speed)
    {
        const float step = speed * StepTime;
        return current + std::clamp(target - current, -step, step);
    }

    int32_t Whole(float value)
    {
        return static_cast<int32_t>(std::trunc(value));
    }

    // One stock update at the step time: the roll chases its target, and each time it arrives the target fades
    // and flips sides
    void Swing(int32_t& roll, int32_t& target, int32_t speed, int32_t fadeOut)
    {
        if (roll == 0 && target == 0)
            return;
        if (roll == target)
            target = Whole(-Approach(float(target), 0.0f, float(fadeOut)));
        roll = Whole(Approach(float(roll), float(target), float(speed)));
    }

    void Step(Effects& e)
    {
        if (e[HitRoll] != 0)
            e[HitRoll] = Whole(Approach(float(e[HitRoll]), 0.0f, float(e[HitFadeOut])));
        Swing(e[TiltPitch], e[TiltTarget], e[TiltSpeed], e[TiltFadeOut]);
        Swing(e[ShakeRoll], e[ShakeTarget], e[ShakeSpeed], e[ShakeFadeOut]);
    }

    // Applies the effects to the view rotation, then advances them by the frame's DeltaTime
    void __fastcall Apply_Hook(uint8_t* cam, void*, int32_t pitch, int32_t yaw, int32_t roll, int32_t relative)
    {
        uint8_t* level = *reinterpret_cast<uint8_t**>(cam + Actor_Level);
        if (!level)
            return g_apply.thiscall<void>(cam, pitch, yaw, roll, relative);

        const float now = *reinterpret_cast<float*>(level + Level_TimeSeconds);
        Effects& fields = Fields(cam);

        auto [it, added] = g_cams.try_emplace(cam);
        Cam& state = it->second;
        if (added || now < state.lastTime || now - state.lastTime > ResumeGap)
        {
            state.sim = state.left = state.back = fields;
            state.accumulator = 0.0f;
        }
        else
        {
            // Hit, Tilt, Shake and ResetEffects write the fields directly
            for (size_t i = 0; i < EffectCount; ++i)
            {
                if (fields[i] != state.left[i])
                    state.sim[i] = state.back[i] = fields[i];
            }
            state.accumulator += now - state.lastTime;
        }
        state.lastTime = now;

        for (int steps = 0; state.accumulator >= StepTime; ++steps)
        {
            if (steps == MaxSteps)
            {
                state.accumulator = 0.0f;
                break;
            }
            state.back = state.sim;
            Step(state.sim);
            state.accumulator -= StepTime;
        }

        // The stock update applies the values it finds, then moves them; with no speed they stay put, and the
        // fields get the simulated state back afterwards
        const float alpha = state.accumulator / StepTime;
        auto drawn = [&](Effect i) { return int32_t(std::lround(state.back[i] + (state.sim[i] - state.back[i]) * alpha)); };
        fields = state.sim;
        fields[HitRoll]   = drawn(HitRoll);
        fields[TiltPitch] = drawn(TiltPitch);
        fields[ShakeRoll] = drawn(ShakeRoll);
        fields[HitFadeOut] = fields[TiltSpeed] = fields[TiltFadeOut] = fields[ShakeSpeed] = fields[ShakeFadeOut] = 0;

        g_apply.thiscall<void>(cam, pitch, yaw, roll, relative);

        fields = state.left = state.sim;
    }
}

FEATURE(PreInit, CameraShake)
{
    if (!bCameraShake)
        return;

    auto apply = hook::pattern("81 EC 64 01 00 00 53 55 8B D9 8B 83 4C 12 00 00 56 8B B4 24 80 01 00 00 33 ED 3B C5 57"); // 10C083D0
    if (apply.size() != 1)
    {
        spdlog::error("CameraShake: pattern not found, not installed");
        return;
    }

    g_apply = safetyhook::create_inline(apply.get_first(0), Apply_Hook);
    if (!g_apply)
    {
        spdlog::error("CameraShake: hook failed to install");
        return;
    }

    spdlog::info("CameraShake: hit, tilt and shake step at 30 Hz, drawn interpolated");
}

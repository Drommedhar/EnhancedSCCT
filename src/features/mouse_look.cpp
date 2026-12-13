#include "stdafx.h"
#include "feature.hpp"

#include <cmath>
#include <deque>
#include <unordered_map>

// The camera turns the mouse into whole rotator units every frame (truncated), so at high FPS most of each
// frame's turn is thrown away and slow movement does nothing. The slider was also hyperbolic past 100 (x20 at
// 200, ~800 rotator units per mouse count) and mouse frames went through the stick's response curve.
// Mouse frames now use a linear slider (200 = stock 100), no response curve, and both look axes
// carry their fraction to the next frame.
// Frames without a mouse count went down the stick path, which glided on the last mouse frame's rate as if the
// stick were held, and weapon bloom read that one frame's rate, which is huge for a single count at high FPS.
// The stick path now starts from rest after mouse look, and bloom reads the mouse rate over the last 1/30 s.

constexpr bool bMouseLook = true;

namespace
{
    // Offsets from the pattern starts, in the camera's look-input function
    constexpr ptrdiff_t CurveCall       = 0x03;   // mouse frames: response curve, thiscall, 3 args
    constexpr ptrdiff_t SensitivityCall = 0x1C;   // mouse frames: slider -> gain, cdecl float(float)
    constexpr ptrdiff_t YawToInt        = 0x0C;   // ftol of this frame's yaw
    constexpr ptrdiff_t PitchToInt      = 0x29;   // ftol of this frame's pitch

    // Camera
    constexpr ptrdiff_t Cam_Level      = 0x78;
    constexpr ptrdiff_t Cam_Controller = 0x1198;
    constexpr ptrdiff_t Cam_LookYaw    = 0x1244;   // look rate, smoothed by the stick path, read by weapon bloom
    constexpr ptrdiff_t Cam_LookPitch  = 0x1248;

    // PlayerController
    constexpr ptrdiff_t PC_aMouseX = 0x3A0;
    constexpr ptrdiff_t PC_aMouseY = 0x3A4;
    constexpr ptrdiff_t PC_aTurn   = 0x3B8;
    constexpr ptrdiff_t PC_aLookUp = 0x3BC;

    constexpr ptrdiff_t Level_DeltaTime = 0x75C;   // m_dT
    constexpr ptrdiff_t Level_TimeSeconds = 0x430;

    constexpr float RateWindow = 1.0f / 30.0f;

    // Gain per slider point, relative to the stock gain at 100 (1.0)
    constexpr float GainPerPoint = 1.0f / 200.0f;

    // Keyed by camera address, which a reloaded level can hand to a new camera. Level time going backwards marks
    // a new level, so the entry starts over; a stale carry would turn one machine's camera a unit differently in
    // co-op and desync the session.
    struct Carry { float yaw = 0.0f; float pitch = 0.0f; float time = 0.0f; };
    std::unordered_map<uint8_t*, Carry> g_carry;

    struct Sample { float dt; float yaw; float pitch; bool mouse; };
    std::unordered_map<uint8_t*, std::deque<Sample>> g_recent;

    SafetyHookInline g_look{};

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    float __cdecl LinearSensitivity(float slider)
    {
        return std::clamp(slider, 1.0f, 200.0f) * GainPerPoint;
    }

    int32_t Whole(float value, float& carry)
    {
        const float total = value + carry;
        const float whole = std::trunc(total);
        carry = total - whole;
        return static_cast<int32_t>(whole);
    }

    int32_t __cdecl YawCarry(float value, uint8_t* cam)   { return Whole(value, g_carry[cam].yaw); }
    int32_t __cdecl PitchCarry(float value, uint8_t* cam) { return Whole(value, g_carry[cam].pitch); }

    void __fastcall Look_Hook(uint8_t* cam, void*)
    {
        uint8_t* controller = Field<uint8_t*>(cam, Cam_Controller);
        uint8_t* level = Field<uint8_t*>(cam, Cam_Level);
        const float dt = Field<float>(level, Level_DeltaTime);
        const bool mouse = Field<float>(controller, PC_aMouseX) != 0.0f || Field<float>(controller, PC_aMouseY) != 0.0f;

        auto& recent = g_recent[cam];
        auto& carry = g_carry[cam];
        const float time = Field<float>(level, Level_TimeSeconds);
        if (time < carry.time)
        {
            carry = {};
            recent.clear();
        }
        carry.time = time;
        const bool wasMouse = !recent.empty() && std::any_of(recent.begin(), recent.end(), [](const Sample& s) { return s.mouse; });
        if (!mouse && wasMouse)
        {
            Field<float>(cam, Cam_LookYaw)   = 0.0f;
            Field<float>(cam, Cam_LookPitch) = 0.0f;
        }

        const Sample sample = mouse
            ? Sample{ dt, Field<float>(controller, PC_aTurn) * dt, Field<float>(controller, PC_aLookUp) * dt, true }
            : Sample{ dt, 0.0f, 0.0f, false };

        g_look.thiscall<void>(cam);

        if (dt <= 0.0f)
            return;

        recent.push_back(sample);
        float window = 0.0f;
        for (const Sample& s : recent)
            window += s.dt;
        while (recent.size() > 1 && window - recent.front().dt >= RateWindow)
        {
            window -= recent.front().dt;
            recent.pop_front();
        }

        float yaw = 0.0f, pitch = 0.0f;
        bool anyMouse = false;
        for (const Sample& s : recent)
        {
            yaw += s.yaw;
            pitch += s.pitch;
            anyMouse |= s.mouse;
        }

        if (!anyMouse)
            return;

        window = std::max(window, RateWindow);
        Field<float>(cam, Cam_LookYaw)   = yaw / window;
        Field<float>(cam, Cam_LookPitch) = pitch / window;
    }

    // Stand-ins for the CRT ftol at both sites: value in ST0 (popped), result in EAX, the camera in ESI
    __declspec(naked) void YawToInt_Hook()
    {
        __asm
        {
            push esi
            sub  esp, 4
            fstp dword ptr [esp]
            call YawCarry
            add  esp, 8
            ret
        }
    }

    __declspec(naked) void PitchToInt_Hook()
    {
        __asm
        {
            push esi
            sub  esp, 4
            fstp dword ptr [esp]
            call PitchCarry
            add  esp, 8
            ret
        }
    }
}

bool TimeDemoStockInput();   // fps_limit.cpp

FEATURE(PreInit, MouseLook)
{
    if (!bMouseLook)
        return;
    // A timedemo replays the mouse counts as recorded: they turn the camera as the original game does, played or recorded
    if (TimeDemoStockInput())
    {
        spdlog::info("MouseLook: off while a timedemo plays or records (the original game's mouse look, as demos are recorded with)");
        return;
    }

    auto gain = hook::pattern("50 8B CE E8 ? ? ? ? 8B 8E 98 11 00 00 8B 91 88 04 00 00 8B 42 2C 50 D9 5C 24 28 E8 ? ? ? ? D8 4C 24 28 D9 44 24 14 83 C4 04 D8 C9 D9 5C 24 10");
    auto turn = hook::pattern("D8 8E 7C 12 00 00 D8 8F 5C 07 00 00 E8 ? ? ? ? D8 4C 24 14 8B D8 89 5C 24 24 D8 8E 80 12 00 00 D8 8F 5C 07 00 00 D9 E0 E8 ? ? ? ? D9 86 90 12 00 00 8B 7C 24 30 8B 54 24 2C");
    auto look = hook::pattern("83 EC 40 53 55 56 8B F1 8B 86 9C 11 00 00 05 F4 00 00 00 8B 08 8B 50 04 8B 40 08 89 44 24 3C 8A 86 94 11 00 00 3C 1A");
    if (gain.size() != 1 || turn.size() != 1 || look.size() != 1)
    {
        spdlog::error("MouseLook: pattern not found, not installed");
        return;
    }

    uint8_t* gainCode = gain.get_first<uint8_t>();
    uint8_t* turnCode = turn.get_first<uint8_t>();
    if (injector::GetBranchDestination(turnCode + YawToInt).as_int() != injector::GetBranchDestination(turnCode + PitchToInt).as_int())
    {
        spdlog::error("MouseLook: unexpected call targets, not installed");
        return;
    }

    g_look = safetyhook::create_inline(look.get_first(0), Look_Hook);
    if (!g_look)
    {
        spdlog::error("MouseLook: hook failed to install");
        return;
    }

    // call curve -> fld1 ; add esp,0Ch (the callee popped its three arguments)
    static uint8_t OneInstead[] = { 0xD9, 0xE8, 0x83, 0xC4, 0x0C };
    injector::WriteMemoryRaw(gainCode + CurveCall, OneInstead, sizeof(OneInstead), true);
    injector::MakeCALL(gainCode + SensitivityCall, reinterpret_cast<void*>(&LinearSensitivity), true);
    injector::MakeCALL(turnCode + YawToInt, reinterpret_cast<void*>(&YawToInt_Hook), true);
    injector::MakeCALL(turnCode + PitchToInt, reinterpret_cast<void*>(&PitchToInt_Hook), true);

    spdlog::info("MouseLook: linear sensitivity, no response curve, sub-unit turns carried between frames, no stick glide, bloom over 1/30 s");
}

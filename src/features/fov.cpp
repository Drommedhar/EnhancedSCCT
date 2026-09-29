#include "stdafx.h"
#include "feature.hpp"

#include <cmath>
#include <numbers>

// UpdateMatrices treats the FOV as horizontal at the viewport's aspect, so a wider screen loses
// vertical view. The FOV is widened just before every FCameraSceneNode builds its matrices (the player
// view, WorldToScreen, ScreenToWorld, portals), so the vertical view is the one it gives at 4:3.

constexpr bool bHorPlusFOV = true;

namespace
{
    constexpr ptrdiff_t SceneNode_Viewport  = 0x04;
    constexpr ptrdiff_t CameraSceneNode_FOV = 0x248;
    constexpr ptrdiff_t Viewport_Input      = 0x5C;
    constexpr ptrdiff_t Viewport_SizeX      = 0x8C;
    constexpr ptrdiff_t Viewport_SizeY      = 0x90;
    constexpr size_t    Input_DemoRunning   = 0xBC / sizeof(void*);

    SafetyHookMid g_updateMatrices{};

    float HorPlus(float fov, double aspect)
    {
        constexpr double BaseAspect = 4.0 / 3.0;
        constexpr double DegToRad   = std::numbers::pi / 180.0;

        return static_cast<float>(2.0 * std::atan(std::tan(fov * 0.5 * DegToRad) * aspect / BaseAspect) / DegToRad);
    }

    bool DemoRunning(void* input)
    {
        using Fn = int(__thiscall*)(void*);
        return reinterpret_cast<Fn>((*static_cast<void***>(input))[Input_DemoRunning])(input) != 0;
    }

    // EBX is the scene node being constructed
    void UpdateMatrices_Hook(SafetyHookContext& ctx)
    {
        auto node     = reinterpret_cast<uint8_t*>(ctx.ebx);
        auto viewport = *reinterpret_cast<uint8_t**>(node + SceneNode_Viewport);

        auto sizeX = *reinterpret_cast<int32_t*>(viewport + Viewport_SizeX);
        auto sizeY = *reinterpret_cast<int32_t*>(viewport + Viewport_SizeY);

        if (sizeX <= 0 || sizeY <= 0)
            return;

        auto input = *reinterpret_cast<void**>(viewport + Viewport_Input);

        if (input && DemoRunning(input))
            return;

        auto& fov = *reinterpret_cast<float*>(node + CameraSceneNode_FOV);
        fov = HorPlus(fov, static_cast<double>(sizeX) / sizeY);
    }
}

FEATURE(PreInit, FOV)
{
    if (!bHorPlusFOV)
        return;

    // The FOV store, then the UpdateMatrices call that is hooked
    auto pattern = hook::pattern("89 93 48 02 00 00 E8 ? ? ? ? 5F 5E 5D 8B C3 5B 83 C4 6C"); // 10AC29A1
    if (pattern.size() != 1)
    {
        spdlog::error("FOV: pattern not found, not installed");
        return;
    }

    g_updateMatrices = safetyhook::create_mid(pattern.get_first(6), UpdateMatrices_Hook);
    spdlog::info("FOV: horizontal FOV widened to keep 4:3's vertical view");
}

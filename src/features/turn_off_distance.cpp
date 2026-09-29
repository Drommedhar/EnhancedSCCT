#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "turn_off_distance.hpp"

// Scales light turn-off and shadow distances. Zero keeps lights from fading out with distance.
// Changes apply to existing lights and newly spawned lights. Not applied while running under the editor.

static Config::Float fTurnOffDistanceScale("Graphics", "TurnOffDistanceScale", 1.0f);

namespace
{
    // ALight
    constexpr ptrdiff_t Object_Index                 = 0x04;    // slot in GObjObjects
    constexpr ptrdiff_t Light_TurnOffDistance        = 0x2C0;
    constexpr ptrdiff_t Light_ShadowsTurnOffStart    = 0x2C8;
    constexpr ptrdiff_t Light_ShadowsTurnOffDistance = 0x2CC;

    // Zero moves the shadow fade out of reach. The renderer only recomputes shadow fade while the distance is non-zero.
    constexpr float kNever = 1e30f;

    // A light's address can be reused once it is gone, so an entry is only trusted while the object still sits
    // in its GObjObjects slot, with the same vtable and the distance this feature last wrote
    struct Light
    {
        uintptr_t vtable;
        float     unscaled;
        float     written;
        float     shadowsStart;
        float     shadowsDistance;
    };

    SafetyHookInline shPostBeginPlay{};
    float scale = 1.0f;
    std::map<uint8_t*, Light> lights;

    float& Field(uint8_t* light, ptrdiff_t offset)
    {
        return *reinterpret_cast<float*>(light + offset);
    }

    float& TurnOffDistance(uint8_t* light)
    {
        return Field(light, Light_TurnOffDistance);
    }

    void ScaleShadows(uint8_t* light, const Light& known)
    {
        if (known.shadowsDistance <= 0.0f)
            return;

        Field(light, Light_ShadowsTurnOffStart)    = scale == 0.0f ? kNever : known.shadowsStart * scale;
        Field(light, Light_ShadowsTurnOffDistance) = scale == 0.0f ? kNever * 2.0f : known.shadowsDistance * scale;
    }

    bool StillOurs(uint8_t* light, const Light& known)
    {
        if (!scct::IsReadable(light, Light_ShadowsTurnOffDistance + sizeof(float)))
            return false;

        const int32_t index = *reinterpret_cast<int32_t*>(light + Object_Index);
        const auto& objects = scct::GObjObjects;
        return index >= 0 && index < objects.ArrayNum && static_cast<uint8_t**>(objects.Data)[index] == light &&
            *reinterpret_cast<uintptr_t*>(light) == known.vtable && TurnOffDistance(light) == known.written;
    }

    void ForgetDeadLights()
    {
        for (auto it = lights.begin(); it != lights.end();)
            it = StillOurs(it->first, it->second) ? std::next(it) : lights.erase(it);
    }

    void __fastcall LightPostBeginPlay(uint8_t* light, void*)
    {
        shPostBeginPlay.thiscall<void>(light);

        if (scct::GIsEditor)
            return;

        const float unscaled = TurnOffDistance(light);
        TurnOffDistance(light) = unscaled * scale;

        if (lights.size() >= 4096)
            ForgetDeadLights();
        const Light& known = lights[light] = { *reinterpret_cast<uintptr_t*>(light), unscaled, TurnOffDistance(light),
            Field(light, Light_ShadowsTurnOffStart), Field(light, Light_ShadowsTurnOffDistance) };
        ScaleShadows(light, known);
    }
}

float TurnOffDistance_Scale()
{
    return scale;
}

bool TurnOffDistance_Set(float value)
{
    if (value < 0.0f || !shPostBeginPlay)
        return false;

    scale = value;
    fTurnOffDistanceScale.value = value;
    Config::Write(fTurnOffDistanceScale);

    ForgetDeadLights();
    for (auto& [light, known] : lights)
    {
        known.written = known.unscaled * scale;
        TurnOffDistance(light) = known.written;
        ScaleShadows(light, known);
    }

    spdlog::info("TurnOffDistance: scale {}, {} lights in play updated", scale, lights.size());
    return true;
}

FEATURE(PreInit, TurnOffDistance)
{
    scale = fTurnOffDistanceScale;

    if (scale < 0.0f)
    {
        spdlog::error("TurnOffDistance: TurnOffDistanceScale = {} is negative, not installed", scale);
        scale = 1.0f;
        return;
    }

    auto postBeginPlay = hook::pattern("56 8B F1 E8 ? ? ? ? 8B 46 7C 8B 40 38 8B 88 A8 00 00 00");
    if (postBeginPlay.size() != 1)
    {
        spdlog::error("TurnOffDistance: pattern not found, not installed");
        return;
    }

    shPostBeginPlay = safetyhook::create_inline(postBeginPlay.get_first(0), LightPostBeginPlay);
    if (!shPostBeginPlay)
    {
        spdlog::error("TurnOffDistance: hook failed to install");
        return;
    }

    if (scale == 1.0f)
        spdlog::info("TurnOffDistance: light turn-off distances as shipped");
    else if (scale == 0.0f)
        spdlog::info("TurnOffDistance: lights never switch off with distance");
    else
        spdlog::info("TurnOffDistance: light turn-off distances x{}", scale);
}

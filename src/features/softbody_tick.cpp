#include "stdafx.h"
#include "feature.hpp"

#include <unordered_map>

// Soft bodies take one Verlet step per frame with a time step clamped to at least 0.015, so above ~66 FPS
// they run faster than real time. They now step at a fixed 30 Hz, the console rate, and each frame is drawn
// between the last two steps.

constexpr bool bSoftBodyTick = true;

namespace
{
    constexpr float StepTime  = 1.0f / 30.0f;
    constexpr int   MaxSteps  = 3;      // a longer hitch drops the rest instead of bursting steps
    constexpr float ResumeGap = 1.0f;   // a body unseen this long, or a new one at a reused address, starts over

    // UESoftBody
    constexpr ptrdiff_t Body_Owner       = 0x58;
    constexpr ptrdiff_t Body_Verts       = 0x90;
    constexpr ptrdiff_t Body_VertCount   = 0x94;
    constexpr ptrdiff_t Body_Attach      = 0xCC;    // 0x10 each, actor first
    constexpr ptrdiff_t Body_AttachCount = 0xD0;
    constexpr size_t    Body_UpdateAttachments = 0xC8 / 4;
    constexpr size_t    Body_UpdateBounds      = 0xCC / 4;

    constexpr ptrdiff_t Vert_Size   = 0x48;
    constexpr ptrdiff_t Vert_Pos    = 0x04;
    constexpr ptrdiff_t Attach_Size = 0x10;

    constexpr ptrdiff_t Actor_Level    = 0x78;
    constexpr ptrdiff_t Actor_Location = 0xE8;
    constexpr ptrdiff_t Actor_Velocity = 0x100;

    constexpr ptrdiff_t Level_TimeSeconds = 0x430;
    constexpr ptrdiff_t Level_DeltaTime   = 0x75C;  // m_dT

    struct Vec3 { float x, y, z; };

    struct Body
    {
        float accumulator = 0.0f;
        float lastTime    = 0.0f;
        std::vector<Vec3> back;     // before the last step
        std::vector<Vec3> front;    // after it
    };

    SafetyHookInline g_tick{};
    SafetyHookInline g_update{};

    float g_stepTime = StepTime;    // Update loads its time step from here instead of m_dT
    float g_lastTime = 0.0f;
    uint8_t* g_drawn = nullptr;     // its verts hold the drawn pose until its Tick returns
    std::unordered_map<uint8_t*, Body> g_bodies;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    Vec3& VertPos(uint8_t* body, size_t i)
    {
        return Field<Vec3>(Field<uint8_t*>(body, Body_Verts), i * Vert_Size + Vert_Pos);
    }

    size_t VertCount(uint8_t* body)
    {
        return static_cast<size_t>(std::max(Field<int32_t>(body, Body_VertCount), 0));
    }

    void Capture(uint8_t* body, std::vector<Vec3>& out)
    {
        out.resize(VertCount(body));
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = VertPos(body, i);
    }

    void CallSlot(uint8_t* body, size_t slot)
    {
        reinterpret_cast<void(__thiscall*)(uint8_t*)>((*reinterpret_cast<void***>(body))[slot])(body);
    }

    // UpdateAttachments sets each attached actor's Velocity from its last move over the step time, which is
    // wrong for a move to the drawn pose, so it is set from this frame's whole move instead
    void Redraw(uint8_t* body, const std::vector<std::pair<uint8_t*, Vec3>>& attachedFrom, float deltaTime)
    {
        CallSlot(body, Body_UpdateAttachments);
        CallSlot(body, Body_UpdateBounds);

        if (deltaTime <= 0.0f)
            return;

        for (const auto& [actor, from] : attachedFrom)
        {
            const Vec3& to = Field<Vec3>(actor, Actor_Location);
            Field<Vec3>(actor, Actor_Velocity) = { (to.x - from.x) / deltaTime, (to.y - from.y) / deltaTime,
                (to.z - from.z) / deltaTime };
        }
    }

    void __fastcall Update_Hook(uint8_t* body, void*)
    {
        uint8_t* level = Field<uint8_t*>(Field<uint8_t*>(body, Body_Owner), Actor_Level);
        const float now = Field<float>(level, Level_TimeSeconds);
        const float deltaTime = std::max(Field<float>(level, Level_DeltaTime), 0.0f);

        // A new level or a loaded save
        if (now < g_lastTime)
            g_bodies.clear();
        g_lastTime = now;

        Body& state = g_bodies[body];
        if (state.back.size() != VertCount(body) || now - state.lastTime > ResumeGap)
            state.accumulator = StepTime;
        else
            state.accumulator += deltaTime;
        state.lastTime = now;

        std::vector<std::pair<uint8_t*, Vec3>> attachedFrom;
        for (int32_t i = 0; i < Field<int32_t>(body, Body_AttachCount); ++i)
        {
            uint8_t* actor = Field<uint8_t*>(Field<uint8_t*>(body, Body_Attach), i * Attach_Size);
            if (actor)
                attachedFrom.emplace_back(actor, Field<Vec3>(actor, Actor_Location));
        }

        for (int steps = 0; state.accumulator >= StepTime; ++steps)
        {
            if (steps == MaxSteps)
            {
                state.accumulator = 0.0f;
                break;
            }
            Capture(body, state.back);
            g_update.thiscall<void>(body);
            state.accumulator -= StepTime;
        }

        Capture(body, state.front);
        if (state.front.size() != state.back.size())
            return;

        const float alpha = state.accumulator / StepTime;
        for (size_t i = 0; i < state.front.size(); ++i)
        {
            const Vec3& a = state.back[i];
            const Vec3& b = state.front[i];
            VertPos(body, i) = { a.x + (b.x - a.x) * alpha, a.y + (b.y - a.y) * alpha, a.z + (b.z - a.z) * alpha };
        }
        g_drawn = body;

        Redraw(body, attachedFrom, deltaTime);
    }

    // The subclass Update builds the render buffers (and moves a climbing pawn) from the drawn pose after the
    // base Update returns, so the simulated pose is only put back once the whole Tick is done
    void __fastcall Tick_Hook(uint8_t* body, void*)
    {
        g_tick.thiscall<void>(body);

        if (g_drawn != body)
            return;
        g_drawn = nullptr;

        auto it = g_bodies.find(body);
        if (it == g_bodies.end() || it->second.front.size() != VertCount(body))
            return;

        for (size_t i = 0; i < it->second.front.size(); ++i)
            VertPos(body, i) = it->second.front[i];
    }
}

FEATURE(PreInit, SoftBodyTick)
{
    if (!bSoftBodyTick)
        return;

    auto tick = hook::pattern("8B 41 58 85 C0 74 24 D9 05 ? ? ? ? 8B 40 78 D8 81 70 01 00 00 D8 98 30 04 00 00"); // 10A4B480
    auto update = hook::pattern("83 EC 40 53 56 8B D9 8B 4B 58 8B 01 57 8D 54 24 0C 52 FF 90 EC 00 00 00 8D 93 BC 01 00 00 8B F0 8B FA B9 10 00 00 00 8D 44 24 0C F3 A5 50 8B CA E8 ? ? ? ? 8B F0 8D BB 7C 01 00 00 B9 10 00 00 00 F3 A5 8B 4B 58 8B 51 78 D9 82 5C 07 00 00"); // 10A4EDA0
    if (tick.size() != 1 || update.size() != 1)
    {
        spdlog::error("SoftBodyTick: pattern not found, not installed");
        return;
    }

    g_tick = safetyhook::create_inline(tick.get_first(0), Tick_Hook);
    g_update = safetyhook::create_inline(update.get_first(0), Update_Hook);
    if (!g_tick || !g_update)
    {
        g_tick = {};
        g_update = {};
        spdlog::error("SoftBodyTick: hook failed to install");
        return;
    }

    // fld dword ptr [edx+75Ch] -> fld dword ptr [g_stepTime]
    auto loadDeltaTime = update.get_first<uint8_t>(0x4A);
    injector::WriteMemory<uint8_t>(loadDeltaTime + 1, 0x05, true);
    injector::WriteMemory<float*>(loadDeltaTime + 2, &g_stepTime, true);

    spdlog::info("SoftBodyTick: soft bodies step at 30 Hz, drawn interpolated");
}

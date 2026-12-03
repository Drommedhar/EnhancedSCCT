#include "stdafx.h"
#include "feature.hpp"

#include <unordered_map>

// Tweens blend from a pose cache that every pose build overwrites with its full blended output, so other
// channels get baked into the start pose once per build and the error grows with frame rate. During a tween
// the cache is held at its starting pose and the weight is the tween's total progress.
// The start pose is taken from the tween's first build, after the build has brought the cache to the current
// side (mirroring), and retaken if the side, mesh or actor changes. Other channels' tweens and alpha blends also
// read the cache as the current pose, so while any other channel tweens the stock blend is left alone.

constexpr bool bAnimTween = true;

namespace
{
    // USkeletalMeshInstance
    constexpr ptrdiff_t Inst_Channels     = 0x94;   // 0x80 each
    constexpr ptrdiff_t Inst_ChannelCount = 0x98;
    constexpr ptrdiff_t Inst_CacheRot     = 0xC8;   // FQuat per bone
    constexpr ptrdiff_t Inst_CacheRotNum  = 0xCC;
    constexpr ptrdiff_t Inst_CachePos     = 0xE0;   // FVector per bone
    constexpr ptrdiff_t Inst_CachePosNum  = 0xE4;
    constexpr ptrdiff_t Inst_Mesh         = 0x54;
    constexpr ptrdiff_t Inst_Actor        = 0x58;
    constexpr ptrdiff_t Inst_Mirrored     = 0x160;

    // Channel
    constexpr ptrdiff_t Chan_Size       = 0x80;
    constexpr ptrdiff_t Chan_Sequence   = 0x00;
    constexpr ptrdiff_t Chan_Frame      = 0x0C;     // negative while tweening, rising to 0
    constexpr ptrdiff_t Chan_TweenFrame = 0x48;     // weight = 1 - Frame / TweenFrame; stock stores the last Frame

    constexpr size_t RotSize = 16;
    constexpr size_t PosSize = 12;

    struct Tween
    {
        uintptr_t mesh     = 0;
        uintptr_t actor    = 0;
        int32_t mirrored   = 0;
        int32_t sequence   = 0;
        float   startFrame = 0.0f;
        float   lastFrame  = 0.0f;
        std::vector<uint8_t> rot;
        std::vector<uint8_t> pos;
    };

    SafetyHookInline g_buildPose{};
    std::unordered_map<uint8_t*, Tween> g_tweens;
    Tween g_output;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // The root (bone 0) is left to the stock code: the build also derives root movement from its cache entry
    void Copy(uint8_t* instance, Tween& tween, bool save)
    {
        uint8_t* rot = Field<uint8_t*>(instance, Inst_CacheRot);
        uint8_t* pos = Field<uint8_t*>(instance, Inst_CachePos);
        const size_t rotBytes = static_cast<size_t>(std::max(Field<int32_t>(instance, Inst_CacheRotNum), 0)) * RotSize;
        const size_t posBytes = static_cast<size_t>(std::max(Field<int32_t>(instance, Inst_CachePosNum), 0)) * PosSize;
        if (rot == nullptr || pos == nullptr || rotBytes <= RotSize || posBytes <= PosSize)
            return;

        if (save)
        {
            tween.rot.assign(rot, rot + rotBytes);
            tween.pos.assign(pos, pos + posBytes);
        }
        else if (tween.rot.size() == rotBytes && tween.pos.size() == posBytes)
        {
            memcpy(rot + RotSize, tween.rot.data() + RotSize, rotBytes - RotSize);
            memcpy(pos + PosSize, tween.pos.data() + PosSize, posBytes - PosSize);
        }
    }

    bool Holds(uint8_t* instance, const Tween& tween)
    {
        const uint8_t* rot = Field<uint8_t*>(instance, Inst_CacheRot);
        const uint8_t* pos = Field<uint8_t*>(instance, Inst_CachePos);
        const size_t rotBytes = static_cast<size_t>(std::max(Field<int32_t>(instance, Inst_CacheRotNum), 0)) * RotSize;
        const size_t posBytes = static_cast<size_t>(std::max(Field<int32_t>(instance, Inst_CachePosNum), 0)) * PosSize;
        if (rot == nullptr || pos == nullptr || tween.rot.size() != rotBytes || tween.pos.size() != posBytes ||
            rotBytes <= RotSize || posBytes <= PosSize)
            return false;

        return memcmp(rot + RotSize, tween.rot.data() + RotSize, rotBytes - RotSize) == 0 &&
               memcmp(pos + PosSize, tween.pos.data() + PosSize, posBytes - PosSize) == 0;
    }

    uintptr_t __fastcall BuildPose_Hook(uint8_t* instance, void*, uintptr_t a1, uintptr_t a2, uintptr_t a3,
                                        uintptr_t a4, uintptr_t a5, uintptr_t a6)
    {
        const int32_t count = Field<int32_t>(instance, Inst_ChannelCount);
        uint8_t* channel = count > 0 ? Field<uint8_t*>(instance, Inst_Channels) : nullptr;
        if (channel != nullptr)
        {
            const int32_t sequence = Field<int32_t>(channel, Chan_Sequence);
            const float frame = Field<float>(channel, Chan_Frame);
            auto it = g_tweens.find(instance);

            bool othersTweening = false;
            for (int32_t i = 1; i < count && !othersTweening; ++i)
            {
                uint8_t* other = channel + i * Chan_Size;
                othersTweening = Field<int32_t>(other, Chan_Sequence) != 0 && Field<float>(other, Chan_Frame) < 0.0f;
            }

            if (frame >= 0.0f || othersTweening)
            {
                if (it != g_tweens.end())
                {
                    // Hand the rest of the tween back to the stock incremental weight
                    if (frame < 0.0f && it->second.sequence == sequence && frame >= it->second.lastFrame)
                        Field<float>(channel, Chan_TweenFrame) = it->second.lastFrame;
                    g_tweens.erase(it);
                }
            }
            else if (it == g_tweens.end() || it->second.sequence != sequence || frame < it->second.lastFrame ||
                     it->second.mirrored != Field<int32_t>(instance, Inst_Mirrored) ||
                     it->second.mesh != Field<uintptr_t>(instance, Inst_Mesh) ||
                     it->second.actor != Field<uintptr_t>(instance, Inst_Actor))
            {
                Tween& tween = g_tweens[instance];
                tween.mesh = Field<uintptr_t>(instance, Inst_Mesh);
                tween.actor = Field<uintptr_t>(instance, Inst_Actor);
                tween.mirrored = Field<int32_t>(instance, Inst_Mirrored);
                tween.sequence = sequence;
                tween.startFrame = frame;
                tween.lastFrame = frame;

                const uintptr_t result = g_buildPose.thiscall<uintptr_t>(instance, a1, a2, a3, a4, a5, a6);
                Copy(instance, tween, true);
                return result;
            }
            else
            {
                it->second.lastFrame = frame;
                Copy(instance, g_output, true);
                Copy(instance, it->second, false);
                Field<float>(channel, Chan_TweenFrame) = it->second.startFrame;

                // A build that skips the blend leaves the held pose in the cache, and a looping tween's restart would
                // take it as its new start pose
                const uintptr_t result = g_buildPose.thiscall<uintptr_t>(instance, a1, a2, a3, a4, a5, a6);
                if (Holds(instance, it->second))
                    Copy(instance, g_output, false);
                return result;
            }
        }

        return g_buildPose.thiscall<uintptr_t>(instance, a1, a2, a3, a4, a5, a6);
    }
}

FEATURE(PreInit, AnimTween)
{
    if (!bAnimTween)
        return;

    auto buildPose = hook::pattern("81 EC E0 02 00 00 53 55 56 8B E9 8B 45 58 33 F6 3B C6 57 89 B4 24 8C 00 00 00");
    if (buildPose.size() != 1)
    {
        spdlog::error("AnimTween: pattern not found, not installed");
        return;
    }

    g_buildPose = safetyhook::create_inline(buildPose.get_first(0), BuildPose_Hook);
    if (!g_buildPose)
    {
        spdlog::error("AnimTween: hook failed to install");
        return;
    }

    spdlog::info("AnimTween: animation tweens blend from a fixed start pose");
}

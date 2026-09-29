#include "stdafx.h"
#include "feature.hpp"

// Rate-limited animated textures dropped the leftover time on each frame advance, so a 30 frames/s texture
// played at ~18 at a 30 FPS cap. Every advance now subtracts 1 / MaxFrameRate and keeps one step of backlog.

constexpr bool bTextureAnimRate = true;

namespace
{
    // Offsets from the pattern start, inside UTexture::Tick
    constexpr ptrdiff_t ResetBranch  = 0x26;   // jp -> jmp: always take the carrying branch
    constexpr ptrdiff_t CarryStep    = 0x52;   // fsub [esp+4]: 1/MinFrameRate -> [esp+8]: 1/MaxFrameRate
    constexpr ptrdiff_t CapCompare   = 0x5C;   // fcomp [esp+4] -> [esp+8]
    constexpr ptrdiff_t CapValue     = 0x67;   // mov eax,[esp+4] -> [esp+8]

    constexpr uint8_t Jmp8    = 0xEB;
    constexpr uint8_t MaxStep = 0x08;
}

FEATURE(PreInit, TextureAnimRate)
{
    if (!bTextureAnimRate)
        return;

    auto tick = hook::pattern("D9 44 24 10 D8 86 B4 00 00 00 D8 54 24 08 D9 96 B4 00 00 00 DF E0 F6 C4 05 7B 5A D8 5C 24 04 8B CE DF E0 F6 C4 05 7A 19 8B 06 FF 90 04 01 00 00 C7 86 B4 00 00 00 00 00 00 00 5E 83 C4 08 C2 04 00 8B 16 FF 92 04 01 00 00 D9 86 B4 00 00 00 D8 64 24 04 D9 96 B4 00 00 00 D8 5C 24 04 DF E0 F6 C4 41 75 13 8B 44 24 04"); // 109755C6
    if (tick.size() != 1)
    {
        spdlog::error("TextureAnimRate: pattern not found, not installed");
        return;
    }

    uint8_t* code = tick.get_first<uint8_t>();
    injector::WriteMemory<uint8_t>(code + ResetBranch, Jmp8, true);
    injector::WriteMemory<uint8_t>(code + CarryStep, MaxStep, true);
    injector::WriteMemory<uint8_t>(code + CapCompare, MaxStep, true);
    injector::WriteMemory<uint8_t>(code + CapValue, MaxStep, true);

    spdlog::info("TextureAnimRate: animated textures keep the time left over between frames");
}

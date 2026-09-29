#include "stdafx.h"
#include "feature.hpp"

#include <cmath>

// Magma menus use whole milliseconds truncated from the frame time, so above 1000 FPS every frame is 0 ms
// and the menus stop.

constexpr bool bMagmaTick = true;

namespace
{
    constexpr ptrdiff_t Stack_Seconds = 0x08;         // past the saved ESI and the return address

    SafetyHookMid g_frameMs{};

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    void FrameMs_Hook(SafetyHookContext& ctx)
    {
        static double carry = 0.0;

        const float  seconds = *reinterpret_cast<const float*>(ctx.esp + Stack_Seconds);
        const double ms      = std::max(0.0, static_cast<double>(seconds)) * 1000.0 + carry;
        const double whole   = std::floor(ms);

        carry   = ms - whole;
        ctx.eax = static_cast<uint32_t>(whole);
    }
}

FEATURE(PreInit, MagmaTick)
{
    if (!bMagmaTick)
        return;

    // SCMagmaInteraction::ProcessTick: seconds * 1000, then EAX = ftol of it at +0x0F
    auto pattern = hook::pattern("D9 44 24 08 D8 0D ? ? ? ? E8 ? ? ? ? 50 8B CE E8 ? ? ? ? 8B C8 E8 ? ? ? ? 8B 4C 24 08 8B 06 51 8B CE"); // 10A0DAE8
    if (pattern.size() != 1)
    {
        spdlog::error("MagmaTick: pattern not found, menus keep whole-millisecond ticks");
        return;
    }

    auto thousand = *pattern.get_first<uintptr_t>(6);
    if (!BytesAre(thousand, { 0x00, 0x00, 0x7A, 0x44 }))   // 1000.0f
    {
        spdlog::error("MagmaTick: unexpected bytes at {:08X}, menus keep whole-millisecond ticks", thousand);
        return;
    }

    auto frameMs = pattern.get_first(0x0F);
    g_frameMs = safetyhook::create_mid(frameMs, FrameMs_Hook);
    if (!g_frameMs)
    {
        spdlog::error("MagmaTick: hook at {:08X} failed, menus keep whole-millisecond ticks", reinterpret_cast<uintptr_t>(frameMs));
        return;
    }

    spdlog::info("MagmaTick: menus carry the sub-millisecond remainder of each frame");
}

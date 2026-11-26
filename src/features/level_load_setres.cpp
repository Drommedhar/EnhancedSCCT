#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// The first frame after a map load calls SetRes at the size the device already has, only so the present
// interval can follow the menu flag, which VSync has taken out of the choice. That rebuild shows a frame of
// whatever the new back buffer holds and makes the driver recompile its shaders. When the device and the
// window already match what it would set, only the two parts of it a new map needs are run: flushing the old
// map's resources and precaching the new one's.

constexpr bool bLevelLoadSetRes = true;

namespace
{
    // UViewport
    constexpr ptrdiff_t Viewport_RenDev    = 0x60;
    constexpr ptrdiff_t Viewport_SizeX     = 0x8C;
    constexpr ptrdiff_t Viewport_SizeY     = 0x90;
    constexpr ptrdiff_t Viewport_BlitFlags = 0x204;

    // What SetRes passes to ResizeViewport besides fullscreen: Direct3D, and NoWindowChange on a LAN game
    constexpr uint32_t Blit_Direct3D       = 0x10;
    constexpr uint32_t Blit_NoWindowChange = 0x20;

    // UD3DRenderDevice
    constexpr ptrdiff_t RenDev_SizeX         = 0x46C0;
    constexpr ptrdiff_t RenDev_SizeY         = 0x46C4;
    constexpr ptrdiff_t RenDev_Device        = 0x4D3C;
    constexpr ptrdiff_t RenDev_LoadingScreen = 0x4D4F;   // byte; SetRes draws the first loading screen while set

    constexpr size_t RenDev_Flush    = 0x78 / sizeof(void*);
    constexpr size_t RenDev_Precache = 0xD8 / sizeof(void*);

    constexpr ptrdiff_t Engine_bOnline      = 0xA4;
    constexpr ptrdiff_t Engine_bMultiplayer = 0xA8;

    SafetyHookMid g_loadSetRes{};
    uintptr_t     g_loadSetResDone = 0;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // ESI is the viewport; the menu flag has just been set and nothing is pushed for SetRes yet
    void LoadSetRes_Hook(SafetyHookContext& ctx)
    {
        auto viewport = reinterpret_cast<uint8_t*>(ctx.esi);
        auto renDev   = Field<uint8_t*>(viewport, Viewport_RenDev);
        auto engine   = static_cast<uint8_t*>(scct::GEngine);
        if (!renDev || !Field<void*>(renDev, RenDev_Device) || Field<uint8_t>(renDev, RenDev_LoadingScreen) || !engine)
            return;

        uint32_t blit = Blit_Direct3D;
        if (Field<int32_t>(engine, Engine_bMultiplayer) && !Field<int32_t>(engine, Engine_bOnline))
            blit |= Blit_NoWindowChange;
        if ((Field<uint32_t>(viewport, Viewport_BlitFlags) & (Blit_Direct3D | Blit_NoWindowChange)) != blit ||
            Field<int32_t>(viewport, Viewport_SizeX) != Field<int32_t>(renDev, RenDev_SizeX) ||
            Field<int32_t>(viewport, Viewport_SizeY) != Field<int32_t>(renDev, RenDev_SizeY))
            return;

        auto vtable = *reinterpret_cast<uintptr_t**>(renDev);
        reinterpret_cast<void(__thiscall*)(uint8_t*, uint8_t*)>(vtable[RenDev_Flush])(renDev, viewport);
        reinterpret_cast<void(__thiscall*)(uint8_t*)>(vtable[RenDev_Precache])(renDev);

        spdlog::info("LevelLoadSetRes: device kept at {}x{}, resources flushed and precached",
            Field<int32_t>(renDev, RenDev_SizeX), Field<int32_t>(renDev, RenDev_SizeY));

        // The skipped block loads the render device's vtable into EBX
        ctx.ebx = reinterpret_cast<uintptr_t>(vtable);
        ctx.eip = g_loadSetResDone;
    }
}

FEATURE(PreInit, LevelLoadSetRes)
{
    if (!bLevelLoadSetRes)
        return;

    auto pattern = hook::pattern("8B 4E 60 8B 11 50 FF 92 B8 00 00 00 8B 4E 60 8B 19 8B 16 55 8B CE FF 92 90 00 00 00 8B 8E 8C 00 00 00 50 8B 86 90 00 00 00 50 51 8B 4E 60 56 FF 53 68");
    if (pattern.size() != 1)
    {
        spdlog::error("LevelLoadSetRes: pattern not found, not installed");
        return;
    }

    g_loadSetResDone = reinterpret_cast<uintptr_t>(pattern.get_first(0x32));
    g_loadSetRes = safetyhook::create_mid(pattern.get_first(0x0C), LoadSetRes_Hook);
    spdlog::info("LevelLoadSetRes: {}", g_loadSetRes ? "a map load keeps the device when nothing about it changes" : "hook FAILED");
}

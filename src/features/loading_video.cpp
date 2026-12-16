#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "loading_video.hpp"
#include "bink_lock.hpp"
#include "game_ui.hpp"
#include "scct_globals.hpp"

#include <atomic>
#include <cmath>
#include <d3d9.h>

// The Xbox loading screen played "<map>_loading.bik" in the picture box, looping, while the PC shows a still.
// When that file exists in Data\Videos it is decoded on its own thread, as the Xbox did, and its newest frame
// is drawn over the box at every present while the loading screen is the top page. The load itself only
// presents at each load-bar step, so the picture steps until the load is done.

static Config::Value bLoadingVideos("Display", "LoadingVideos", true);

namespace
{
    // The picture box, I_MapImage in system_PC's P_LoadingScreen, in 640x480 page units. The Xbox video
    // was drawn 1:1 at (51, 140), the same box.
    constexpr float BoxLeft = 52.0f, BoxTop = 140.0f, BoxRight = 318.0f, BoxBottom = 338.0f;
    constexpr float PageW = 640.0f, PageH = 480.0f;

    constexpr ptrdiff_t Screen_Dtor    = 0;
    constexpr ptrdiff_t Screen_Visible = 3;
    constexpr ptrdiff_t Screen_Display = 5;
    constexpr ptrdiff_t RenDev_Present = 60;

    constexpr ptrdiff_t RenDev_Direct3D = 0x4D3C;
    constexpr ptrdiff_t RenDev_SizeX    = 0x46C0;
    constexpr ptrdiff_t RenDev_SizeY    = 0x46C4;

    constexpr uint32_t BinkSoundTrack = 0x00004000;
    constexpr uint32_t BinkPreloadAll = 0x00002000;   // streaming competes with the map load for the disk
    constexpr uint32_t BinkCopyAll    = 0x80000000;
    constexpr int32_t  MovieVolume    = 0x4000;
    constexpr UINT     TextureW = 512, TextureH = 256;
    constexpr uint32_t FramePitch = TextureW * 4;

    struct FStringLayout { const wchar_t* data; int32_t count; int32_t max; };

    struct Bink { uint32_t width, height, frames, frameNum; };

    using Display_t = void(__thiscall*)(void* screen, const FStringLayout* map);
    using Dtor_t    = void*(__thiscall*)(void* screen, uint8_t flags);
    using Visible_t = bool(__thiscall*)(void* screen);
    using Present_t = void(__thiscall*)(void* renDev, void* viewport, int force);

    using BinkOpen_t          = Bink*(__stdcall*)(const char* name, uint32_t flags);
    using BinkClose_t         = void(__stdcall*)(Bink* bink);
    using BinkDoFrame_t       = int(__stdcall*)(Bink* bink);
    using BinkNextFrame_t     = void(__stdcall*)(Bink* bink);
    using BinkWait_t          = int(__stdcall*)(Bink* bink);
    using BinkCopyToBuffer_t  = int(__stdcall*)(Bink* bink, void* dest, int32_t pitch, uint32_t height, uint32_t x, uint32_t y, uint32_t flags);
    using BinkSetSoundTrack_t = void(__stdcall*)(uint32_t count, uint32_t* tracks);
    using BinkSurfaceType_t   = uint32_t(__stdcall*)(IDirect3DSurface9* surface);
    using BinkSetVolume_t     = void(__stdcall*)(Bink* bink, uint32_t track, int32_t volume);
    using BinkGoto_t          = void(__stdcall*)(Bink* bink, uint32_t frame, uint32_t flags);

    Display_t g_display = nullptr;
    Dtor_t    g_dtor    = nullptr;
    Present_t g_present = nullptr;

    BinkOpen_t          g_binkOpen          = nullptr;
    BinkClose_t         g_binkClose         = nullptr;
    BinkDoFrame_t       g_binkDoFrame       = nullptr;
    BinkNextFrame_t     g_binkNextFrame     = nullptr;
    BinkWait_t          g_binkWait          = nullptr;
    BinkCopyToBuffer_t  g_binkCopyToBuffer  = nullptr;
    BinkSetSoundTrack_t g_binkSetSoundTrack = nullptr;
    BinkSurfaceType_t   g_binkSurfaceType   = nullptr;
    BinkSetVolume_t     g_binkSetVolume     = nullptr;
    BinkGoto_t          g_binkGoto          = nullptr;
    BinkOpen_t          g_gameBinkOpen      = nullptr;   // the exe's import, which every game movie opens through

    void*              g_screen   = nullptr;   // the loading screen the video belongs to
    Bink*              g_bink     = nullptr;
    IDirect3DTexture9* g_texture  = nullptr;
    bool               g_decoded  = false;     // the texture holds a frame
    bool               g_shown    = false;
    std::string        g_path;

    // Only the decode thread calls Bink between the open and Close
    HANDLE                g_decoder = nullptr;   // not a std::thread, whose destructor would abort at exit
    std::atomic<bool>     g_stop{ false };
    std::atomic<int64_t>  g_surfaceType{ -1 };   // known once the texture exists
    std::mutex            g_frameLock;
    std::vector<uint8_t>  g_frame;
    bool                  g_frameNew = false;

    DWORD WINAPI DecodeLoop(void* param)
    {
        auto bink = static_cast<Bink*>(param);

        // The first jump back to frame 1 pauses the sound briefly and later ones do not, so it is made once
        // here, muted, since each jump restarts the sound
        bool muted = GameUI::Presenting();
        {
            std::lock_guard bink_lock(BinkApiLock());
            g_binkGoto(bink, bink->frames, 0);
            g_binkGoto(bink, 1, 0);
            // Keep the native loop ready for fallback without mixing two movie tracks.
            g_binkSetVolume(bink, 0, muted ? 0 : MovieVolume);
        }

        while (!g_stop)
        {
            bool briefing = GameUI::Presenting();
            std::unique_lock bink_lock(BinkApiLock());
            if (muted != briefing)
            {
                muted = briefing;
                g_binkSetVolume(bink, 0, muted ? 0 : MovieVolume);
            }
            if (g_binkWait(bink))
            {
                bink_lock.unlock();
                Sleep(1);
                continue;
            }

            g_binkDoFrame(bink);
            if (auto type = g_surfaceType.load(); type >= 0)
            {
                std::lock_guard lock(g_frameLock);
                g_binkCopyToBuffer(bink, g_frame.data(), FramePitch, bink->height, 0, 0, static_cast<uint32_t>(type) | BinkCopyAll);
                g_frameNew = true;
            }
            g_binkNextFrame(bink);
        }
        return 0;
    }

    void Close()
    {
        if (g_decoder)
        {
            g_stop = true;
            WaitForSingleObject(g_decoder, INFINITE);
            CloseHandle(g_decoder);
            g_decoder = nullptr;
        }
        if (g_bink)
        {
            std::lock_guard bink_lock(BinkApiLock());
            g_binkClose(g_bink);
        }
        if (g_texture)
            g_texture->Release();
        g_bink     = nullptr;
        g_texture  = nullptr;
        g_screen   = nullptr;
        g_decoded  = false;
        g_shown    = false;
        g_path.clear();
    }

    std::string MapName(const FStringLayout* map)
    {
        std::string name;
        if (!map || !map->data || map->count <= 1 || !scct::IsReadable(map->data, map->count * sizeof(wchar_t)))
            return name;

        for (int32_t i = 0; i + 1 < map->count && map->data[i] && map->data[i] != L'.'; ++i)
            name += static_cast<char>(map->data[i]);
        if (auto slash = name.find_last_of("\\/"); slash != std::string::npos)
            name.erase(0, slash + 1);
        return name;
    }

    void __fastcall Display_Hook(void* screen, void*, const FStringLayout* map)
    {
        // The ASI loader's overload folder also serves this path from Enhanced\Data\Videos
        auto name = bLoadingVideos ? MapName(map) : std::string();
        auto path = name.empty() ? name : "..\\Data\\Videos\\" + name + "_loading.bik";

        // The front end's loading screen hands over to the mission menus' own for the same map
        if (!path.empty() && _stricmp(path.c_str(), g_path.c_str()) == 0)
        {
            g_display(screen, map);
            g_screen = screen;
            g_shown  = false;
            spdlog::info("LoadingVideo: {} carried over to the next loading screen", path);
            return;
        }

        Close();
        g_display(screen, map);
        if (path.empty() || GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
            return;

        g_screen = screen;
        g_path   = path;
    }

    // Opened once the page is on screen, so the sound does not start ahead of the picture
    bool Open()
    {
        // The renderer sets its own track before each of its opens, and its movies play at this volume
        uint32_t track = 0;
        {
            std::lock_guard bink_lock(BinkApiLock());
            g_binkSetSoundTrack(1, &track);
            g_bink = g_binkOpen(g_path.c_str(), BinkSoundTrack | BinkPreloadAll);
        }
        if (!g_bink || g_bink->width > TextureW || g_bink->height > TextureH)
        {
            spdlog::error("LoadingVideo: {} would not open or is larger than {}x{}", g_path, TextureW, TextureH);
            Close();
            return false;
        }
        // Silent until the decode thread has primed the loop
        {
            std::lock_guard bink_lock(BinkApiLock());
            g_binkSetVolume(g_bink, track, 0);
        }

        g_frame.assign(size_t(FramePitch) * g_bink->height, 0);
        g_frameNew = false;
        g_stop     = false;
        g_decoder  = CreateThread(nullptr, 0, DecodeLoop, g_bink, 0, nullptr);
        if (!g_decoder)
        {
            spdlog::error("LoadingVideo: decode thread not started");
            Close();
            return false;
        }
        spdlog::info("LoadingVideo: {} ({}x{}, {} frames)", g_path, g_bink->width, g_bink->height, g_bink->frames);
        return true;
    }

    // A key at the loading screen starts the mission's intro movie while the page is still on top
    Bink* __stdcall GameBinkOpen_Hook(const char* name, uint32_t flags)
    {
        if (!g_path.empty())
        {
            spdlog::info("LoadingVideo: closed for {}", name ? name : "a movie");
            Close();
        }
        std::lock_guard bink_lock(BinkApiLock());
        return g_gameBinkOpen(name, flags);
    }

    // The video outlives its screen until the next present, in case the next screen displays the same map
    void* __fastcall Dtor_Hook(void* screen, void*, uint8_t flags)
    {
        if (screen == g_screen)
            g_screen = nullptr;
        return g_dtor(screen, flags);
    }

    bool Decode(IDirect3DDevice9* device)
    {
        if (g_texture)
        {
            IDirect3DDevice9* owner = nullptr;
            g_texture->GetDevice(&owner);
            if (owner)
                owner->Release();
            if (owner != device)
            {
                g_texture->Release();
                g_texture = nullptr;
                g_decoded = false;
            }
        }

        if (!g_texture &&
            FAILED(device->CreateTexture(TextureW, TextureH, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &g_texture, nullptr)))
        {
            g_texture = nullptr;
            return false;
        }

        IDirect3DSurface9* surface = nullptr;
        if (FAILED(g_texture->GetSurfaceLevel(0, &surface)))
            return g_decoded;

        if (g_surfaceType < 0)
            g_surfaceType = g_binkSurfaceType(surface);

        D3DLOCKED_RECT locked{};
        std::lock_guard lock(g_frameLock);
        if (g_frameNew && SUCCEEDED(surface->LockRect(&locked, nullptr, 0)))
        {
            for (uint32_t y = 0; y < g_bink->height; ++y)
                memcpy(static_cast<uint8_t*>(locked.pBits) + y * locked.Pitch, &g_frame[size_t(y) * FramePitch], g_bink->width * 4);
            surface->UnlockRect();
            g_frameNew = false;
            g_decoded  = true;
        }
        surface->Release();
        return g_decoded;
    }

    // The page is kept 4:3 and centered on a wider screen, and stretched to fill a narrower one.

    // The size corresponds to the device's screen, as in co-op, the viewport's SizeX/SizeY switch to the 
    // partner's screen while their player is being processed.
    bool BoxRect(uint8_t* renDev, float& x0, float& y0, float& x1, float& y1)
    {
        auto viewW = static_cast<float>(*reinterpret_cast<int32_t*>(renDev + RenDev_SizeX));
        auto viewH = static_cast<float>(*reinterpret_cast<int32_t*>(renDev + RenDev_SizeY));
        if (viewW <= 0 || viewH <= 0)
            return false;

        float scaleX = viewW / PageW, scaleY = viewH / PageH, left = 0.0f;
        if (viewW * PageH > viewH * PageW)
        {
            scaleX = scaleY;
            left   = (viewW - PageW * scaleY) * 0.5f;
        }

        x0 = left + BoxLeft * scaleX;
        x1 = left + BoxRight * scaleX;
        y0 = BoxTop * scaleY;
        y1 = BoxBottom * scaleY;
        return true;
    }

    // Until the video has a frame, as the Xbox box stays empty until its video draws: its page has no picture there
    void DrawBlack(IDirect3DDevice9* device, uint8_t* renDev)
    {
        float x0, y0, x1, y1;
        IDirect3DSurface9* backBuffer = nullptr;
        if (!BoxRect(renDev, x0, y0, x1, y1) || device->TestCooperativeLevel() != D3D_OK ||
            FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
            return;

        IDirect3DSurface9* savedRT = nullptr;
        D3DVIEWPORT9 savedViewport{};
        device->GetRenderTarget(0, &savedRT);
        device->GetViewport(&savedViewport);
        device->SetRenderTarget(0, backBuffer);

        const D3DRECT box = { std::lround(x0), std::lround(y0), std::lround(x1), std::lround(y1) };
        device->Clear(1, &box, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);

        device->SetRenderTarget(0, savedRT ? savedRT : backBuffer);
        device->SetViewport(&savedViewport);
        if (savedRT)
            savedRT->Release();
        backBuffer->Release();
    }

    void Draw(IDirect3DDevice9* device, uint8_t* renDev)
    {
        float x0, y0, x1, y1;
        if (!BoxRect(renDev, x0, y0, x1, y1) || device->TestCooperativeLevel() != D3D_OK)
            return;
        if (!Decode(device))
        {
            DrawBlack(device, renDev);
            return;
        }

        x0 -= 0.5f, y0 -= 0.5f, x1 -= 0.5f, y1 -= 0.5f;
        const float u1 = static_cast<float>(g_bink->width) / TextureW, v1 = static_cast<float>(g_bink->height) / TextureH;

        struct Vertex { float x, y, z, rhw, u, v; };
        const Vertex quad[4] =
        {
            { x0, y0, 0.0f, 1.0f, 0.0f, 0.0f },
            { x1, y0, 0.0f, 1.0f, u1,   0.0f },
            { x0, y1, 0.0f, 1.0f, 0.0f, v1   },
            { x1, y1, 0.0f, 1.0f, u1,   v1   },
        };

        IDirect3DSurface9* backBuffer = nullptr;
        IDirect3DSurface9* savedRT    = nullptr;
        IDirect3DStateBlock9* saved   = nullptr;
        if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) ||
            FAILED(device->CreateStateBlock(D3DSBT_ALL, &saved)))
        {
            if (backBuffer)
                backBuffer->Release();
            return;
        }
        device->GetRenderTarget(0, &savedRT);
        device->SetRenderTarget(0, backBuffer);

        device->SetVertexShader(nullptr);
        device->SetPixelShader(nullptr);
        device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
        device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
        device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
        device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
        device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
        device->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
        device->SetRenderState(D3DRS_FOGENABLE, FALSE);
        device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0000000F);
        device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
        device->SetTexture(0, g_texture);
        device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
        device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
        device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
        device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        device->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
        device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        device->SetSamplerState(0, D3DSAMP_SRGBTEXTURE, FALSE);

        // Present runs after the game's EndScene
        device->BeginScene();
        device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
        device->EndScene();

        // Render target first, since setting it resets the viewport the block then restores
        device->SetRenderTarget(0, savedRT ? savedRT : backBuffer);
        saved->Apply();
        saved->Release();
        if (savedRT)
            savedRT->Release();
        backBuffer->Release();
    }

    void __fastcall Present_Hook(uint8_t* renDev, void*, uint8_t* viewport, int force)
    {
        if (!g_path.empty() && viewport)
        {
            auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(g_screen));
            if (vtable && reinterpret_cast<Visible_t>(vtable[Screen_Visible])(g_screen))
            {
                if (g_bink || Open())
                {
                    if (auto device = *reinterpret_cast<IDirect3DDevice9**>(renDev + RenDev_Direct3D))
                        Draw(device, renDev);
                    g_shown = true;
                }
            }
            else if (g_shown || !g_screen)
            {
                Close();
            }
        }

        g_present(renDev, viewport, force);
    }

    template <typename T>
    bool Export(HMODULE module, const char* name, T& function)
    {
        function = reinterpret_cast<T>(GetProcAddress(module, name));
        return function != nullptr;
    }
}

bool LoadingVideos_Enabled()
{
    return bLoadingVideos;
}

void LoadingVideos_Set(bool enabled)
{
    bLoadingVideos.value = enabled ? 1.0f : 0.0f;
    Config::Write(bLoadingVideos);
    spdlog::info("LoadingVideo: {} from the next loading screen", enabled ? "on" : "off");
}

FEATURE(PreInit, LoadingVideo)
{
    auto bink = GetModuleHandleW(L"binkw32.dll");
    if (!bink ||
        !Export(bink, "_BinkOpen@8", g_binkOpen) || !Export(bink, "_BinkClose@4", g_binkClose) ||
        !Export(bink, "_BinkDoFrame@4", g_binkDoFrame) || !Export(bink, "_BinkNextFrame@4", g_binkNextFrame) ||
        !Export(bink, "_BinkWait@4", g_binkWait) || !Export(bink, "_BinkCopyToBuffer@28", g_binkCopyToBuffer) ||
        !Export(bink, "_BinkSetSoundTrack@8", g_binkSetSoundTrack) || !Export(bink, "_BinkDX9SurfaceType@4", g_binkSurfaceType) ||
        !Export(bink, "_BinkSetVolume@12", g_binkSetVolume) || !Export(bink, "_BinkGoto@12", g_binkGoto))
    {
        spdlog::error("LoadingVideo: binkw32.dll exports not found, not installed");
        return;
    }

    auto screenCtor = hook::pattern("C7 06 ? ? ? ? C7 07 ? ? ? ? C7 46 10 ? ? ? ? 89 5E 50 89 5E 54 89 5E 58");
    auto renDevCtor = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 86 EC 40 00 00 01 00 00 00");
    if (screenCtor.size() != 1 || renDevCtor.size() != 1)
    {
        spdlog::error("LoadingVideo: pattern not found, not installed");
        return;
    }

    auto screenVTable = *screenCtor.get_first<uintptr_t*>(2);
    auto renDevVTable = *renDevCtor.get_first<uintptr_t*>(2);
    auto display = screenVTable[Screen_Display];
    auto dtor    = screenVTable[Screen_Dtor];
    auto present = renDevVTable[RenDev_Present];
    auto bytesAre = [](uintptr_t at, std::initializer_list<uint8_t> expected)
        { return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at)); };

    // The renderer's Present may already carry another feature's inline hook, so only its slot is checked
    if (!bytesAre(display, { 0x8B, 0x44, 0x24, 0x04, 0x83, 0xEC, 0x5C }) || !bytesAre(dtor, { 0x56, 0x8B, 0xF1, 0xE8 }) ||
        !scct::IsExeCode(present))
    {
        spdlog::error("LoadingVideo: unexpected loading screen or renderer slots {:08X} / {:08X} / {:08X}, not installed",
            display, dtor, present);
        return;
    }

    auto exe = GetModuleHandleW(nullptr);
    g_gameBinkOpen = reinterpret_cast<BinkOpen_t>(Memory::ReadIAT(exe, "binkw32.dll", "_BinkOpen@8"));
    if (!g_gameBinkOpen || !Memory::WriteIAT(exe, "binkw32.dll", "_BinkOpen@8", reinterpret_cast<void*>(&GameBinkOpen_Hook)))
    {
        spdlog::error("LoadingVideo: the exe's BinkOpen import not hooked, not installed");
        return;
    }

    g_display = reinterpret_cast<Display_t>(display);
    g_dtor    = reinterpret_cast<Dtor_t>(dtor);
    g_present = reinterpret_cast<Present_t>(present);
    injector::WriteMemory<uintptr_t>(&screenVTable[Screen_Display], reinterpret_cast<uintptr_t>(&Display_Hook), true);
    injector::WriteMemory<uintptr_t>(&screenVTable[Screen_Dtor], reinterpret_cast<uintptr_t>(&Dtor_Hook), true);
    injector::WriteMemory<uintptr_t>(&renDevVTable[RenDev_Present], reinterpret_cast<uintptr_t>(&Present_Hook), true);    spdlog::info("LoadingVideo: installed, {}", bLoadingVideos ? "on" : "off");
}

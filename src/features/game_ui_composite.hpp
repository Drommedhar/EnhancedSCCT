#pragma once
#include <cstdint>
#include <string>

struct IDirect3DDevice9;
struct IDirect3DSurface9;

namespace GameUI
{
    // Exclusive fullscreen, where no presenter window can cover the game: asks the presenter for frames at the back
    // buffer's size and, when `draw` is set, blends its latest frame for `surface` over the back buffer.
    bool PresenterFrame(IDirect3DDevice9* device, IDirect3DSurface9* back, const std::wstring& mapping,
        uint32_t surface, bool draw);
    // Device reset: the frame texture lives in the default pool.
    void ReleasePresenterFrame();
}

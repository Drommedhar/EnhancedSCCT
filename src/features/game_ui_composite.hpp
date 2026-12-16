#pragma once
#include <cstdint>
#include <string>

#include <windows.h>

namespace ee::gameui { class Producer; }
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
    // A load the presenter shows in exclusive fullscreen: none of the game's loading screen remains under the
    // presenter's briefing frame, and the keyboard and mouse the game keeps go to the presenter instead of the game.
    void LoadFrame(ee::gameui::Producer& game, IDirect3DDevice9* device);
    bool LoadInput(ee::gameui::Producer& game, HWND window, UINT message, WPARAM wParam, LPARAM lParam);
}

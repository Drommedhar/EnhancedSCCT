#pragma once

struct IDirect3DDevice9;
struct IDirect3DTexture9;
struct IDirect3DSurface9;

namespace GameUI
{
    int WorldColor(bool brightness);
    bool SetWorldColor(bool brightness, int value);
    bool DrawWorldColor(IDirect3DDevice9*, IDirect3DTexture9*, IDirect3DSurface9*);
    void ReleaseWorldColor();
}

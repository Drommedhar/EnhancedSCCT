#pragma once

struct ID3D12Device5;
struct ID3D12CommandQueue;
struct IDirect3DDevice9;

namespace pt::Device
{
    // Installs the Direct3DCreate9 hook. With `useDx12` the game's D3D9 device is created through D3D9On12 on our
    // D3D12 device, if the GPU supports DXR 1.1; otherwise the game gets the native D3D9 runtime.
    void Install(bool useDx12);

    // True when the game's device runs on our D3D12 device
    bool Active();
    bool Supported();

    ID3D12Device5*      D3D12();
    ID3D12CommandQueue* Queue();
}

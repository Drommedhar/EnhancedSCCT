#pragma once

#include <d3d9.h>
#include <cstdint>
#include <vector>

// Surface data rendered by SCCT's own shaders for the path tracer. During the main view's opaque pass some draws the
// game issues are repeated into offscreen targets that match the scene colour surface and share its depth buffer:
//   albedo      the lit world draws, with the shader's lights, specular and fog off and its ambient term forced to
//               white: exactly what the game samples for the surface (UV transforms, texgen, parallax, vertex colour,
//               decals) without lighting. Read as the primary hit's albedo.
//   reflection  the environment cubemap passes with a white cubemap and no Fresnel or fog: the per-pixel strength
//               and tint of the reflection the game adds. Read as the primary hit's reflectivity.
//   effects     additive and alpha-blended effects drawn among the opaque objects (light cones, halos, glow cards),
//               with the game's blending. rgb is what they add, alpha what remains of the surface below. Drawn over
//               the traced image, which replaces everything the opaque pass wrote.
//   normal      the lit world draws with a pixel shader of ours (tools/pathtracing/raster_surface.hlsl) fed the game's
//   specular    vertex shader, textures and constants: the world-space shading normal the game lights with, and its
//               specular mask and exponent. Read as the primary hit's normal and specular.
//   vertex      the same draws' interpolated vertex normal in world space: the frame the game's lights halve the
//   normal      light and view vectors in (pt_shared.hlsli GameSpecularVector)
//   receiver    which object each lit world pixel belongs to (an id in rgb, see ReceiverId), so that the path tracer
//               lights it with the lights the game lit that object with (SCCT keeps a light list per object) and
//               with the colours the game gave them for it
//   unlit       opaque surfaces drawn by other shaders, which take none of the game's lights (lamp glass, signs):
//               their final colour, alpha 0 where drawn. Shown as is where no world pass drew over them later, which
//               the albedo layer's alpha records.
namespace pt::Raster
{
    // A draw the game just issued, with the engine's render states for it
    struct Draw
    {
        bool              indexed = false;
        D3DPRIMITIVETYPE  primitive = D3DPT_TRIANGLELIST;
        INT               baseVertex = 0;
        UINT              minIndex = 0;
        UINT              numVertices = 0;
        UINT              start = 0;   // first index, or first vertex when not indexed
        UINT              count = 0;   // primitives
        DWORD             colourWrite = 0;
        bool              alphaBlend = false;
        DWORD             srcBlend = D3DBLEND_ONE;
        DWORD             destBlend = D3DBLEND_ZERO;
        bool              alphaTest = false;   // the alpha test discards pixels
        bool              depthWrite = false;
        uint64_t          geometryKey = 0;     // the same mesh, range and transform in every pass of an object
        float             localToWorld[4][4]{};   // the engine's object transform (row vectors)
    };

    // A light the game lit an object with: its position in world space and the constants of the pass: colours (rgb,
    // and w the pixel shader's bias: c6 + 2k diffuse, c7 + 2k specular, specular 0 when off) and for a projected spot
    // the world-space plane whose distance indexes its falloff ramp (VS c106 + 5k); for an omni ramp[0] is 1 + its
    // channel in the omni falloff layer, 0 where that has none of it
    struct ReceiverLight
    {
        uint32_t receiver;   // the object's id in the receiver layer
        float    position[3];
        float    diffuse[4];
        float    specular[4];
        float    ramp[4];
    };

    // The receiver layer's encoding: r, g the id's low and high byte, b a check byte, all / 255. Cleared to 0, which
    // fails the check; so do the blends of different ids a multisample resolve makes at most edges.
    constexpr uint32_t MaxReceivers = 4096;
    constexpr uint32_t ReceiverCheck(uint32_t id) { return (id * 151u + 89u) & 255u; }

    // Single-sampled textures of the finished targets; null when the layer has nothing this frame
    struct Layers
    {
        IDirect3DTexture9* albedo = nullptr;
        IDirect3DTexture9* reflection = nullptr;   // present whenever albedo is
        IDirect3DTexture9* effects = nullptr;
        IDirect3DTexture9* unlit = nullptr;
        IDirect3DTexture9* normal = nullptr;     // present whenever albedo is
        IDirect3DTexture9* specular = nullptr;
        IDirect3DTexture9* vertexNormal = nullptr;   // present whenever normal is
        IDirect3DTexture9* ambient = nullptr;    // the ambient term the game multiplies the surface colour by
        IDirect3DTexture9* receiver = nullptr;   // present whenever albedo is
        IDirect3DTexture9* omniFalloff = nullptr;   // present whenever albedo is
        IDirect3DTexture9* gameSpecular = nullptr;   // specular the game adds unshadowed (characters' vertex lights)
        const std::vector<ReceiverLight>* receiverLights = nullptr;
    };

    bool Enabled();
    // One of SCCT's lit SM3 world shaders, which also project spot light textures (b4..b6, s5..s7)
    bool LitWorldShader(IDirect3DPixelShader9* ps);
    // One of its environment cubemap passes (see pt_raster.cpp), which glass is drawn with too
    bool EnvironmentShader(IDirect3DPixelShader9* ps);
    // Starts a frame: (re)creates the targets to match the scene colour target and clears them
    void BeginFrame(IDirect3DDevice9* device, IDirect3DSurface9* sceneTarget);
    // Repeats the draw the game just issued into the layer it belongs to, if any
    void OnDraw(IDirect3DDevice9* device, const Draw& draw);
    Layers Resolve(IDirect3DDevice9* device);
    void Release();
}

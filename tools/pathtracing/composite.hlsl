// Composite: combines the FSR/DLSS-reconstructed path tracing output with SCCT's scene colour target.
// - Hybrid mode (default): preserves 100% of SCCT's original SM3 surface shading (normal maps, heightmap
//   parallax, rain ripples, stencil shadows, exact authored lighting) at native display resolution, applying
//   FSR-RR denoised RTAO contact shadows and blending in real-time multi-bounce RT GI & specular reflections.
// - Full PT mode: writes the full path-traced HDR image with distance fog & vision-mode support.

#define RS "RootConstants(num32BitConstants=20, b0), " \
    "DescriptorTable(UAV(u0, numDescriptors=1, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "DescriptorTable(UAV(u1, numDescriptors=1, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "DescriptorTable(UAV(u2, numDescriptors=1, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "DescriptorTable(SRV(t0, numDescriptors=1, flags=DESCRIPTORS_VOLATILE)), "     "DescriptorTable(SRV(t1, numDescriptors=4, flags=DESCRIPTORS_VOLATILE)), " \
    "DescriptorTable(UAV(u3, numDescriptors=4, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE))"

cbuffer Params : register(b0)
{
    int2   origin;          // 0..1: top-left of main view in target
    uint2  displaySize;     // 2..3: main view size (OutputHdr size)
    float4 depthProjection; // 4..7: projection Z coefficients
    uint2  renderSize;      // 8..9: LinearDepth / SpecularAlbedo size
    uint   visionResponse;  // 10: 0 normal, 1 thermal/EMF sensor, 2 night vision
    uint   transferMode;    // 11: bits 0..7 = 0 raw, 1 SCCT gamma-HDR, 2 ACES+sRGB; bit 8 (0x100) = Hybrid mode;
                            //     bit 9 (0x200) = add the raster effects layer, bit 10 (0x400) = show unlit surfaces
    float3 fogColor;        // 12..14: the game's fog colour, in its gamma space
    uint   fogOn;           // 15: blend the fog (fogTex)
    float4 fogPad;
};

RWTexture2D<float4> image         : register(u0); // Tex_OutputHdr (displaySize)
RWTexture2D<float>  viewDepth     : register(u1); // Tex_LinearDepth (renderSize)
RWTexture2D<float4> specAlbedoTex : register(u2); // Tex_SpecularAlbedo (renderSize): rgb=BRDF, a=metallic
Texture2D<float4>   sceneColor    : register(t0); // Native SCCT SM3 SceneColor copy (displaySize)
// What SCCT drew in its opaque pass (pt_raster.cpp), target size and encoding. albedo.a > 0 where a world shader drew
// the visible surface; unlit.rgb is the final colour of surfaces other shaders drew, unlit.a 0 where they did;
// effects.rgb is added, effects.a the share of the surface below that remains. t2 (the reflection layer) is unused here.
Texture2D<float4>   rasterAlbedo  : register(t1);
Texture2D<float4>   effects       : register(t3);
Texture2D<float4>   unlit         : register(t4);
// pt_fog.hlsl (renderSize): rgb the light the fog scatters towards the camera (linear), a the game's fog factor
RWTexture2D<float4> fogTex        : register(u3);
// pt_sky.hlsl ViewCS (half renderSize): the physical sky in the game's gamma space, a = 1 where it stands (u4, u5 the fog's
// histories)
RWTexture2D<float4> skyView       : register(u6);

// glassInFront: traced glass or water covers the pixel; the game drew what is behind it (often the sky) and the traced
// colour already holds it under the glass, so the game's colour must not replace it.
float4 WithRaster(float4 colour, float2 position, bool glassInFront = false)
{
    const int3 texel = int3(int2(position), 0);
    if ((transferMode & 0x400u) != 0u && !glassInFront && rasterAlbedo.Load(texel).a <= 1.0 / 255.0)
    {
        const float4 u = unlit.Load(texel);
        if (u.a < 0.5)
            colour.rgb = u.rgb;
    }
    if ((transferMode & 0x200u) != 0u)
    {
        const float4 fx = effects.Load(texel);
        colour.rgb = colour.rgb * saturate(fx.a) + max(fx.rgb, 0.0);
    }
    return colour;
}

float3 LinearToSrgb(float3 c)
{
    c = max(c, 0.0);
    return select(c <= 0.0031308, 12.92 * c, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

float3 ScctHdrToLinear(float3 s)
{
    s = max(s, 0.0);
    const float3 lo = select(s <= 0.04045, s / 12.92, pow(max((s + 0.055) / 1.055, 0.0), 2.4));
    // Smoothly preserve HDR bloom highlights > 1.0 without blowing up pow()
    return select(s <= 1.0, lo, 1.0 + (s - 1.0) * 1.8);
}

// Soft highlight shoulder for SCCT's A16B16G16R16F HDR pipeline:
// SCCT's native SM3 renderer writes gamma-encoded colors into A16B16G16R16F (values > 1.0 trigger HDR bloom).
float3 LinearToScctHdr(float3 c)
{
    c = max(c, 0.0);
    const float3 shoulder = select(c <= 1.0, c, 1.0 + 1.6 * (c - 1.0) / (1.0 + 0.55 * (c - 1.0)));
    return select(shoulder <= 0.0031308, 12.92 * shoulder, 1.055 * pow(shoulder, 1.0 / 2.4) - 0.055);
}

// The exact inverse of LinearToScctHdr (pt_shared.hlsli GameToLinear)
float3 ScctHdrToLinearExact(float3 g)
{
    g = max(g, 0.0);
    const float3 s = select(g <= 0.04045, g / 12.92, pow((g + 0.055) / 1.055, 2.4));
    const float3 y = min(s - 1.0, 2.8);
    return select(s <= 1.0, s, 1.0 + y / max(1.6 - 0.55 * y, 1e-3));
}

// The fog's light around a render pixel: a depth-aware blur over 5x5 render pixels (9 taps), the noise of its few rays a
// pixel smoothed where the surfaces behind are alike
float3 FogLight(int2 rp)
{
    const float z = viewDepth[rp];
    float3 sum = 0.0;
    float weights = 0.0;
    [unroll]
    for (int dy = -1; dy <= 1; ++dy)
    {
        [unroll]
        for (int dx = -1; dx <= 1; ++dx)
        {
            const int2 sp = clamp(rp + int2(dx, dy) * 2, int2(0, 0), int2(renderSize) - 1);
            const float sz = viewDepth[sp];
            const float near = z > 0.0 ? saturate(1.0 - abs(sz - z) / (0.05 * z + 4.0)) : (sz <= 0.0 ? 1.0 : 0.0);
            const float w = near * (dx == 0 && dy == 0 ? 1.0 : (dx == 0 || dy == 0 ? 0.6 : 0.36));
            sum += max(fogTex[sp].rgb, 0.0) * w;
            weights += w;
        }
    }
    return weights > 0.0 ? sum / weights : max(fogTex[rp].rgb, 0.0);
}

// The physical sky at a display pixel (transferMode 0x1000): a tent over the half-size texels around it (four bilinear
// taps half a texel apart), which also smooths the dither of the clouds' march; a = 0 where none stands (the game's sky stays)
float4 PhysicalSky(float2 uv)
{
    const int2 size = int2((renderSize + 1u) / 2u);
    float4 sum = 0.0;
    [unroll]
    for (int t = 0; t < 4; ++t)
    {
        const float2 at = uv * float2(size) - 0.5 + float2(t & 1, t >> 1) - 0.5;
        const int2 i = int2(floor(at));
        const float2 f = frac(at);
        [unroll]
        for (int k = 0; k < 4; ++k)
        {
            const int2 o = int2(k & 1, k >> 1);
            const int2 sp = clamp(i + o, int2(0, 0), size - 1);
            const float4 s = skyView[sp];
            const float w = (o.x ? f.x : 1.0 - f.x) * (o.y ? f.y : 1.0 - f.y) * (s.a > 0.5 ? 1.0 : 0.0);
            sum += float4(s.rgb, 1.0) * w;
        }
    }
    return sum.a > 1e-4 ? float4(sum.rgb / sum.a, 1.0) : 0.0;
}

// The game's sky as the target holds it, or the physical sky in that encoding
float3 SkyColour(float2 position, float2 uv)
{
    const float3 game = sceneColor.Load(int3(int2(position), 0)).rgb;
    if ((transferMode & 0x1000u) == 0u)
        return game;
    const float4 physical = PhysicalSky(uv);
    if (physical.a <= 0.0)
        return game;
    const uint skyTransfer = transferMode & 0xFFu;
    const float3 linearSky = ScctHdrToLinearExact(physical.rgb);
    return skyTransfer == 1 ? physical.rgb : skyTransfer == 2 ? LinearToSrgb(saturate(linearSky)) : linearSky;
}

float3 AcesFilmic(float3 x)
{
    x = max(x, 0.0);
    return saturate((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14));
}

[RootSignature(RS)]
float4 VSMain(uint id : SV_VertexID) : SV_Position
{
    const float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
}

[RootSignature(RS)]
float4 PSMain(float4 position : SV_Position, out float depth : SV_Depth) : SV_Target
{
    const int2 p = clamp(int2(position.xy) - origin, int2(0, 0), int2(displaySize) - 1);
    const float2 uv = (float2(p) + 0.5) / float2(displaySize);
    const int2 rp = clamp(int2(uv * float2(renderSize)), int2(0, 0), int2(renderSize) - 1);

    const float linearZ = viewDepth[rp];
    // Use closest traced surface in the 3x3 render-res neighborhood so jittered upscaled silhouettes
    // never fail the display-res raster depth test and flicker black, while untraced render-target screens pass through.
    float minZ = linearZ > 0.0 ? linearZ : 1e30;
    [unroll]
    for (int dy = -1; dy <= 1; ++dy)
    {
        [unroll]
        for (int dx = -1; dx <= 1; ++dx)
        {
            const int2 sp = clamp(rp + int2(dx, dy), int2(0, 0), int2(renderSize) - 1);
            const float sz = viewDepth[sp];
            if (sz > 0.0)
                minZ = min(minZ, sz);
        }
    }
    const float z = minZ < 1e29 ? max(minZ * 0.985 - 2.0, 1e-4) : 1e6;
    depth = saturate((z * depthProjection.x + depthProjection.y) / (z * depthProjection.z + depthProjection.w));

    float4 traced = image[p];
    if (traced.a <= 0.01)
    {
        // The sky: in the pass after the game's sky zone, the physical sky in place of it (pt_sky.hlsl), and the light the
        // fog scatters in front of it (pt_fog.hlsl)
        const bool physicalSky = (transferMode & 0x1800u) == 0x1800u;
        if ((transferMode & 0x800u) != 0u && (fogOn != 0u || physicalSky))
        {
            const float3 add = fogOn != 0u ? FogLight(rp) : 0.0;
            if (any(add > 1e-6) || physicalSky)
            {
                const float3 sky = ScctHdrToLinearExact(SkyColour(position.xy, uv));
                const uint skyTransfer = transferMode & 0xFFu;
                const float3 rgb = skyTransfer == 1 ? LinearToScctHdr(sky + add)
                                 : skyTransfer == 2 ? LinearToSrgb(saturate(sky) + add) : sky + add;
                return float4(rgb, 1.0);
            }
        }
        return float4(0, 0, 0, 0);
    }
    // FinalizeAlphaCS: 2 where traced glass is in front, 3 + the share it lets through where it stands before the sky
    const bool glassInFront = traced.a > 1.5;
    const bool overSky = traced.a > 2.5;
    const float skyShare = saturate(traced.a - 3.0);
    traced.a = min(traced.a, 1.0);
    // The pass after the game's sky zone: only glass before the sky, over that sky (sceneColor: the target as drawn)
    if ((transferMode & 0x800u) != 0u)
    {
        if (!overSky)
            discard;
        const uint glassTransfer = transferMode & 0xFFu;
        const float3 overlay = glassTransfer == 1 ? LinearToScctHdr(traced.rgb)
                             : glassTransfer == 2 ? LinearToSrgb(AcesFilmic(traced.rgb)) : traced.rgb;
        const float3 sky = SkyColour(position.xy, uv);
        return float4(overlay + sky * skyShare, 1.0);
    }

    const bool hybridMode = (transferMode & 0x100u) != 0u;
    const uint baseTransfer = transferMode & 0xFFu;

    if (hybridMode)
    {
        // Full native-resolution SCCT SM3 shaded pixel (exact normal maps, heightmap parallax, rain, stencil shadows)
        const int2 tp = int2(position.xy);
        const float3 origHdr = sceneColor.Load(int3(tp, 0)).rgb;
        const float3 origLinear = (baseTransfer == 1) ? ScctHdrToLinear(origHdr) : ScctHdrToLinear(saturate(origHdr));

        // FSR-RR denoised RTAO contact occlusion packed in traced.a [0.62..1.0]
        const float rtao = saturate(traced.a);
        float3 base = origLinear * rtao;

        // On cubemap / mirror / chrome / wet reflective surfaces, dial back SCCT's baked cubemap & flat sheen
        // so our real-time multi-bounce ray-traced reflections replace them cleanly without double-brightening.
        const float4 specInfo = specAlbedoTex[rp];
        const float specLuma = dot(specInfo.rgb, float3(0.2126, 0.7152, 0.0722));
        const float metallic = saturate(specInfo.a);
        const float reflReplace = saturate(metallic * 0.72 + saturate((specLuma - 0.05) * 1.45) * 0.48);
        base *= (1.0 - reflReplace * 0.75);

        // Add FSR-RR + FSR 4 / DLSS-RR reconstructed Path-Traced Indirect GI + Multi-Bounce Specular Reflections
        float3 finalLinear = max(base + traced.rgb, 0.0);

        float3 outRgb = finalLinear;
        if (baseTransfer == 1)
            outRgb = LinearToScctHdr(finalLinear);
        else if (baseTransfer == 2)
            outRgb = LinearToSrgb(AcesFilmic(finalLinear));
        return float4(outRgb, 1.0);
    }

    // The game's fog as its world shaders blend it, in its gamma space, then the light the fog scatters (pt_fog.hlsl)
    if (fogOn != 0u)
    {
        const float4 fog = fogTex[rp];
        if (baseTransfer == 1)
            traced.rgb = ScctHdrToLinearExact(lerp(LinearToScctHdr(traced.rgb), fogColor, fog.a));
        else
            traced.rgb = lerp(traced.rgb, ScctHdrToLinearExact(fogColor), fog.a);
        traced.rgb += FogLight(rp);
    }

    if (visionResponse == 1)
    {
        // Thermal / EMF: preserve SCCT's native heat/electrical signature with subtle RT lighting modulation
        const float lum = dot(traced.rgb, float3(0.2126, 0.7152, 0.0722));
        const float gain = 1.0 - traced.a * 0.22 * (1.0 - saturate(lum));
        return float4(gain.xxx, 1.0);
    }

    if (visionResponse == 2)
    {
        // Night vision: SCCT amplifies scene luminance into green phosphor + bloom
        const float3 nv = LinearToSrgb(traced.rgb / (1.0 + dot(traced.rgb, float3(0.2126, 0.7152, 0.0722))));
        return WithRaster(float4(nv, traced.a), position.xy, glassInFront);
    }

    if (baseTransfer == 1)
        traced.rgb = LinearToScctHdr(traced.rgb);
    else if (baseTransfer == 2)
        traced.rgb = LinearToSrgb(AcesFilmic(traced.rgb));

    return WithRaster(traced, position.xy, glassInFront);
}

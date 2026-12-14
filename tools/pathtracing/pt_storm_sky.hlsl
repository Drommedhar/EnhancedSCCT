#include "pt_shared.hlsli"

#define STORM_SKY_RS PT_RS_BASE ", DescriptorTable(UAV(u0, space=5, numDescriptors=6, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), SRV(t0, space=5), SRV(t1, space=5)"

RWTexture2D<float4> stormSkyView : register(u3, space5);

[RootSignature(STORM_SKY_RS)]
[numthreads(8, 8, 1)]
void StormMapCS(uint3 id : SV_DispatchThreadID)
{
    if ((frameIndex & 3u) != 0u && stormFlash <= 0.001)
        return;
    if (id.x >= SKY_MAP_W || id.y >= SKY_MAP_H)
        return;
    const float3 dir = SkyMapDirection((float2(id.xy) + 0.5) / float2(SKY_MAP_W, SKY_MAP_H));
    const float3 radiance = StormSkyRadiance(dir, 8u, 2.0 * PI / float(SKY_MAP_W));
    pickOut.Store4(SKY_MAP + (id.y * SKY_MAP_W + id.x) * 16u, asuint(float4(radiance, 1.0)));
}

[RootSignature(STORM_SKY_RS)]
[numthreads(8, 8, 1)]
void StormViewCS(uint3 id : SV_DispatchThreadID)
{
    const uint2 halfSize = (renderSize + 1u) / 2u;
    const uint2 first = id.xy * 2u;
    if (any(first >= halfSize))
        return;

    bool open = false;
    [unroll]
    for (uint k = 0u; k < 4u; ++k)
    {
        const uint2 halfPixel = min(first + uint2(k & 1u, k >> 1u), halfSize - 1u);
        const uint2 pixel = min(halfPixel * 2u, renderSize - 1u);
        open = open || screen[S_LINEAR_DEPTH][pixel].x <= 0.0 || screen[S_EMISSIVE][pixel].a > 2.5;
    }
    if (!open)
    {
        stormSkyView[first] = 0.0;
        if (first.x + 1u < halfSize.x) stormSkyView[first + uint2(1u, 0u)] = 0.0;
        if (first.y + 1u < halfSize.y) stormSkyView[first + uint2(0u, 1u)] = 0.0;
        if (first.x + 1u < halfSize.x && first.y + 1u < halfSize.y) stormSkyView[first + uint2(1u, 1u)] = 0.0;
        return;
    }

    const uint2 centre = min(first + 1u, halfSize - 1u);
    const float3 rayView = normalize(ViewRay(float2(centre) * 2.0 + 0.5));
    const float3 dir = normalize(mul(float4(rayView, 0.0), viewToWorld).xyz);
    const float3 colour = LinearToGame(StormSkyRadiance(dir, 12u, 4.0 * pixelSpread));
    const float4 value = float4(colour, 1.0);
    stormSkyView[first] = value;
    if (first.x + 1u < halfSize.x) stormSkyView[first + uint2(1u, 0u)] = value;
    if (first.y + 1u < halfSize.y) stormSkyView[first + uint2(0u, 1u)] = value;
    if (first.x + 1u < halfSize.x && first.y + 1u < halfSize.y) stormSkyView[first + uint2(1u, 1u)] = value;
}

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void StormFlashCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize) || stormFlash <= 0.001)
        return;

    const uint2 pixel = id.xy;
    const float4 albedo = screen[S_DIFFUSE_ALBEDO][pixel];
    if (albedo.a <= 0.5)
        return;

    const float3 pos = screen[S_HIT_POS][pixel].xyz;
    const float3 toFlash = stormFlashPosition - pos;
    const float distanceSquared = dot(toFlash, toFlash);
    const float radius = 52000.0;
    if (distanceSquared >= radius * radius)
        return;

    const float distance = sqrt(max(distanceSquared, 1.0));
    const float3 direction = toFlash / distance;
    const float3 normal = normalize(screen[S_WORLD_NORMALS_ROUGH][pixel].xyz);
    const float attenuation = (1.0 - distance / radius) * (1.0 - distance / radius) * 0.085 * stormFlash;
    const float diffuse = saturate(dot(normal, direction)) * attenuation / PI;
    const float3 contribution = float3(0.38, 0.47, 0.58) * diffuse;
    const float4 current = screen[S_NOISY_DIRECT_DIFFUSE][pixel];
    screen[S_NOISY_DIRECT_DIFFUSE][pixel] = float4(
        LinearToGame(GameLightToLinear(current.rgb) + contribution), current.a);
}

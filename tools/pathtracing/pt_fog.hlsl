// Volumetric fog: a medium filling the level, lit by every light of the scene with shadows, in a grid of cells aligned
// with the camera (froxels: 8 x 8 render pixels across, slices spaced exponentially in depth from volumeRange.x to .y).
// InjectCS: each cell's extinction (a) and the light its medium scatters towards the camera (rgb, linear radiance per
//   unit length), at a jittered point of the cell, blended with what the cell held last frame where that point was.
//   The light: the level's fog colour standing for the light that reaches the fog from everywhere (volumeLight.rgb),
//   plus one of the cell's lights picked by what it gives there (the light grid, RIS) through a shadow ray, so light
//   falls through the fog in beams and shadows cut through it.
// IntegrateCS: front to back along each column: at each slice's far edge the light scattered towards the camera from
//   the camera up to there (rgb) and the share of what lies behind that reaches the camera (a).
// ScreenCS: each render pixel's fog at its own depth (S_FOG_SCREEN), which the reconstructor lays over the image before
//   upscaling (reconstruct_compose.hlsl ComposeCS); the composite fogs the sky with the last slice (composite.hlsl).
// The level's values (pt_volume_fog.cpp): volumeShape density, height falloff, base height, anisotropy; volumeLight the
// fog colour's light, the lights' scale.

#include "pt_shared.hlsli"

// Its three volumes, then the sky's view (pt_sky.hlsl, which shares this root signature)
#define FOG_RS PT_RS_BASE ", DescriptorTable(UAV(u0, space=5, numDescriptors=6, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), SRV(t0, space=5), SRV(t1, space=5)"

RWTexture3D<float4> fogIntegrated : register(u0, space5);
// The injected cells, alternate frames writing one and reading the other
RWTexture3D<float4> fogCellsA     : register(u1, space5);
RWTexture3D<float4> fogCellsB     : register(u2, space5);

// The fog's zones by place (pt_backend_render.cpp WriteZoneFog): a header (zones, BSP nodes, not 0 where the zones
// blend into each other: their rows differ; 0 zones: the constants' values stand everywhere), a row of 4 float4 per
// zone (pt::VolumeFog::ZoneRow), then the level's BSP nodes (plane, back, front, the zone behind | the zone in front << 8)
ByteAddressBuffer zoneFog : register(t0, space5);
// The fog's sources (docs/PathTracing_Fog_Zones_Plan.md topic 3): what the game's hidden fog, mist and beam draws add to
// each cell's extinction, fixed point (MEDIA_SCALE per unit), summed by MediaCS and read and cleared by InjectCS
RWTexture3D<uint> fogMedia : register(u4, space5);
// ...and of the spheres too big for it, coarse: MEDIA_COARSE_XY cells across and down, MEDIA_COARSE_Z slices deep each,
// read smoothly (trilinear) by InjectCS and cleared by MediaClearCS before MediaCS
RWTexture3D<uint> fogMediaCoarse : register(u5, space5);
#define MEDIA_COARSE_XY  8u
#define MEDIA_COARSE_Z   4u
// Their table (pt_backend_scene.cpp PlanFogSources, FogSourceMesh): per draw its record, first triangle, triangles,
// extinction per unit, thickness, unused, its object-to-world rows
ByteAddressBuffer fogSourceTable : register(t1, space5);
#define FOG_SOURCE_BYTES 80u
#define MEDIA_SCALE      1.0e8   // fixed point of the summed extinction (per unit)
#define MEDIA_CAP        0.01    // per unit: stacked sources thin out softly towards this much
#define MEDIA_CELLS      16384u  // one sphere's fine cells at most: a bigger one goes to the coarse cells (every one of them)
#define ZONE_FOG_ROWS   16u
#define ZONE_FOG_NODES  (16u + 256u * 64u)

// The zone a point is in, by the level's BSP (as the engine finds an actor's: down to the leaf, the zone on its side)
uint ZoneAt(float3 p, uint nodes)
{
    int node = 0;
    uint zones = 0u;
    bool front = false;
    [loop]
    for (uint steps = 0u; steps < nodes && node >= 0; ++steps)
    {
        const uint at = ZONE_FOG_NODES + uint(node) * 32u;
        const float4 plane = asfloat(zoneFog.Load4(at));
        const uint3 links = zoneFog.Load3(at + 16u);
        front = dot(plane.xyz, p) > plane.w;
        zones = links.z;
        node = asint(front ? links.y : links.x);
    }
    return front ? (zones >> 8) & 0xFFu : zones & 0xFFu;
}

// The fog's values at a point: its zone's row where the zones differ by place, else the constants'
struct FogHere
{
    float4 shape;   // volumeShape
    float4 light;   // volumeLight
    float4 noise;   // volumeNoise
    float  lightMax;
    float3 tint;    // the zone's colour in the test view (PathTracingDev.FogZoneView)
};

// A zone's row as it stands at a point: its density there (the height falloff applied, so two zones' rows can be mixed)
FogHere ZoneRowAt(uint zone, float3 p)
{
    const uint at = ZONE_FOG_ROWS + zone * 64u;
    FogHere f;
    f.shape = asfloat(zoneFog.Load4(at));
    if (f.shape.y > 0.0)
        f.shape.x *= exp(-max(p.z - f.shape.z, 0.0) * f.shape.y);
    f.shape.y = 0.0;
    f.light = asfloat(zoneFog.Load4(at + 16u));
    f.noise = asfloat(zoneFog.Load4(at + 32u));
    f.lightMax = asfloat(zoneFog.Load(at + 48u));
    const uint h = Hash(zone * 2654435761u + 17u);
    f.tint = float3(h & 0xFFu, (h >> 8) & 0xFFu, (h >> 16) & 0xFFu) / 255.0;
    return f;
}

// Adjacent zones blend into each other (FogZoneBlend, the row's extra.y: how far, units): the values are taken at
// points up to that far from the cell's, moved each frame, each where the way to it is open (a wall, a shut door, a
// pane or water in between: the cell's own zone's), so the fog passes from one zone's to the next's through a portal
// over that distance each side of it, and not through walls. The cells' history gathers the frames' points, which
// follow a sequence that fills the ball evenly over the frames (R3, started at the cell's own place in it), so one
// point a frame is enough: two cost 0.25 to 0.4 ms at the lighthouse (2026-12-14), each a walk down the BSP.
#define ZONE_BLEND_TAPS 1u

FogHere FogAt(float3 p, uint cell)
{
    FogHere f;
    f.shape = volumeShape;
    f.light = volumeLight;
    f.noise = volumeNoise;
    f.lightMax = volumeRange.w;
    f.tint = 0.5;
    const uint3 header = zoneFog.Load3(0u);
    if (header.x > 0u && header.y > 0u)
    {
        const uint zone = min(ZoneAt(p, header.y), header.x - 1u);
        f = ZoneRowAt(zone, p);
        const float reach = asfloat(zoneFog.Load(ZONE_FOG_ROWS + zone * 64u + 52u));
        if (reach > 0.0 && header.z != 0u)
        {
            const FogHere mine = f;
            // What mixes as it is: the density, the anisotropy, the light and the lights' scale, the noise's amount,
            // the tint. The rest (the noise's size and drift, the lights' falloff and limit) is one point's, so the
            // frames mix what it gives
            float4 sum = 0.0, sumLight = 0.0;
            float3 sumTint = 0.0;
            uint own = Hash(cell);
            const float3 start = float3(Random(own), Random(own), Random(own));
            [loop]
            for (uint tap = 0u; tap < ZONE_BLEND_TAPS; ++tap)
            {
                const float3 u = frac(start + float((frameIndex * ZONE_BLEND_TAPS + tap) & 1023u) * float3(0.8191725, 0.6710436, 0.5497005));
                const float up = 1.0 - 2.0 * u.x;
                const float turn = 2.0 * PI * u.y;
                const float3 way = float3(sqrt(max(1.0 - up * up, 0.0)) * float2(cos(turn), sin(turn)), up);
                const float far = reach * pow(u.z, 1.0 / 3.0);
                const uint other = min(ZoneAt(p + way * far, header.y), header.x - 1u);
                FogHere there = mine;
                if (other != zone)
                {
                    // Its rays only where the other zone's fog is another (most neighbours have the level's)
                    const FogHere next = ZoneRowAt(other, p);
                    const bool another = (volumeSize.w & 2u) != 0u || any(next.shape != mine.shape) || any(next.light != mine.light) ||
                        any(next.noise != mine.noise) || next.lightMax != mine.lightMax;
                    if (another && VisibleFlat(p, way, far, 0.0) && all(GlassTransmit(p, way, 0.0, far, 0.0) > 0.999))
                        there = next;
                }
                sum += float4(there.shape.x, there.shape.w, there.noise.x, 1.0);
                sumLight += there.light;
                sumTint += there.tint;
                f = there;
            }
            f.shape.x = sum.x / sum.w;
            f.shape.w = sum.y / sum.w;
            f.noise.x = sum.z / sum.w;
            f.light = sumLight / sum.w;
            f.tint = sumTint / sum.w;
        }
    }
    return f;
}

#define FOG_KEEP        0.9    // share of the reprojected history kept each frame
#define FOG_SAMPLE_MAX  4.0    // one cell's light from one light at most (linear): a light glimpsed through a grating is a firefly
#define FOG_TILE        8.0    // render pixels across a cell (pt_backend_render.cpp FogTile)

float PhaseHG(float cosTheta, float g)
{
    const float d = 1.0 + g * g - 2.0 * g * cosTheta;
    return (1.0 - g * g) / (4.0 * PI * d * sqrt(d));
}

// The game's falloff is made for surfaces: nearly flat over most of a light's radius, so the air around a lamp would glow
// evenly far out from it. Past volumeNoise.w units (0: the game's falloff alone) the fog's light falls off as the inverse
// square of the distance, so a lamp's glow gathers around it.
float FogFalloff(float dist, float r0)
{
    return r0 > 0.0 ? min(1.0, r0 * r0 / max(dist * dist, 1e-4)) : 1.0;
}

// What a light gives a point of the fog, in the game's units: its diffuse term on a white surface facing it
// (pt_shared.hlsli GameLightWith with N.L = 1, an omni's distance along the line to it), falling off as light does
// (FogFalloff)
float3 FogLightTerm(LightRecord light, float3 pos, float falloff0, out float3 toLight)
{
    if (light.kind == 2u)
    {
        toLight = -light.direction;
        return light.color;
    }
    const float3 d = light.position - pos;
    const float dist = length(d);
    toLight = d / max(dist, 1e-4);
    // A glowing surface's light (the emissive lighting): as it arrives, it falls off as light does by itself
    if (light.kind == 3u)
        return LinearToGame(SurfaceLightArriving(light, d));
    const GameLightConstants k = GameLightDefaults(light);
    if (light.kind == 0u)
    {
        const float x = max(dist * 0.01, 0.5);
        return k.diffuse.rgb * saturate(1.0 / x - 0.25 / (x * x) + k.diffuse.w) * FogFalloff(dist, falloff0);
    }
    const float falloff = SpotFalloff(dot(k.ramp, float4(pos, 1.0)));
    if (falloff <= 0.0)
        return 0.0;
    return k.diffuse.rgb * falloff * GameCookie(light, pos, toLight) * FogFalloff(dist, falloff0);
}

// The view depth of a slice coordinate w (0 the near edge of slice 0, volumeSize.z the far edge of the last)
float SliceDepth(float w)
{
    return volumeRange.x * exp(volumeRange.z * w / float(volumeSize.z));
}

// Smooth noise in 0..1 with features about a unit across (value noise on the integer lattice)
float LatticeValue(float3 c)
{
    const int3 i = int3(c);
    return float(Hash(uint(i.x) * 73856093u ^ uint(i.y) * 19349663u ^ uint(i.z) * 83492791u) & 0xFFFFu) / 65535.0;
}

float ValueNoise(float3 p)
{
    const float3 c = floor(p);
    const float3 f = p - c;
    const float3 u = f * f * (3.0 - 2.0 * f);
    const float x00 = lerp(LatticeValue(c), LatticeValue(c + float3(1, 0, 0)), u.x);
    const float x10 = lerp(LatticeValue(c + float3(0, 1, 0)), LatticeValue(c + float3(1, 1, 0)), u.x);
    const float x01 = lerp(LatticeValue(c + float3(0, 0, 1)), LatticeValue(c + float3(1, 0, 1)), u.x);
    const float x11 = lerp(LatticeValue(c + float3(0, 1, 1)), LatticeValue(c + float3(1, 1, 1)), u.x);
    return lerp(lerp(x00, x10, u.y), lerp(x01, x11, u.y), u.z);
}

// The medium's extinction at a world point: the level's density, varied by patches the wind carries along (volumeNoise),
// each layer of finer patches drifting a little faster and rising slowly, so the pattern changes shape as it moves
float Density(float3 p, FogHere f)
{
    float d = f.shape.x;
    if (f.shape.y > 0.0)
        d *= exp(-max(p.z - f.shape.z, 0.0) * f.shape.y);
    if (f.noise.x > 0.0 && d > 0.0)
    {
        const float3 wind = float3(0.83, 0.55, 0.0);
        const float drift = f.noise.z * skyTime;
        float sum = 0.0, weight = 0.0, amplitude = 1.0, scale = f.noise.y;
        [unroll]
        for (uint o = 0u; o < 3u; ++o)
        {
            const float3 moved = p - (wind * drift + float3(0.0, 0.0, 0.15 * drift)) * (1.0 + 0.35 * float(o));
            sum += amplitude * ValueNoise(moved * scale + float(o) * 17.31);
            weight += amplitude;
            amplitude *= 0.5;
            scale *= 2.03;
        }
        // About -1..1 (the layers' sum gathers near the middle), the mean density kept
        const float n = clamp((sum / weight - 0.5) * 3.0, -1.0, 1.0);
        d *= max(1.0 + f.noise.x * n, 0.0);
    }
    return d;
}

// A cell volume read between its cells (texel space, centres at integers)
float4 LoadTrilinear(RWTexture3D<float4> v, float3 t)
{
    const int3 size = int3(volumeSize.xyz);
    t = clamp(t, 0.0, float3(size - 1));
    const int3 a = int3(floor(t));
    const int3 b = min(a + 1, size - 1);
    const float3 f = t - float3(a);
    const float4 c00 = lerp(v[int3(a.x, a.y, a.z)], v[int3(b.x, a.y, a.z)], f.x);
    const float4 c10 = lerp(v[int3(a.x, b.y, a.z)], v[int3(b.x, b.y, a.z)], f.x);
    const float4 c01 = lerp(v[int3(a.x, a.y, b.z)], v[int3(b.x, a.y, b.z)], f.x);
    const float4 c11 = lerp(v[int3(a.x, b.y, b.z)], v[int3(b.x, b.y, b.z)], f.x);
    return lerp(lerp(c00, c10, f.y), lerp(c01, c11, f.y), f.z);
}

// The coarse cells' extinction at a point (coarse cell coordinates), trilinear between their centres
float CoarseMedia(float3 c)
{
    uint3 size;
    fogMediaCoarse.GetDimensions(size.x, size.y, size.z);
    const float3 t = clamp(c - 0.5, 0.0, float3(size - 1u));
    const uint3 a = uint3(t);
    const uint3 b = min(a + 1u, size - 1u);
    const float3 f = t - float3(a);
    const float x00 = lerp(float(fogMediaCoarse[uint3(a.x, a.y, a.z)]), float(fogMediaCoarse[uint3(b.x, a.y, a.z)]), f.x);
    const float x10 = lerp(float(fogMediaCoarse[uint3(a.x, b.y, a.z)]), float(fogMediaCoarse[uint3(b.x, b.y, a.z)]), f.x);
    const float x01 = lerp(float(fogMediaCoarse[uint3(a.x, a.y, b.z)]), float(fogMediaCoarse[uint3(b.x, a.y, b.z)]), f.x);
    const float x11 = lerp(float(fogMediaCoarse[uint3(a.x, b.y, b.z)]), float(fogMediaCoarse[uint3(b.x, b.y, b.z)]), f.x);
    return lerp(lerp(x00, x10, f.y), lerp(x01, x11, f.y), f.z) / MEDIA_SCALE;
}

[RootSignature(FOG_RS)]
[numthreads(4, 4, 4)]
void InjectCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id >= volumeSize.xyz))
        return;
    uint rng = Hash(id.x * 7919u + id.y * 104729u + id.z * 15485863u + frameIndex * 2654435761u);
    // A point of the cell, moved each frame: the frames' points fill it
    const float3 offset = float3(Random(rng), Random(rng), Random(rng));
    const float2 pixel = (float2(id.xy) + offset.xy) * FOG_TILE - 0.5;
    const float3 rayView = ViewRay(pixel);
    const float depth = SliceDepth(float(id.z) + offset.z);
    const float3 p = mul(float4(rayView * depth, 1.0), viewToWorld).xyz;
    const float3 dir = normalize(p - cameraPos);
    // This point's zone's values (where the zones differ by place)
    const FogHere here = FogAt(p, id.x * 7919u + id.y * 104729u + id.z * 15485863u);
    // The fog's sources add theirs (MediaCS), softly capped where many stack; the cell is cleared for the next frame
    float media = float(fogMedia[id]) / MEDIA_SCALE;
    fogMedia[id] = 0u;
    if (fogSourceInfo.z != 0u)
        media += CoarseMedia((float3(id) + offset) / float3(MEDIA_COARSE_XY, MEDIA_COARSE_XY, MEDIA_COARSE_Z));
    const float sigma = Density(p, here) + media / (1.0 + media / MEDIA_CAP) + OceanSpray(p);

    float3 light = 0.0;
    if (sigma > 0.0)
    {
        // The light from everywhere: the fog's own colour, which the game blends distant surfaces towards
        light = here.light.rgb;
        // One of the cell's lights, picked by what it would give here unshadowed (RIS): every light of the cell weighed, as
        // the direct pass weighs them (a random subset of a full cell changed with the grid's edges)
        const uint2 cell = LightGridCell(p);
        float sumW = 0.0, chosenW = 0.0;
        uint chosen = 0u;
        float3 chosenL = 0.0;
        for (uint k = 0u; k < cell.y; ++k)
        {
            const uint index = lightGrid.Load((cell.x + k) * 4u);
            const LightRecord candidate = lights[index];
            // Lights the game gives only to characters (rim lights on Sam and the like) light no air
            if ((candidate.receiverMask & 1u) == 0u)
                continue;
            float3 toLight;
            const float3 term = FogLightTerm(candidate, p, here.noise.w, toLight);
            float3 L = GameToLinear(term) * PhaseHG(dot(toLight, dir), here.shape.w);
            // One light's light at a point of the fog at most volumeRange.w (linear, as it is scattered to the camera): the
            // game's lights fall off slowly near their centre, which would light a bright ball of fog around each lamp
            const float scattered = Luminance(L) * PI * here.light.w;
            if (here.lightMax > 0.0 && scattered > here.lightMax)
                L *= here.lightMax / scattered;
            // A lamp's own share of the fog (its entry's "fog"), after that cap and past it: 0 lights none, and is never
            // picked
            L *= candidate.fogScale;
            const float w = Luminance(L);
            if (w <= 0.0)
                continue;
            sumW += w;
            if (Random(rng) * sumW < w)
            {
                chosen = index;
                chosenW = w;
                chosenL = L;
            }
        }
        if (chosenW > 0.0)
        {
            const LightRecord picked = lights[chosen];
            bool lit = true;
            float3 trans = 1.0;   // through glass and water (GlassTransmit): a shaft through wired glass shows its wires
            if (picked.castShadows != 0u)
            {
                float3 sDir;
                float sDist;
                SoftShadowRay(picked, p, rng, sDir, sDist);
                lit = sDist <= 0.0 || VisibleFlat(p, sDir, sDist, 0.0);
                if (lit && sDist > 0.0)
                    trans = GlassTransmit(p, sDir, 0.0, sDist, 0.0);
            }
            if (lit && any(trans > 0.0))
            {
                const float share = sumW / chosenW;
                // A white surface's radiance is irradiance / pi: the light's irradiance is pi times its value
                const float3 L = PI * chosenL * share * here.light.w * trans;
                // A lamp's "fog" above 1 raises this sample's limit with it, or the limit would hold it back again
                light += L * min(1.0, FOG_SAMPLE_MAX * max(picked.fogScale, 1.0) / max(Luminance(L), 1e-6));
            }
        }
    }
    float4 cellValue = float4(sigma * light, sigma);
    // Test (PathTracingDev.FogZoneView, bit 1 of volumeSize.w): an even thin fog coloured by each cell's zone, the
    // zones' colours blended as their fog is
    if ((volumeSize.w & 2u) != 0u)
    {
        cellValue = float4(0.0004 * here.tint * 0.5, 0.0004);
    }

    // With what the cell held last frame, where the same point was
    const bool even = (frameIndex & 1u) == 0u;
    if ((volumeSize.w & 1u) != 0u)
    {
        const float3 prevView = mul(float4(p, 1.0), prevWorldToView).xyz;
        const float4 prevClip = mul(float4(prevView, 1.0), prevViewToClip);
        if (prevView.z > volumeRange.x && prevClip.w > 1e-5)
        {
            const float2 uv = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5);
            const float w = log(prevView.z / volumeRange.x) / volumeRange.z * float(volumeSize.z);
            const float3 t = float3(uv * float2(renderSize) / FOG_TILE, w) - 0.5;
            if (all(t > -0.5) && all(t < float3(volumeSize.xyz) - 0.5))
            {
                const float4 h = even ? LoadTrilinear(fogCellsA, t) : LoadTrilinear(fogCellsB, t);
                if (all(isfinite(h)))
                    cellValue = lerp(cellValue, h, FOG_KEEP);
            }
        }
    }
    if (even)
        fogCellsB[id] = cellValue;
    else
        fogCellsA[id] = cellValue;
}

[RootSignature(FOG_RS)]
[numthreads(8, 8, 1)]
void IntegrateCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= volumeSize.xy))
        return;
    const bool even = (frameIndex & 1u) == 0u;
    // Length along the ray per unit of view depth, at the column's centre
    const float rayLength = length(ViewRay((float2(id.xy) + 0.5) * FOG_TILE - 0.5));
    float3 scattered = 0.0;
    float transmittance = 1.0;
    float nearDepth = 0.0;
    for (uint z = 0u; z < volumeSize.z; ++z)
    {
        const uint3 c = uint3(id.xy, z);
        const float4 cellValue = even ? fogCellsB[c] : fogCellsA[c];
        const float farDepth = SliceDepth(float(z + 1u));
        const float span = (farDepth - nearDepth) * rayLength;
        nearDepth = farDepth;
        const float sigma = max(cellValue.a, 0.0);
        const float through = exp(-sigma * span);
        // The light scattered along the slice, each part dimmed by the medium between it and the slice's near edge
        const float3 slice = sigma > 1e-9 ? max(cellValue.rgb, 0.0) * (1.0 - through) / sigma : max(cellValue.rgb, 0.0) * span;
        scattered += transmittance * slice;
        transmittance *= through;
        fogIntegrated[c] = float4(scattered, transmittance);
    }
}

// The fog between the camera and each render pixel's surface: rgb the light it scatters towards the camera (linear), a the
// share of the surface that comes through. At the pixel's own depth, before upscaling, so the upscaler smooths its edges
// with the surfaces'. The sky (no depth) is left to the composite.
[RootSignature(FOG_RS)]
[numthreads(8, 8, 1)]
void ScreenCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const float z = screen[S_LINEAR_DEPTH][id.xy].r;
    if (z <= 0.0)
    {
        screen[S_FOG_SCREEN][id.xy] = float4(0, 0, 0, 1);
        return;
    }
    // Slice coordinate: the far edge of slice k is at k + 1, where the volume holds its value
    const float w = log(max(z, volumeRange.x) / volumeRange.x) / volumeRange.z * float(volumeSize.z);
    const float2 t = clamp((float2(id.xy) + 0.5) / FOG_TILE - 0.5, 0.0, float2(volumeSize.xy - 1u));
    const int2 a = int2(floor(t));
    const int2 b = min(a + 1, int2(volumeSize.xy) - 1);
    const float2 f = t - float2(a);
    const float s = clamp(w - 1.0, -1.0, float(volumeSize.z - 1u));
    const int k0 = int(floor(s));
    const float fz = s - float(k0);
    float4 v[2];
    [unroll]
    for (int i = 0; i < 2; ++i)
    {
        const int k = k0 + i;
        if (k < 0)
        {
            v[i] = float4(0, 0, 0, 1);   // the camera: no fog in front yet
            continue;
        }
        const float4 top = lerp(fogIntegrated[int3(a.x, a.y, k)], fogIntegrated[int3(b.x, a.y, k)], f.x);
        const float4 bottom = lerp(fogIntegrated[int3(a.x, b.y, k)], fogIntegrated[int3(b.x, b.y, k)], f.x);
        v[i] = lerp(top, bottom, f.y);
    }
    const float4 fog = lerp(v[0], v[1], fz);
    screen[S_FOG_SCREEN][id.xy] = all(isfinite(fog)) ? float4(max(fog.rgb, 0.0), saturate(fog.a)) : float4(0, 0, 0, 1);
}

// The fog's sources (docs/PathTracing_Fog_Zones_Plan.md topic 3): each thread one triangle of a hidden fog draw, laid
// into the fog's cells as a few soft spheres along its longest edge, their density times its vertices' alpha. The
// spheres' cells get their share by InterlockedAdd (fixed point); InjectCS reads each cell once
// lane of lanes: the thread group shares its cells (MediaCS, a group a triangle)
void SplatSphere(float3 world, float radius, float extinction, uint seed, uint lane, uint lanes)
{
    const float3 view = mul(float4(world, 1.0), worldToView).xyz;
    const float zFar = view.z + radius;
    if (zFar <= volumeRange.x)
        return;
    const float zNear = max(view.z - radius, volumeRange.x);
    const float sliceScale = float(volumeSize.z) / volumeRange.z;
    const float w0 = log(zNear / volumeRange.x) * sliceScale;
    if (w0 >= float(volumeSize.z))
        return;
    const float w1 = min(log(zFar / volumeRange.x) * sliceScale, float(volumeSize.z) - 0.5);
    // Its box on screen, from its centre as seen at its nearest depth (wide enough at every depth of it)
    const float zc = max(view.z, zNear);
    const float2 ndc = float2(view.x / zc * proj.x + proj.z, view.y / zc * proj.y + proj.w);
    const float2 centre = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5) * float2(renderSize);
    const float2 extent = radius / zNear * abs(proj.xy) * 0.5 * float2(renderSize);
    const float2 pixelLo = max(centre - extent, 0.0), pixelHi = min(centre + extent, float2(renderSize) - 1.0);
    if (any(pixelHi < pixelLo))
        return;
    // In the fine cells where it covers few, else in the coarse ones (each of them: no cells skipped)
    const float3 fineSpan = float3((pixelHi - pixelLo) / FOG_TILE + 1.0, w1 - w0 + 1.0);
    const bool coarse = fineSpan.x * fineSpan.y * fineSpan.z > float(MEDIA_CELLS);
    const float tile = coarse ? FOG_TILE * float(MEDIA_COARSE_XY) : FOG_TILE;
    const float slices = coarse ? float(MEDIA_COARSE_Z) : 1.0;
    uint3 size;
    if (coarse)
        fogMediaCoarse.GetDimensions(size.x, size.y, size.z);
    else
        size = volumeSize.xyz;
    const int3 lo = int3(int2(floor(pixelLo / tile)), int(floor(w0 / slices)));
    const int3 hi = min(int3(int2(floor(pixelHi / tile)), int(floor(w1 / slices))), int3(size) - 1);
    if (any(hi < lo))
        return;
    const uint3 span = uint3(hi - lo) + 1u;
    // Past even the coarse cells' share (a sphere around the camera): every step-th, from a corner each axis picks anew each
    // frame and sphere
    const uint cells = span.x * span.y * span.z;
    const uint step = cells > MEDIA_CELLS ? uint(ceil(pow(float(cells) / float(MEDIA_CELLS), 1.0 / 3.0))) : 1u;
    const uint pick = Hash(seed * 2654435761u + frameIndex * 40503u);
    const uint3 shift = step > 1u ? uint3(pick % step, (pick / step) % step, (pick / (step * step)) % step) : 0u;
    const float add = min(extinction * MEDIA_SCALE * float(step * step * step), 16777216.0);
    const float invR2 = 1.0 / (radius * radius);
    const uint3 n = select(span > shift, (span - shift + step - 1u) / step, 0u);   // an axis shorter than its shift: none
    const uint total = n.x * n.y * n.z;
    [loop]
    for (uint k = lane; k < total; k += lanes)
    {
        const uint3 g = uint3(k % n.x, (k / n.x) % n.y, k / (n.x * n.y));
        const int3 cell = lo + int3(shift + g * step);
        const float depth = SliceDepth((float(cell.z) + 0.5) * slices);
        const float3 at = ViewRay((float2(cell.xy) + 0.5) * tile - 0.5) * depth;
        const float3 d = at - view;
        const float q = dot(d, d) * invR2;
        if (q >= 1.0)
            continue;
        const uint value = uint(add * (1.0 - q) * (1.0 - q));
        if (coarse)
            InterlockedAdd(fogMediaCoarse[cell], value);
        else
            InterlockedAdd(fogMedia[cell], value);
    }
}

[RootSignature(FOG_RS)]
[numthreads(4, 4, 4)]
void MediaClearCS(uint3 id : SV_DispatchThreadID)
{
    uint3 size;
    fogMediaCoarse.GetDimensions(size.x, size.y, size.z);
    if (all(id < size))
        fogMediaCoarse[id] = 0u;
}

[RootSignature(FOG_RS)]
[numthreads(64, 1, 1)]
void MediaCS(uint3 group : SV_GroupID, uint lane : SV_GroupIndex)
{
    // A group a triangle: its spheres' cells shared by the group's threads (a big sphere's thousands of cells were one
    // thread's, the pass waiting on it)
    const uint t = group.x;
    if (t >= fogSourceInfo.y || fogSourceInfo.x == 0u)
        return;
    uint lo = 0u, hi = fogSourceInfo.x - 1u;
    [loop]
    while (lo < hi)
    {
        const uint mid = (lo + hi + 1u) >> 1;
        if (fogSourceTable.Load(mid * FOG_SOURCE_BYTES + 4u) <= t)
            lo = mid;
        else
            hi = mid - 1u;
    }
    const uint base = lo * FOG_SOURCE_BYTES;
    const uint record = fogSourceTable.Load(base);
    const uint primitive = t - fogSourceTable.Load(base + 4u);
    const float extinction = asfloat(fogSourceTable.Load(base + 12u));
    const float thickness = asfloat(fogSourceTable.Load(base + 16u));
    const float4 row0 = asfloat(fogSourceTable.Load4(base + 32u));
    const float4 row1 = asfloat(fogSourceTable.Load4(base + 48u));
    const float4 row2 = asfloat(fogSourceTable.Load4(base + 64u));
    const InstanceRecord inst = instances[record];
    const uint3 idx = indices.Load3((inst.indexBase + primitive * 3u) * 4u) + inst.vertexBase;
    const float4 q0 = float4(asfloat(vertices.Load3(idx.x * VERTEX_STRIDE)), 1.0);
    const float4 q1 = float4(asfloat(vertices.Load3(idx.y * VERTEX_STRIDE)), 1.0);
    const float4 q2 = float4(asfloat(vertices.Load3(idx.z * VERTEX_STRIDE)), 1.0);
    const float3 p0 = float3(dot(row0, q0), dot(row1, q0), dot(row2, q0));
    const float3 p1 = float3(dot(row0, q1), dot(row1, q1), dot(row2, q1));
    const float3 p2 = float3(dot(row0, q2), dot(row1, q2), dot(row2, q2));
    // Its vertices' alpha: a particle's fade (1 without a colour stream)
    const float alpha = saturate(VertexColour(inst, primitive, float2(1.0 / 3.0, 1.0 / 3.0)).a);
    if (alpha <= 1e-3 || extinction <= 0.0)
        return;
    // The longest edge a -> b, the third corner c
    const float l01 = dot(p1 - p0, p1 - p0), l12 = dot(p2 - p1, p2 - p1), l20 = dot(p0 - p2, p0 - p2);
    const bool e01 = l01 >= l12 && l01 >= l20;
    const bool e12 = !e01 && l12 >= l20;
    const float3 a = e01 ? p0 : e12 ? p1 : p2;
    const float3 b = e01 ? p1 : e12 ? p2 : p0;
    const float3 c = e01 ? p2 : e12 ? p0 : p1;
    const float longest = length(b - a);
    const float height = length(cross(b - a, c - a)) / max(longest, 1e-3);
    // Spheres that touch along the edge: a long thin triangle whose pieces run out gets wider ones, never beads with gaps
    // between them (streaks along a beam)
    const uint pieces = clamp(uint(ceil(longest / (2.0 * max(max(0.5 * height, 0.5 * thickness), 4.0)))), 1u, 16u);
    const float radius = max(max(max(0.5 * height, 0.5 * thickness), 4.0), 0.75 * longest / float(pieces));
    [loop]
    for (uint i = 0u; i < pieces; ++i)
    {
        const float3 along = lerp(a, b, (float(i) + 0.5) / float(pieces));
        SplatSphere(along * (2.0 / 3.0) + c * (1.0 / 3.0), radius, extinction * alpha, t * 16u + i, lane, 64u);
    }
}

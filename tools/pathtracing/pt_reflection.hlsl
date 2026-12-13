// The reflection buffer (PathTracingDev.ReflectionBuffer): what the glass, mirrors and water in front of a pixel
// reflect, traced as the scene is. pt_primary.hlsl leaves the first mirror ray in front of each pixel here (S_REFL_ORIGIN,
// S_REFL_DIR, its weight in the glass overlay S_REFL_WEIGHT) in place of lighting what it meets itself (MirrorRadiance:
// the game's ambient and one hard shadow ray to each light of the cell, no light from around: a strip of glowing wall
// beside Sam cast his outline across the mirrored room, Kokubo Sosho 2026-12-13).
//   TraceCS    the ray, through glass as the bounce rays go (ShadeGlassCoat), to what it meets; that lit as the bounce
//              passes light their hits (DirectLightAtBounce: a light of the cell by its weight, a soft shadow ray), the
//              zone's ambient, and the light it gets from around it (its own diffuse bounces, as the indirect diffuse
//              pass gathers a surface's). Kept apart: what it sends itself, the sky and the glass coats on the way
//              (S_REFL_EMIT, exact), and the light on it over its colour (S_REFL_LIGHT, noisy; S_REFL_BASE the colour),
//              so that gathering the light over neighbours and frames keeps the reflected textures sharp.
//   ResolveCS  the light gathered: the pixel's neighbours on the same mirror that met the same thing (5 x 5), and the
//              frames before at where the reflected point was (its mirror image: the camera ray on past the mirror as
//              far as the reflected ray went), held to what the neighbours show; then the reflection laid into the glass
//              overlay (S_EMISSIVE rgb) with its weight, as MirrorRadiance's was.

#include "pt_bounce.hlsli"

#define REFL_GLASS_HITS   2u        // glass the ray composites before it passes the rest
#define REFL_BASE_LEAST   0.02      // the colour the light is kept over, at least (a black or metal surface's light)
#define REFL_SKY_DISTANCE 60000.0   // how far the sky lies, for the reflected point's motion
#define REFL_FRAMES       16.0      // frames the light is gathered over, at most
#define REFL_CLAMP        1.5       // the last frames' light held within this many deviations of the neighbours'

float3 ReflCosine(float3 N, inout uint rng)
{
    const float r1 = Random(rng);
    const float r2 = Random(rng);
    const float phi = 2.0 * PI * r1;
    const float r = sqrt(r2);
    float3 t, b;
    BuildBasis(N, t, b);
    return normalize(t * (r * cos(phi)) + b * (r * sin(phi)) + N * sqrt(max(0.0, 1.0 - r2)));
}

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void TraceCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const uint2 pixel = id.xy;
    if (screen[S_REFL_WEIGHT][pixel].a < 0.5)
        return;   // ResolveCS reads nothing more where no ray was left

    const float3 origin = screen[S_REFL_ORIGIN][pixel].xyz;
    const float3 dir = normalize(screen[S_REFL_DIR][pixel].xyz);
    const float3 zoneAmbient = (lightGridSide & FLAG_NO_AMBIENT) != 0u ? 0.0 : ambient;
    uint rng = Hash(pixel.x * 73471u + pixel.y * 31151u + frameIndex * 91813u + 29u);

    // Glass on the way: its coat over what is behind, then on through it; the last allowed passed by tracing opaque
    // surfaces only
    float3 emit = 0.0;
    float3 through = 1.0;
    float3 rayOrig = origin;
    float travelled = 0.0;
    uint glassHits = 0u;
    Hit h = (Hit)0;
    [loop]
    for (;;)
    {
        const uint mask = glassHits < REFL_GLASS_HITS ? MASK_REFLECTION : (MASK_REFLECTION & ~0x04u);
        h = TraceBounce(rayOrig, dir, mask);
        if (!h.hit || (instances[h.instance].flags & INST_FLAG_TRANSLUCENT) == 0u)
            break;
        const GlassCoat coat = ShadeGlassCoat(h, dir);
        emit += through * GameToLinear(coat.overlay);
        through *= coat.transmit;
        travelled += h.t;
        rayOrig = coat.position + dir * 0.05;
        ++glassHits;
    }
    if (!h.hit)
    {
        emit += through * FogSkyRay(SkyRay(dir), rayOrig, dir);
        screen[S_REFL_LIGHT][pixel] = float4(0, 0, 0, 0);
        screen[S_REFL_BASE][pixel]  = float4(0, 0, 0, 0);
        screen[S_REFL_EMIT][pixel]  = float4(emit, REFL_SKY_DISTANCE);
        return;
    }
    travelled += h.t;

    const BounceHit bh = ShadeBounce(h, dir);
    emit += through * bh.emissive;
    float3 light = DirectLightAtBounce(bh, dir, true, rng) + bh.albedo * zoneAmbient;

    // The light from around it: its diffuse bounces, as the indirect diffuse pass gathers a surface's (only light from
    // the lights travels; a lamp's glowing mesh lights nothing, its light does), laid on with what it reflects
    float3 carry = bh.pbr || EmitLighting() ? bh.albedo : LinearToGame(bh.albedo);
    if (bounces > 1u && any(carry > 0.0))
    {
        float3 bounceOrig = RayOffset(bh.position, bh.faceNormal);
        float3 bounceDir = ReflCosine(bh.normal, rng);
        if (dot(bounceDir, bh.faceNormal) <= 0.0)
            bounceDir = ReflCosine(bh.faceNormal, rng);
        [loop]
        for (uint b = 1u; b < bounces; ++b)
        {
            const Hit g = TraceBounce(bounceOrig, bounceDir, MASK_SECONDARY);
            if (!g.hit)
            {
                if (skyValid != 0u)
                    light += carry * SkyRay(bounceDir) * skyLight;
                break;
            }
            const BounceHit gh = ShadeBounce(g, bounceDir);
            light += carry * ((gh.unlit ? 0.0 : gh.emissive) + DirectLightAtBounce(gh, bounceDir, false, rng));
            if (b + 1u >= bounces)
                break;
            carry *= gh.pbr || EmitLighting() ? gh.albedo : LinearToGame(gh.albedo);
            const float most = max(carry.r, max(carry.g, carry.b));
            const float survive = clamp(most * 0.85, 0.03, 0.8);
            if (Random(rng) > survive)
                break;
            carry /= survive;
            bounceOrig = RayOffset(gh.position, gh.faceNormal);
            bounceDir = ReflCosine(gh.normal, rng);
            if (dot(bounceDir, gh.faceNormal) <= 0.0)
                bounceDir = ReflCosine(gh.faceNormal, rng);
        }
    }

    const float luma = Luminance(light);
    if (luma > 16.0)
        light *= 16.0 / luma;
    const float3 base = max(bh.albedo, REFL_BASE_LEAST);
    screen[S_REFL_LIGHT][pixel] = float4(light / base, 0.0);
    screen[S_REFL_BASE][pixel]  = float4(through * base, 0.0);
    screen[S_REFL_EMIT][pixel]  = float4(emit, min(travelled, REFL_SKY_DISTANCE));
}

// Where a world point was on the screen last frame, from where it is now (the two projections' difference, as the
// primary pass's motion vectors: the jitter cancels); false off the screen or behind the camera
bool ReflPrevPixel(float3 world, uint2 pixel, out int2 prev)
{
    prev = int2(pixel);
    const float4 curClip = mul(float4(mul(float4(world, 1.0), worldToView).xyz, 1.0), viewToClip);
    const float3 prevView = mul(float4(world, 1.0), prevWorldToView).xyz;
    const float4 prevClip = mul(float4(prevView, 1.0), prevViewToClip);
    if (curClip.w <= 1e-5 || prevClip.w <= 1e-5 || prevView.z <= 0.01)
        return false;
    const float2 curUV = float2(curClip.x / curClip.w * 0.5 + 0.5, 0.5 - curClip.y / curClip.w * 0.5);
    const float2 prevUV = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5);
    const float2 at = (float2(pixel) + 0.5) + (prevUV - curUV) * float2(renderSize);
    prev = int2(floor(at));
    return all(prev >= 0) && all(prev < int2(renderSize));
}

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void ResolveCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const uint2 pixel = id.xy;
    const uint writeTo = S_REFL_HISTORY + ((reflectionMode & REFL_WRITE_SECOND) != 0u ? 1u : 0u);
    const uint readFrom = S_REFL_HISTORY + ((reflectionMode & REFL_WRITE_SECOND) != 0u ? 0u : 1u);
    const float4 weight = screen[S_REFL_WEIGHT][pixel];
    if (weight.a < 0.5)
    {
        screen[writeTo][pixel] = float4(0, 0, 0, 0);
        return;
    }

    const float3 origin = screen[S_REFL_ORIGIN][pixel].xyz;
    const float3 dir = normalize(screen[S_REFL_DIR][pixel].xyz);
    const float3 view = normalize(origin - cameraPos);
    const float3 mirrorN = normalize(dir - view + 1e-5);
    const float4 emit = screen[S_REFL_EMIT][pixel];
    const float met = emit.a;
    const float near = 1.0 + 0.01 * distance(origin, cameraPos);

    // The neighbours on the same mirror (its plane, near its direction) that met the same thing (as far): their light,
    // weighed by distance, and its spread for holding the last frames' to it
    float3 sum = 0.0, m1 = 0.0, m2 = 0.0;
    float weightSum = 0.0, count = 0.0;
    [loop]
    for (int dy = -2; dy <= 2; ++dy)
    {
        [loop]
        for (int dx = -2; dx <= 2; ++dx)
        {
            const int2 q = int2(pixel) + int2(dx, dy);
            if (any(q < 0) || any(q >= int2(renderSize)) || screen[S_REFL_WEIGHT][q].a < 0.5)
                continue;
            if (abs(dot(mirrorN, screen[S_REFL_ORIGIN][q].xyz - origin)) > near || dot(normalize(screen[S_REFL_DIR][q].xyz), dir) < 0.9)
                continue;
            const float metQ = screen[S_REFL_EMIT][q].a;
            if (abs(metQ - met) > 0.25 * max(min(metQ, met), 1.0))
                continue;
            const float3 l = screen[S_REFL_LIGHT][q].rgb;
            const float g = exp(-0.25 * float(dx * dx + dy * dy));
            sum += g * l;
            weightSum += g;
            m1 += l;
            m2 += l * l;
            count += 1.0;
        }
    }
    const float3 here = weightSum > 0.0 ? sum / weightSum : screen[S_REFL_LIGHT][pixel].rgb;
    float3 light = here;
    float frames = 1.0;
    int2 prev;
    if ((reflectionMode & REFL_HISTORY) != 0u && ReflPrevPixel(origin + view * met, pixel, prev))
    {
        const float4 history = screen[readFrom][prev];
        if (history.a > 0.0)
        {
            const float3 mean = m1 / max(count, 1.0);
            const float3 spread = sqrt(max(m2 / max(count, 1.0) - mean * mean, 0.0));
            const float3 lo = min(mean - REFL_CLAMP * spread, here);
            const float3 hi = max(mean + REFL_CLAMP * spread, here);
            frames = min(history.a + 1.0, REFL_FRAMES);
            light = lerp(clamp(history.rgb, lo, hi), here, 1.0 / frames);
        }
    }
    screen[writeTo][pixel] = float4(light, frames);

    const float3 radiance = emit.rgb + screen[S_REFL_BASE][pixel].rgb * light;
    float4 overlay = screen[S_EMISSIVE][pixel];
    overlay.rgb += weight.rgb * LinearToGame(radiance);
    screen[S_EMISSIVE][pixel] = overlay;
}

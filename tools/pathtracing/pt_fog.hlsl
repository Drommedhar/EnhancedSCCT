// The game's distance fog, lit by the scene's lights.
// SCCT fogs its world shaders by a fog coordinate the vertex shader gives each point, u = P . plane (VS c118), and
// blends the shaded colour towards the fog colour (c14) in its gamma space by f = sat(sat(u) * scale + bias) (PS c1.xy):
// pt_raster.cpp CaptureFog. That blend is kept exactly (composite.hlsl). Read as a medium, the share of the surface the
// fog leaves is 1 - f, and the fog's density times what is left of the light in front of it, along the camera ray, is
// df/dt. Here the light the fog scatters towards the camera from the scene's lights is added: the integral of
// df/dt * phase * the light's irradiance * its visibility over the ray, with shadow rays, so light falls through the fog
// in beams and shadows cut through it.
// fogOut: rgb that light (linear radiance), a the game's fog factor at the surface (0 on the sky).

#include "pt_shared.hlsli"

// Its three screens, then the sky's view (pt_sky.hlsl, which shares this root signature)
#define FOG_RS PT_RS ", DescriptorTable(UAV(u0, space=5, numDescriptors=4, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE))"

RWTexture2D<float4> fogOut      : register(u0, space5);
// The accumulated light (rgb) and the view depth it was for (a, 0 on the sky), alternate frames writing one, reading the other
RWTexture2D<float4> fogHistoryA : register(u1, space5);
RWTexture2D<float4> fogHistoryB : register(u2, space5);

#define FOG_SAMPLES     4      // points along the ray a frame, each with one light and one shadow ray
#define FOG_CANDIDATES  8      // lights weighed for each
#define FOG_PHASE_G     0.3    // Henyey-Greenstein: haze scatters forward
#define FOG_KEEP        0.95   // share of the reprojected history kept each frame
#define FOG_SAMPLE_MAX  1.0    // one point's light at most (linear): a light glimpsed through a grating is a firefly

float FogCoordinate(float3 p)
{
    return dot(p, fogPlane.xyz) + fogPlane.w;
}

float FogFactor(float u)
{
    return saturate(saturate(u) * fogScale + fogBias);
}

float PhaseHG(float cosTheta)
{
    const float g = FOG_PHASE_G;
    const float d = 1.0 + g * g - 2.0 * g * cosTheta;
    return (1.0 - g * g) / (4.0 * PI * d * sqrt(d));
}

// What a light gives a point of the fog, in the game's units: its diffuse term on a white surface facing it
// (pt_shared.hlsli GameLightWith with N.L = 1, an omni's distance along the line to it)
float3 FogLightTerm(LightRecord light, float3 pos, out float3 toLight)
{
    if (light.kind == 2u)
    {
        toLight = -light.direction;
        return light.color;
    }
    const float3 d = light.position - pos;
    const float dist = length(d);
    toLight = d / max(dist, 1e-4);
    const GameLightConstants k = GameLightDefaults(light);
    if (light.kind == 0u)
    {
        const float x = max(dist * 0.01, 0.5);
        return k.diffuse.rgb * saturate(1.0 / x - 0.25 / (x * x) + k.diffuse.w);
    }
    const float falloff = SpotFalloff(dot(k.ramp, float4(pos, 1.0)));
    if (falloff <= 0.0)
        return 0.0;
    return k.diffuse.rgb * falloff * GameCookie(light, pos, toLight);
}

[RootSignature(FOG_RS)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const uint2 pixel = id.xy;
    // The primary ray (pt_primary.hlsl)
    const float3 rayView = normalize(ViewRay(float2(pixel) - jitter));
    const float3 dir = normalize(mul(float4(rayView, 0.0), viewToWorld).xyz);
    const float viewZ = screen[S_LINEAR_DEPTH][pixel].x;
    const bool hit = viewZ > 0.0;
    const float3 hitPos = screen[S_HIT_POS][pixel].xyz;
    const float tHit = hit ? length(hitPos - cameraPos) : FAR_RAY;
    const float f = hit ? FogFactor(FogCoordinate(hitPos)) : 0.0;

    // Where along the ray the fog thickens: f grows while 0 < u < 1 and 0 < u * scale + bias < 1
    float3 scatter = 0.0;
    const float u0 = FogCoordinate(cameraPos);
    const float du = dot(dir, fogPlane.xyz);
    if (fogScale > 0.0 && du > 1e-9 && lightCount > 0u)
    {
        const float uLo = max(0.0, -fogBias / fogScale), uHi = min(1.0, (1.0 - fogBias) / fogScale);
        const float tA = max((uLo - u0) / du, 0.0), tB = min((uHi - u0) / du, tHit);
        if (tB > tA)
        {
            uint rng = Hash(pixel.x * 7919u + pixel.y * 104729u + frameIndex * 15485863u + 3u);
            const float span = tB - tA;
            // df/dt dt per point: the light the fog there sends on, of what reaches it
            const float weight = fogScale * du * span / float(FOG_SAMPLES);
            // Interleaved gradient noise, moved on each frame: the points of neighbouring pixels and frames interleave
            const float offset = frac(52.9829189 * frac(dot(float2(pixel), float2(0.06711056, 0.00583715))) + 0.61803399 * float(frameIndex & 1023u));
            for (uint s = 0u; s < FOG_SAMPLES; ++s)
            {
                const float t = tA + span * ((float(s) + offset) / float(FOG_SAMPLES));
                const float3 p = cameraPos + dir * t;
                // One of the cell's lights, picked by what it would give here unshadowed (RIS)
                const uint2 cell = LightGridCell(p);
                const uint scan = min(cell.y, (uint)FOG_CANDIDATES);
                const bool exhaustive = cell.y <= (uint)FOG_CANDIDATES;
                float sumW = 0.0, chosenW = 0.0;
                uint chosen = 0u;
                float3 chosenL = 0.0;
                for (uint k = 0u; k < scan; ++k)
                {
                    const uint pick = exhaustive ? k : min(uint(Random(rng) * float(cell.y)), cell.y - 1u);
                    const uint index = lightGrid.Load((cell.x + pick) * 4u);
                    const LightRecord light = lights[index];
                    float3 toLight;
                    const float3 term = FogLightTerm(light, p, toLight);
                    const float3 L = GameToLinear(term) * PhaseHG(dot(toLight, dir));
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
                if (chosenW <= 0.0)
                    continue;
                const LightRecord light = lights[chosen];
                bool lit = true;
                if (light.castShadows != 0u)
                {
                    float3 sDir;
                    float sDist;
                    SoftShadowRay(light, p, rng, sDir, sDist);
                    lit = sDist <= 0.0 || Visible(p, sDir, sDist, 0.0);
                }
                if (lit)
                {
                    const float picked = (exhaustive ? 1.0 : float(cell.y) / float(max(scan, 1u))) * sumW / chosenW;
                    // A white surface's radiance is irradiance / pi: the light's irradiance is pi times its value
                    const float3 L = PI * chosenL * picked;
                    scatter += weight * L * min(1.0, FOG_SAMPLE_MAX / max(Luminance(L), 1e-6));
                }
            }
        }
    }

    // With what the fog scattered here before, where the same point was on the screen
    const bool even = (frameIndex & 1u) == 0u;
    float3 accumulated = scatter;
    if (historyValid != 0u && (fogMode & 2u) != 0u)
    {
        const float3 ref = hit ? hitPos : cameraPos + dir * 1.0e5;
        const float3 prevView = mul(float4(ref, 1.0), prevWorldToView).xyz;
        const float4 prevClip = mul(float4(prevView, 1.0), prevViewToClip);
        if (prevView.z > 0.01 && prevClip.w > 1e-5)
        {
            const float2 at = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5) * float2(renderSize);
            const int2 q = int2(floor(at));
            if (all(q >= 0) && all(q < int2(renderSize)))
            {
                const float4 h = even ? fogHistoryA[q] : fogHistoryB[q];
                const bool same = hit ? h.a > 0.0 && abs(h.a - prevView.z) < 0.05 * prevView.z + 2.0 : h.a <= 0.0;
                if (same && all(isfinite(h.rgb)))
                    accumulated = lerp(scatter, h.rgb, FOG_KEEP);
            }
        }
    }
    const float4 history = float4(accumulated, hit ? viewZ : 0.0);
    if (even)
        fogHistoryB[pixel] = history;
    else
        fogHistoryA[pixel] = history;
    fogOut[pixel] = float4(accumulated, f);
}

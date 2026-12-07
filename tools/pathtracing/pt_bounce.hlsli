// Shared bounce helpers for pt_indirect_diffuse.hlsl and pt_indirect_specular.hlsl.

#include "pt_shared.hlsli"

// Fast opaque shadow ray for secondary bounce NEE (avoids duplicating alpha-test RayQuery IR). It stays one forced-opaque
// query: a candidate loop here (for OnLayerPlane) grows the bounce pipeline past what its creation can get of the
// 32-bit process's address space (8007000E), and the bounce light under a crater layer is a small part.
bool VisibleOpaque(float3 origin, float3 direction, float distance)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0;
    ray.TMax = distance;

    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(scene, RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH, 0x02, ray);
    q.Proceed();
    return q.CommittedStatus() == COMMITTED_NOTHING;
}

struct BounceHit
{
    float3 position;
    float3 normal;
    float3 faceNormal;
    float3 albedo;
    float3 emissive;
    float  roughness;
    float3 F0;
    uint   receiverMask;
    bool   emitter;   // its light is taken by EmitterLight where it falls, not where a ray meets it
};

BounceHit ShadeBounce(Hit h, float3 rayDir)
{
    const InstanceRecord inst = instances[h.instance];
    const Triangle t = LoadTriangle(inst, h.primitive, h.bary);
    const float3x3 rot = (float3x3)h.objectToWorld;
    const float3 e1 = mul(rot, t.p1 - t.p0);
    const float3 e2 = mul(rot, t.p2 - t.p0);
    const float3 c12 = cross(e1, e2);
    const float area = length(c12);
    float3 face = area > 1e-12 ? c12 / area : -rayDir;
    if (dot(face, rayDir) > 0.0)
        face = -face;

    const float3 tn = mul(t.n, h.worldToObject);
    float3 n = dot(tn, tn) > 1e-12 ? normalize(tn) : face;
    if (dot(n, face) < 0.0)
        n = -n;

    const float3 baseColor = saturate(SampleAlbedo(inst, t.uv, 2.0).rgb);

    float3 emissive = max(inst.emissive, 0.0);
    if (inst.emissiveMaskScale > 0.0 && inst.emissiveTexture != NO_TEXTURE)
    {
        const float4 emTex = textures[NonUniformResourceIndex(inst.emissiveTexture)].SampleLevel(linearWrap, t.uv, 2.0);
        emissive += max(emTex.b, emTex.r) * inst.emissiveMaskScale * max(baseColor, float3(0.25, 0.25, 0.25));
    }

    const float wet = saturate(inst.wetness);
    const float envRefl = saturate(inst.envReflectivity);
    ScctSpec spec = ScctSpecular(inst, inst.specularStrength, inst.specularExponent, envRefl, wet);
    // An unlit surface (a light tube, a bulb): its colour as the game shows it is all the light it sends, lit or not
    const bool unlit = (inst.flags & INST_FLAG_UNLIT) != 0u;
    if (unlit)
    {
        emissive = GameToLinear(saturate(baseColor * max(inst.emissive, 0.0)));
        spec.metallic = 1.0;
        spec.F0 = 0.0;
    }

    BounceHit bh;
    bh.position = mul(h.objectToWorld, float4(t.p0, 1.0)) + e1 * h.bary.x + e2 * h.bary.y;
    bh.normal = n;
    bh.faceNormal = face;
    bh.albedo = baseColor * (1.0 - spec.metallic);
    bh.emissive = emissive;
    bh.roughness = max(spec.roughness, 0.05);
    bh.F0 = spec.F0;
    bh.receiverMask = inst.receiverMask;
    bh.emitter = (inst.flags & INST_FLAG_EMITTER) != 0u;
    return bh;
}

// The glowing surfaces (the game's unlit draws: tubes, bulbs, panels), as lights. pt_backend_scene.cpp writes them after
// the light grid's receivers: their count, then per surface its instance, its triangles, the running sum and its own
// chance of being picked, and its object-to-world rows.
#define EMITTER_BASE        617856u
#define EMITTER_ENTRY_WORDS 16u
#define EMITTER_CANDIDATES  2
#define EMITTER_NEGLIGIBLE  2e-4  // less than this (linear, under 1/255 on screen) is not worth its shadow ray
#define LAMP_REACH          96.0  // a glowing surface this near a game light is that light's lamp

// A lamp's glowing mesh (a bulb, a tube): the game light there already gives its light, to the camera's surfaces (the
// direct pass) and to the bounces' (DirectLightAtBounce), so the mesh gives none again
bool PartOfGameLight(float3 y)
{
    if (lightCount == 0)
        return false;
    const uint2 cell = LightGridCell(y);
    for (uint k = 0; k < cell.y; ++k)
    {
        const LightRecord light = lights[lightGrid.Load((cell.x + k) * 4u)];
        const float3 d = light.position - y;
        if (light.kind != 2u && dot(d, d) < LAMP_REACH * LAMP_REACH)
            return true;
    }
    return false;
}

uint EmitterCount()
{
    return lightGrid.Load(EMITTER_BASE * 4u);
}

uint EmitterEntry(uint e)
{
    return (EMITTER_BASE + 4u + e * EMITTER_ENTRY_WORDS) * 4u;
}

// The light the glowing surfaces give a point with normal n, as a white diffuse surface there sends it on (irradiance /
// pi, linear): candidates picked by their share of the surfaces' light, a point on each; one of them by what it gives
// here (RIS) and a shadow ray to it
float3 EmitterLight(float3 pos, float3 n, float3 face, inout uint rng)
{
    const uint count = EmitterCount();
    if (count == 0u)
        return 0.0;
    float sumW = 0.0, chosenW = 0.0;
    float3 chosenF = 0.0, chosenDir = 0.0;
    float chosenDist = 0.0;
    for (uint k = 0u; k < (uint)EMITTER_CANDIDATES; ++k)
    {
        // The surface: the first whose running sum passes u
        const float u = Random(rng);
        uint lo = 0u, hi = count - 1u;
        while (lo < hi)
        {
            const uint mid = (lo + hi) >> 1;
            if (asfloat(lightGrid.Load(EmitterEntry(mid) + 8u)) < u)
                lo = mid + 1u;
            else
                hi = mid;
        }
        const uint at = EmitterEntry(lo);
        const uint2 head = lightGrid.Load2(at);
        const float chance = asfloat(lightGrid.Load(at + 12u));
        const float3x4 toWorld = float3x4(asfloat(lightGrid.Load4(at + 16u)), asfloat(lightGrid.Load4(at + 32u)),
                                          asfloat(lightGrid.Load4(at + 48u)));
        const InstanceRecord inst = instances[head.x];
        // A point on one of its triangles, uniform over it
        const uint primitive = min(uint(Random(rng) * float(head.y)), head.y - 1u);
        const float r1 = sqrt(Random(rng)), r2 = Random(rng);
        const float2 bary = float2(r1 * (1.0 - r2), r1 * r2);
        const Triangle t = LoadTriangle(inst, primitive, bary);
        const float3 e1 = mul((float3x3)toWorld, t.p1 - t.p0);
        const float3 e2 = mul((float3x3)toWorld, t.p2 - t.p0);
        const float3 c12 = cross(e1, e2);
        const float twiceArea = length(c12);
        if (twiceArea <= 1e-8 || chance <= 0.0)
            continue;
        const float3 y = mul(toWorld, float4(t.p0, 1.0)) + e1 * bary.x + e2 * bary.y;
        const float3 d = y - pos;
        const float dist2 = dot(d, d);
        if (dist2 < 1e-4)
            continue;
        const float dist = sqrt(dist2);
        const float3 dir = d / dist;
        const float cosHere = dot(n, dir);
        const float cosThere = abs(dot(c12 / twiceArea, dir));
        if (cosHere <= 0.0 || dot(face, dir) <= 0.0 || PartOfGameLight(y))
            continue;
        const float3 radiance = GameToLinear(saturate(SampleAlbedo(inst, t.uv, 0.0).rgb * max(inst.emissive, 0.0)));
        // Its light here per unit of the chance of this point (area measure): chance / triangles / area
        const float pdf = chance / (float(head.y) * 0.5 * twiceArea);
        const float3 f = radiance * (cosHere * cosThere / (dist2 * PI));
        const float target = Luminance(f);
        if (target <= 0.0)
            continue;
        const float w = target / pdf;
        sumW += w;
        if (Random(rng) * sumW < w)
        {
            chosenW = target;
            chosenF = f;
            chosenDir = dir;
            chosenDist = dist;
        }
    }
    if (chosenW <= 0.0)
        return 0.0;
    const float3 L = chosenF * (sumW / (float(EMITTER_CANDIDATES) * chosenW));
    if (Luminance(L) < EMITTER_NEGLIGIBLE)
        return 0.0;
    // Up to the surface: it casts no shadow itself when it is bright, and a dim one stops short of itself
    if (!VisibleOpaque(RayOffset(pos, face), chosenDir, max(chosenDist - 0.5, 0.0)))
        return 0.0;
    return L;
}

float3 DirectLightAtBounce(BounceHit bh, float3 incomingDir, bool includeSpec, inout uint rng)
{
    // The moon (the physical sky, pt_sky.hlsli) is one more candidate, weighed as the cell's lights are
    float3 toMoon;
    const float3 moon = MoonLight(bh.position, rng, toMoon);
    const float3 moonRad = dot(bh.faceNormal, toMoon) > 0.0 ? bh.albedo * moon * saturate(dot(bh.normal, toMoon)) : 0.0;

    // Every light of the grid cell (a light is in every cell it reaches), weighed by what it gives here unshadowed: one
    // picked by its weight, one shadow ray to it, and its light over the chance it had
    const uint2 cell = lightCount > 0 ? LightGridCell(bh.position) : uint2(0, 0);

    float weightSum = 0.0;
    uint chosenIdx = 0;
    float chosenWeight = 0.0;
    float3 chosenRad = 0.0;
    bool chosenMoon = false;

    for (uint k = 0; k < cell.y; ++k)
    {
        const uint lightIdx = lightGrid.Load((cell.x + k) * 4u);
        const LightRecord light = lights[lightIdx];
        if ((light.receiverMask & bh.receiverMask) == 0u)
            continue;

        // The game's diffuse term (gamma units) on the bounce surface, as linear radiance per light
        const GameLightTerms t = GameLight(light, bh.position, bh.normal, bh.faceNormal, bh.normal, 0.0);
        if (dot(bh.faceNormal, t.toLight) <= 0.0 || all(t.diffuse <= 0.0))
            continue;
        float3 rad = GameToLinear(LinearToGame(bh.albedo) * t.diffuse);
        if (includeSpec && light.enableSpecular != 0)
        {
            const GameLightTerms s = GameLight(light, bh.position, bh.normal, bh.faceNormal, reflect(incomingDir, bh.normal),
                bh.roughness < 1.0 ? 2.0 / max(bh.roughness * bh.roughness * bh.roughness * bh.roughness, 1e-4) - 2.0 : 0.0);
            rad += GameToLinear(s.specular * Luminance(bh.F0));
        }

        const float w = Luminance(rad);
        if (w <= 1e-6)
            continue;

        weightSum += w;
        if (Random(rng) * weightSum < w)
        {
            chosenIdx = lightIdx;
            chosenWeight = w;
            chosenRad = rad;
        }
    }
    const float moonW = Luminance(moonRad);
    if (moonW > 1e-6)
    {
        weightSum += moonW;
        if (Random(rng) * weightSum < moonW)
        {
            chosenWeight = moonW;
            chosenRad = moonRad;
            chosenMoon = true;
        }
    }

    if (chosenWeight <= 0.0)
        return 0.0;

    // One shadow ray (a single RayQuery site): to the chosen light, or to the moon
    const float3 sOrig = RayOffset(bh.position, bh.faceNormal);
    float3 sDir = toMoon;
    float sDist = FAR_RAY;
    bool visible = true;
    if (!chosenMoon)
    {
        const LightRecord light = lights[chosenIdx];
        sDist = 0.0;
        if (light.castShadows != 0)
        {
            SoftShadowRay(light, sOrig, rng, sDir, sDist);
            visible = dot(sDir, bh.faceNormal) > 0.0;
        }
    }
    if (visible && sDist > 0.0)
        visible = VisibleOpaque(sOrig, sDir, sDist);
    if (!visible)
        return 0.0;

    // The chosen light's own light over the chance it was picked with (its weight over the sum of them)
    return chosenRad * (weightSum / chosenWeight);
}

// Glass materials the game layers over one surface, composited at one hit (pt_backend_scene.cpp LinkGlassLayers)
#define GLASS_STACK 4
#define GLASS_LIGHTS 8

bool LightCentreVisible(LightRecord light, float3 pos, float3 n)
{
    if (light.castShadows == 0u)
        return true;
    float3 dir;
    float dist;
    if (light.kind == 2u)
    {
        dir = -light.direction;
        dist = FAR_RAY;
    }
    else
    {
        const float3 d = light.position - pos;
        dist = length(d);
        dir = d / max(dist, 1e-4);
        // The lamp's own fixture does not shadow it (SoftShadowRay)
        const float margin = light.kind == 1u ? clamp(light.sourceRadius * 0.90, 3.0, 5.5) : clamp(light.sourceRadius * 1.15, 4.5, 8.5);
        dist = max(dist - margin, 0.0);
    }
    return dist <= 0.0 || Visible(RayOffset(pos, dot(dir, n) >= 0.0 ? n : -n), dir, dist, n);
}

// The game's ambient plus diffuse light (gamma units) at a point: the lights of its grid cell, each shadowed
float3 GameLights(float3 pos, float3 n, uint receiverMask, bool twoSided);

float3 GameLighting(float3 pos, float3 n, uint receiverMask, bool twoSided)
{
    return ((lightGridSide & FLAG_NO_AMBIENT) != 0u ? 0.0 : LinearToGame(ambient)) + GameLights(pos, n, receiverMask, twoSided);
}

// The lights' part of GameLighting
float3 GameLights(float3 pos, float3 n, uint receiverMask, bool twoSided)
{
    float3 sum = 0.0;
    if (lightCount == 0u)
        return sum;
    const uint2 cell = LightGridCell(pos);
    const uint count = min(cell.y, (uint)GLASS_LIGHTS);
    const uint recMask = max(receiverMask & 3u, 1u);
    for (uint k = 0; k < count; ++k)
    {
        const LightRecord light = lights[lightGrid.Load((cell.x + k) * 4u)];
        if ((light.receiverMask & recMask) == 0u)
            continue;
        const float3 toLight = light.kind == 2u ? -light.direction : normalize(light.position - pos);
        // The game lights glass from both sides (its vertex shader takes max(N.L, -N.L))
        const float3 nl = twoSided && dot(n, toLight) < 0.0 ? -n : n;
        const GameLightTerms t = GameLight(light, pos, nl, nl, nl, 0.0);
        if (dot(nl, t.toLight) <= 0.0 || all(t.diffuse <= 0.0))
            continue;
        if (LightCentreVisible(light, pos, nl))
            sum += t.diffuse;
    }
    return sum;
}

// One layer of the game's glass base pass (its vs_1_1 and ps_1_1 shaders): 4 * texture * sat((vertex colour + its four
// lights) * c29 + c28), opacity texture.a * vertex alpha * c29.w. The vertex colour only in the variant that reads it
// (INST_FLAG_VERTEX_COLOUR); the lights and c28 as that pass set them (INST_FLAG_GAME_AMBIENT: GlassVertexLights,
// glassAmbient). Glass the game's view has not drawn yet: the zone's ambient stands for c28 and the traced lights light it.

// The four point lights of the game's glass vertex shader at a point (pt_scene.hpp GlassVertexLights): each its colour
// times max(c4.x r + c4.y r^2 + c4.z r + bias, floor) * max(N.L, back * N.L), r = min(1 / scaled distance, c4.w).
// Unshadowed, as the game lights them.
float3 GlassVertexLights(InstanceRecord li, float3 pos, float3 n)
{
    float3 sum = 0.0;
    [unroll]
    for (uint k = 0; k < 4u; ++k)
    {
        const float3 colour = li.glassLightColour[k].rgb;
        if (all(colour <= 0.0))
            continue;
        const float4 light = li.glassLightPosition[k];
        const float3 d = (light.xyz - pos) * li.glassLightShape.x;
        const float inverse = rsqrt(max(dot(d, d), 1e-12));
        const float r = min(inverse, li.glassLightFalloff.w);
        const float falloff = max(dot(li.glassLightFalloff.xyz, float3(r, r * r, r)) + light.w, li.glassLightShape.w);
        const float nl = dot(d * inverse, n) * li.glassLightShape.y;
        sum += falloff * max(nl, nl * li.glassLightShape.z) * colour;
    }
    return sum;
}

// The lights on a glass layer at a hit: the game's own when its base pass told them, else the traced ones (GameLights,
// looked up once a hit: traced, haveTraced)
float3 GlassLayerLights(InstanceRecord li, float3 pos, float3 n, uint receiverMask, inout float3 traced, inout bool haveTraced)
{
    if ((li.flags & INST_FLAG_GAME_AMBIENT) != 0u)
        return GlassVertexLights(li, pos, n);
    if (!haveTraced)
    {
        traced = GameLights(pos, n, receiverMask, true);
        haveTraced = true;
    }
    return traced;
}

float GlassLayerAlpha(InstanceRecord li, float4 texel, float4 vertexColour)
{
    return saturate(texel.a * li.tint.a * vertexColour.a);
}

// The strength of the game's environment pass over a glass layer: its mask, a channel of the base texture as the game
// reads it, scaled and biased (pt_capture.cpp GlassPass), the bias times the vertex alpha when it reads that channel
float GlassEnvMask(InstanceRecord li, float2 uv, float lod, float4 vertexColour)
{
    float maskTexel = 1.0;
    if (li.texture != NO_TEXTURE)
    {
        const float4 raw = textures[NonUniformResourceIndex(li.texture)].SampleLevel(linearWrap, uv, lod);
        maskTexel = li.specularChannel == 3u ? raw.a : (li.decodeSrgb != 0u ? raw.b : LinearToGame(raw.bbb).x);
    }
    const float maskBias = li.specularExponentScale * (li.specularChannel == 3u ? vertexColour.a : 1.0);
    return saturate(maskTexel * li.specularMaskScale + maskBias);
}

// What the layer adds where it is opaque (gamma units). texel: SampleTexel; lights: GlassLayerLights at the hit. The
// vertex shader's colour saturates, as its output does.
float3 GlassLayerColour(InstanceRecord li, float4 texel, float4 vertexColour, float3 lights, float shade)
{
    const bool noAmbient = (lightGridSide & FLAG_NO_AMBIENT) != 0u;
    const bool gameLighting = (li.flags & INST_FLAG_GAME_AMBIENT) != 0u;
    const float3 ambientTerm = noAmbient ? 0.0 : (gameLighting ? li.glassAmbient : saturate(li.tint.rgb) * LinearToGame(ambient));
    return 4.0 * LinearToGame(saturate(texel.rgb)) * shade * saturate(saturate(li.tint.rgb) * (vertexColour.rgb + lights) + ambientTerm);
}

// Glass and water as a secondary ray meets them: what the glass layers there add over what is behind (gamma units) and
// the share of it they let through, the game's base passes at a coarse mip, without the environment pass. Water lets
// everything through (its mirror and refraction are the camera's alone).
struct GlassCoat
{
    float3 overlay;
    float  transmit;
    float3 position;
};

GlassCoat ShadeGlassCoat(Hit h, float3 rayDir)
{
    GlassCoat c;
    c.overlay = 0.0;
    c.transmit = 1.0;
    const InstanceRecord head = instances[h.instance];
    const Triangle t = LoadTriangle(head, h.primitive, h.bary);
    const float3x3 rot = (float3x3)h.objectToWorld;
    const float3 e1 = mul(rot, t.p1 - t.p0);
    const float3 e2 = mul(rot, t.p2 - t.p0);
    c.position = mul(h.objectToWorld, float4(t.p0, 1.0)) + e1 * h.bary.x + e2 * h.bary.y;
    if ((head.flags & INST_FLAG_WATER) != 0u)
        return c;

    const float3 cr = cross(e1, e2);
    float3 face = dot(cr, cr) > 1e-24 ? normalize(cr) : -rayDir;
    if (dot(face, rayDir) > 0.0)
        face = -face;
    const float3 tn = mul(t.n, h.worldToObject);
    float3 n = dot(tn, tn) > 1e-12 ? normalize(tn) : face;
    if (dot(n, face) < 0.0)
        n = -n;

    float3 lights = 0.0;
    bool haveLights = false;
    uint record = h.instance;
    for (uint stack = 0; stack < GLASS_STACK && record != NO_LAYER; ++stack)
    {
        const InstanceRecord li = instances[record];
        const float2 uv = stack == 0 ? t.uv : LoadTriangle(li, h.primitive, h.bary).uv;
        const float4 texel = SampleTexel(li, uv, 2.0);
        const float4 vc = VertexColour(li, h.primitive, h.bary);
        const float alpha = GlassLayerAlpha(li, texel, vc);
        if (c.transmit * alpha > 0.002)
        {
            const float3 layerLights = GlassLayerLights(li, c.position, n, head.receiverMask, lights, haveLights);
            c.overlay += c.transmit * alpha * GlassLayerColour(li, texel, vc, layerLights, 1.0);
        }
        c.transmit *= 1.0 - alpha;
        record = li.nextLayer;
    }
    return c;
}
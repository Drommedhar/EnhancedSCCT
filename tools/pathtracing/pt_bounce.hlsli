// Shared bounce helpers for pt_indirect_diffuse.hlsl and pt_indirect_specular.hlsl.

#include "pt_shared.hlsli"

#define BOUNCE_RIS_CANDIDATES 4

// Fast opaque shadow ray for secondary bounce NEE (avoids duplicating alpha-test RayQuery IR)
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
    const ScctSpec spec = ScctSpecular(inst, inst.specularStrength, inst.specularExponent, envRefl, wet);

    BounceHit bh;
    bh.position = mul(h.objectToWorld, float4(t.p0, 1.0)) + e1 * h.bary.x + e2 * h.bary.y;
    bh.normal = n;
    bh.faceNormal = face;
    bh.albedo = baseColor * (1.0 - spec.metallic);
    bh.emissive = emissive;
    bh.roughness = max(spec.roughness, 0.05);
    bh.F0 = spec.F0;
    bh.receiverMask = inst.receiverMask;
    return bh;
}

float3 DirectLightAtBounce(BounceHit bh, float3 incomingDir, bool includeSpec, inout uint rng)
{
    if (lightCount == 0)
        return 0.0;

    const uint2 cell = LightGridCell(bh.position);
    const uint cellOffset = cell.x;
    const uint cellCount = cell.y;
    if (cellCount == 0)
        return 0.0;

    const uint candidates = min(cellCount, (uint)BOUNCE_RIS_CANDIDATES);
    const bool exhaustive = cellCount <= (uint)BOUNCE_RIS_CANDIDATES;

    float weightSum = 0.0;
    uint chosenIdx = 0;
    float chosenWeight = 0.0;
    float3 chosenRad = 0.0;

    for (uint k = 0; k < candidates; ++k)
    {
        const uint pick = exhaustive ? k : min(uint(Random(rng) * float(cellCount)), cellCount - 1u);
        const uint lightIdx = lightGrid.Load((cellOffset + pick) * 4u);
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

    if (chosenWeight <= 0.0)
        return 0.0;

    const LightRecord light = lights[chosenIdx];
    const float3 sOrig = RayOffset(bh.position, bh.faceNormal);
    if (light.castShadows != 0)
    {
        float3 sDir;
        float sDist;
        SoftShadowRay(light, sOrig, rng, sDir, sDist);
        if (dot(sDir, bh.faceNormal) <= 0.0)
            return 0.0;
        if (sDist > 0.0 && !VisibleOpaque(sOrig, sDir, sDist))
            return 0.0;
    }

    const float pdfScale = (weightSum / chosenWeight) * (float(cellCount) / float(candidates));
    return chosenRad * pdfScale;
}

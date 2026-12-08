// Shared raytracing, triangle fetch, PBR BRDF, and light-grid helpers for pt_primary, pt_direct, pt_indirect.

#include "common.hlsli"

#define PT_RS "CBV(b0), SRV(t0), SRV(t1), SRV(t2), SRV(t3), SRV(t4), SRV(t5), " \
    "DescriptorTable(UAV(u0, space=1, numDescriptors=17, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "DescriptorTable(SRV(t0, space=2, numDescriptors=unbounded, flags=DESCRIPTORS_VOLATILE)), " \
    "UAV(u0, space=3), " \
    "DescriptorTable(SRV(t0, space=4, numDescriptors=13, flags=DESCRIPTORS_VOLATILE)), " \
    "StaticSampler(s0, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_WRAP, addressV=TEXTURE_ADDRESS_WRAP, addressW=TEXTURE_ADDRESS_WRAP)"

#define FAR_RAY 1.0e6

RaytracingAccelerationStructure scene : register(t0);
ByteAddressBuffer vertices : register(t1);
ByteAddressBuffer indices  : register(t2);
StructuredBuffer<InstanceRecord> instances : register(t3);
StructuredBuffer<LightRecord> lights : register(t4);
ByteAddressBuffer lightGrid : register(t5);
Texture2D<float4> textures[] : register(t0, space2);
RWByteAddressBuffer pickOut : register(u0, space3);
// SCCT's own shaders (pt_raster.cpp), display resolution, unjittered. Albedo: the world shaders with lighting off,
// alpha > 0 where drawn. Reflection: the environment cubemap passes with a white cubemap, the reflection's strength.
// Normal: the world-space shading normal the world shaders light with. Specular: r mask, g exponent, a coverage.
// t2 and t3 are the composite's effects and unlit layers.
Texture2D<float4> rasterAlbedo     : register(t0, space4);
Texture2D<float4> rasterReflection : register(t1, space4);
Texture2D<float4> rasterNormal     : register(t4, space4);
Texture2D<float4> rasterSpecular   : register(t5, space4);
Texture2D<float4> rasterAmbient    : register(t6, space4);
// Receiver: which object a pixel belongs to, for its light list (ReceiverLights)
Texture2D<float4> rasterReceiver   : register(t7, space4);
// Vertex normal: the interpolated vertex normal, the frame the game's lighting halves vectors in
Texture2D<float4> rasterVertexNormal : register(t8, space4);
Texture2D<float4> rasterOmniFalloff  : register(t9, space4);
Texture2D<float4> rasterGameSpecular : register(t10, space4);   // with FLAG_RASTER_AMBIENT
// Rain normal: the normal the game's specular reflects the view about, the normal map blended towards the rain's
// droplets on surfaces facing up into it (raster_surface.hlsl COLOR3). Diffuse light keeps rasterNormal.
Texture2D<float4> rasterRainNormal   : register(t11, space4);
// The normal the game's normal-mapped environment passes reflect about times their strength, alpha that strength
// (raster_reflection.hlsl); with FLAG_RASTER_SURFACE
Texture2D<float4> rasterReflectionNormal : register(t12, space4);
SamplerState linearWrap : register(s0);

struct Triangle
{
    float3 p0, p1, p2;
    float3 n;
    float2 uv;
    float2 uv0, uv1, uv2;
    float2 nUv;
    float2 nUv0, nUv1, nUv2;
};

// A normal packed octahedral as two snorm16 (gather.hlsl PackNormal); 0 for none
float3 UnpackNormal(uint p)
{
    if (p == 0x80008000u)
        return 0;
    const float2 e = float2(int(p << 16) >> 16, int(p) >> 16) / 32767.0;
    float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
    if (n.z < 0.0)
        n.xy = (1.0 - abs(n.yx)) * select(n.xy >= 0.0, 1.0, -1.0);
    return normalize(n);
}

float3 VertexNormal(InstanceRecord inst, uint vertex)
{
    if ((inst.flags & INST_FLAG_VERTEX_COLOUR) != 0u)
        return UnpackNormal(vertices.Load(vertex * VERTEX_STRIDE + 12));
    return asfloat(vertices.Load3(vertex * VERTEX_STRIDE + 12));
}

// Glass the game colours per vertex (INST_FLAG_VERTEX_COLOUR): the colour at a hit. Any other surface: no colour, opaque
float4 VertexColour(InstanceRecord inst, uint primitive, float2 bary)
{
    if ((inst.flags & INST_FLAG_VERTEX_COLOUR) == 0u)
        return float4(0, 0, 0, 1);
    const uint3 idx = indices.Load3((inst.indexBase + primitive * 3) * 4) + inst.vertexBase;
    const float3 w = float3(1.0 - bary.x - bary.y, bary.x, bary.y);
    float4 c = 0;
    [unroll]
    for (uint k = 0; k < 3; ++k)
    {
        const uint p = vertices.Load(idx[k] * VERTEX_STRIDE + 16);
        c += float4(p & 0xFF, (p >> 8) & 0xFF, (p >> 16) & 0xFF, p >> 24) / 255.0 * w[k];
    }
    return c;
}

Triangle LoadTriangle(InstanceRecord inst, uint primitive, float2 bary)
{
    const uint3 idx = indices.Load3((inst.indexBase + primitive * 3) * 4) + inst.vertexBase;
    const float3 w = float3(1.0 - bary.x - bary.y, bary.x, bary.y);

    Triangle t;
    t.p0 = asfloat(vertices.Load3(idx.x * VERTEX_STRIDE));
    t.p1 = asfloat(vertices.Load3(idx.y * VERTEX_STRIDE));
    t.p2 = asfloat(vertices.Load3(idx.z * VERTEX_STRIDE));
    t.n = VertexNormal(inst, idx.x) * w.x + VertexNormal(inst, idx.y) * w.y + VertexNormal(inst, idx.z) * w.z;
    const float2 raw0 = asfloat(vertices.Load2(idx.x * VERTEX_STRIDE + 24));
    const float2 raw1 = asfloat(vertices.Load2(idx.y * VERTEX_STRIDE + 24));
    const float2 raw2 = asfloat(vertices.Load2(idx.z * VERTEX_STRIDE + 24));
    t.uv0 = float2(dot(float4(raw0, 0.0, 1.0), inst.uvRowU), dot(float4(raw0, 0.0, 1.0), inst.uvRowV));
    t.uv1 = float2(dot(float4(raw1, 0.0, 1.0), inst.uvRowU), dot(float4(raw1, 0.0, 1.0), inst.uvRowV));
    t.uv2 = float2(dot(float4(raw2, 0.0, 1.0), inst.uvRowU), dot(float4(raw2, 0.0, 1.0), inst.uvRowV));
    t.uv = t.uv0 * w.x + t.uv1 * w.y + t.uv2 * w.z;
    // The normal map's UV from the texcoord, or from the object-space position (a puddle's ripples, its glass
    // environment pass: retail-vs3.asm 0x11120588 o0.zw with c22.z set)
    const bool fromPosition = (inst.flags & INST_FLAG_NORMAL_UV_POSITION) != 0u;
    const float4 n0 = fromPosition ? float4(t.p0, 1.0) : float4(raw0, 0.0, 1.0);
    const float4 n1 = fromPosition ? float4(t.p1, 1.0) : float4(raw1, 0.0, 1.0);
    const float4 n2 = fromPosition ? float4(t.p2, 1.0) : float4(raw2, 0.0, 1.0);
    t.nUv0 = float2(dot(n0, inst.normalUvRowU), dot(n0, inst.normalUvRowV));
    t.nUv1 = float2(dot(n1, inst.normalUvRowU), dot(n1, inst.normalUvRowV));
    t.nUv2 = float2(dot(n2, inst.normalUvRowU), dot(n2, inst.normalUvRowV));
    t.nUv = t.nUv0 * w.x + t.nUv1 * w.y + t.nUv2 * w.z;
    return t;
}

// The base texture (linear), without the instance's tint
float4 SampleTexel(InstanceRecord inst, float2 uv, float lod)
{
    float4 texel = 1.0;
    if (inst.texture != NO_TEXTURE)
        texel = textures[NonUniformResourceIndex(inst.texture)].SampleLevel(linearWrap, uv, lod);
    if (inst.decodeSrgb)
        texel.rgb = select(texel.rgb <= 0.04045, texel.rgb / 12.92, pow((texel.rgb + 0.055) / 1.055, 2.4));
    return texel;
}

float4 SampleAlbedo(InstanceRecord inst, float2 uv, float lod)
{
    return SampleTexel(inst, uv, lod) * inst.tint;
}

bool AlphaPasses(uint instance, uint primitive, float2 bary)
{
    const InstanceRecord inst = instances[instance];
    const Triangle t = LoadTriangle(inst, primitive, bary);
    const float alpha = SampleAlbedo(inst, t.uv, 0).a;
    if ((inst.flags & INST_FLAG_DECAL) != 0u)
    {
        // Alpha-blended decals use stochastic coverage; the temporal denoiser/upscaler resolves it into a soft blend
        const uint h = Hash(asuint(bary.x * 8192.0) * 73856093u ^ asuint(bary.y * 8192.0) * 19349663u ^
                            primitive * 83492791u ^ frameIndex * 2654435761u);
        return alpha > float(h >> 8) * (1.0 / 16777216.0);
    }
    return alpha >= inst.alphaRef;
}

#include "relief.hlsli"

struct Hit
{
    bool     hit;
    uint     instance;
    uint     primitive;
    float2   bary;
    float    t;
    float3x4 objectToWorld;
    float3x3 worldToObject;
    // Real relief (relief.hlsli): bary is the triangle's at the lattice point hit; the point and the cell's normal
    bool     relief;
    float3   reliefLocal;    // object space
    float3   reliefNormal;   // object space, unnormalized
};

Hit TraceClosestRange(float3 origin, float3 direction, float tMin, float tMax, uint instanceMask)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = tMin;
    ray.TMax = tMax;

    RayQuery<RAY_FLAG_NONE> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, instanceMask, ray);
    ReliefHit relief = (ReliefHit)0;
    while (q.Proceed())
    {
        if (q.CandidateType() == CANDIDATE_PROCEDURAL_PRIMITIVE)
        {
            ReliefHit candidate;
            if (ReliefIntersect(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateWorldToObject3x4(),
                    q.CandidateObjectRayOrigin(), q.CandidateObjectRayDirection(), tMin, q.CommittedRayT(), false, candidate))
            {
                relief = candidate;
                q.CommitProceduralPrimitiveHit(candidate.t);
            }
        }
        else if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            AlphaPasses(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    }

    Hit h = (Hit)0;
    const uint status = q.CommittedStatus();
    h.hit = status == COMMITTED_TRIANGLE_HIT || status == COMMITTED_PROCEDURAL_PRIMITIVE_HIT;
    if (h.hit)
    {
        h.instance = q.CommittedInstanceID();
        h.primitive = q.CommittedPrimitiveIndex();
        h.t = q.CommittedRayT();
        h.objectToWorld = q.CommittedObjectToWorld3x4();
        h.worldToObject = (float3x3)q.CommittedWorldToObject3x4();
        h.relief = status == COMMITTED_PROCEDURAL_PRIMITIVE_HIT;
        h.bary = h.relief ? relief.bary : q.CommittedTriangleBarycentrics();
        // the point on the object-space ray the relief was met on (ReliefHit.t is the committed t)
        h.reliefLocal = h.relief ? q.CommittedObjectRayOrigin() + q.CommittedObjectRayDirection() * h.t : 0.0;
        h.reliefNormal = relief.normal;
    }
    return h;
}

// As TraceClosestRange, for rays that never meet real relief (the sky zone, glass): its boxes skipped, which keeps the
// relief's search out of these sites
Hit TraceTrianglesRange(float3 origin, float3 direction, float tMin, float tMax, uint instanceMask)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = tMin;
    ray.TMax = tMax;

    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES, instanceMask, ray);
    while (q.Proceed())
    {
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            AlphaPasses(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    }

    Hit h = (Hit)0;
    h.hit = q.CommittedStatus() == COMMITTED_TRIANGLE_HIT;
    if (h.hit)
    {
        h.instance = q.CommittedInstanceID();
        h.primitive = q.CommittedPrimitiveIndex();
        h.bary = q.CommittedTriangleBarycentrics();
        h.t = q.CommittedRayT();
        h.objectToWorld = q.CommittedObjectToWorld3x4();
        h.worldToObject = (float3x3)q.CommittedWorldToObject3x4();
    }
    return h;
}

Hit TraceClosestMask(float3 origin, float3 direction, float tMax, uint instanceMask)
{
    return TraceClosestRange(origin, direction, 0.0, tMax, instanceMask);
}

// Instance masks (pt_backend_scene.cpp WriteInstance): 0x01 opaque, 0x02 shadow casters, 0x04 translucent; 0x08 and
// 0x10 the opaque and translucent geometry the game did not draw this frame, which only secondary rays hit; 0x80 the
// flat triangles of real relief, for the rays that skip its boxes (pt_bounce.hlsli VisibleOpaque)
#define MASK_SECONDARY      0x09u
#define MASK_REFLECTION     0x1Du

Hit TraceClosest(float3 origin, float3 direction, float tMax)
{
    return TraceClosestMask(origin, direction, tMax, MASK_SECONDARY);
}

// A cut-out layer laid on a surface (a crater or its rim over a floor) casts no shadow onto the surface it lies on: the
// game's shadows never catch it, and its parallax shows the layer sunk into that surface. The layers of one crater lie
// up to some 30 units off each other's planes. The surface lit (origin, its normal receiverN) lies within LAYER_GAP of
// the layer's plane and faces as the layer does: a grass card or a fence stands across the ground and still shadows it.
// receiverN zero (a point in the air): no layer is skipped.
#define LAYER_GAP 30.0
#define LAYER_PARALLEL 0.9

bool OnLayerPlane(uint instance, uint primitive, float3x4 objectToWorld, float3 origin, float3 receiverN)
{
    const InstanceRecord inst = instances[instance];
    const uint3 idx = indices.Load3((inst.indexBase + primitive * 3) * 4) + inst.vertexBase;
    const float3 p0 = mul(objectToWorld, float4(asfloat(vertices.Load3(idx.x * VERTEX_STRIDE)), 1.0));
    const float3 p1 = mul(objectToWorld, float4(asfloat(vertices.Load3(idx.y * VERTEX_STRIDE)), 1.0));
    const float3 p2 = mul(objectToWorld, float4(asfloat(vertices.Load3(idx.z * VERTEX_STRIDE)), 1.0));
    const float3 c = cross(p1 - p0, p2 - p0);
    const float area = length(c);
    const float receiverLength = length(receiverN);
    return area > 1e-8 && receiverLength > 1e-4 && abs(dot(c, receiverN)) > LAYER_PARALLEL * area * receiverLength &&
        abs(dot(origin - p0, c)) < LAYER_GAP * area;
}

bool Visible(float3 origin, float3 direction, float distance, float3 receiverN)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0;
    ray.TMax = distance;

    // Bit 0 (0x01) = visible to primary/GI/reflection rays; Bit 1 (0x02) = casts shadows.
    // Emissive bulbs and light panels omit bit 1 so they never self-shadow their own local light source.
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH> q;
    q.TraceRayInline(scene, RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH, 0x02, ray);
    while (q.Proceed())
    {
        if (q.CandidateType() == CANDIDATE_PROCEDURAL_PRIMITIVE)
        {
            ReliefHit relief;
            if (ReliefIntersect(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateWorldToObject3x4(),
                    q.CandidateObjectRayOrigin(), q.CandidateObjectRayDirection(), 0.0, q.CommittedRayT(), true, relief))
                q.CommitProceduralPrimitiveHit(relief.t);
        }
        else if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            !OnLayerPlane(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateObjectToWorld3x4(), origin, receiverN) &&
            AlphaPasses(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    }
    return q.CommittedStatus() == COMMITTED_NOTHING;
}

// As Visible, real relief as its flat triangles (mask 0x80): for rays from points off any relief (in the air, on glass,
// at a bounce, which meets relief flat: pt_bounce.hlsli TraceBounce), which keeps the relief's search out of these sites
bool VisibleFlat(float3 origin, float3 direction, float distance, float3 receiverN)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = 0.0;
    ray.TMax = distance;

    // Bit 0 (0x01) = visible to primary/GI/reflection rays; Bit 1 (0x02) = casts shadows.
    // Emissive bulbs and light panels omit bit 1 so they never self-shadow their own local light source.
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES, 0x82, ray);
    while (q.Proceed())
    {
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            !OnLayerPlane(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateObjectToWorld3x4(), origin, receiverN) &&
            AlphaPasses(q.CandidateInstanceID(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics()))
            q.CommitNonOpaqueTriangleHit();
    }
    return q.CommittedStatus() == COMMITTED_NOTHING;
}

float3 FresnelSchlick(float3 F0, float cosTheta)
{
    const float m = 1.0 - saturate(cosTheta);
    const float m2 = m * m;
    return F0 + (1.0 - F0) * (m2 * m2 * m);
}

struct ScctSpec
{
    float  roughness;   // perceptual (GGX alpha = roughness^2)
    float3 F0;
    float  metallic;
};

// SCCT's SM3 pixel shader (retail ps_3_0 at 0x1112a950) shades specular as
//   mask * lightSpecular * pow(saturate(R.L), exponent)
// with mask = SpecMask * MaskFactor + MaskLevel and exponent = NormalAlpha * ExpFactor + ExpLevel:
// an unnormalized Phong lobe without Fresnel or metalness. The environment cubemap is a separate additive layer.
// GGX equivalent: Beckmann/GGX alpha = sqrt(2 / (n + 2)), and F0 matches the integrated Phong energy mask * 2/(n+2).
ScctSpec ScctSpecular(InstanceRecord inst, float specMask, float exponent, float envRefl, float wet)
{
    const float3 tint = max(inst.specularColor, 0.0);
    const float tintMax = max(tint.r, max(tint.g, tint.b));
    const float3 hue = tintMax > 1e-3 ? tint / tintMax : float3(1, 1, 1);

    const float n = max(exponent, 1.0);
    const float alpha = sqrt(2.0 / (n + 2.0));
    float rough = sqrt(alpha);
    // SpecularBrightness 128 is SCCT's nominal 1.0 (bytes are scaled by 2/255); 0 disables the authored highlight
    const float highlight = saturate(specMask) * saturate(tintMax * 2.0);
    float f0 = 0.02 + highlight * min(6.0 / (n + 2.0), 0.30);
    // What the game gives no highlight (its mask or colour 0: brick, plaster) it lights matte: rough, so its exponent
    // never makes a mirror of it at grazing angles
    rough = lerp(0.9, rough, smoothstep(0.0, 0.25, highlight));

    // The game's environment pass is a sharp cubemap lookup along the reflected view: where it draws one, the traced
    // reflection is sharp too, as strong as its mask and colour make it (pt_raster.cpp RedrawReflection)
    if (envRefl > 0.0)
    {
        f0 += envRefl * 0.18;
        rough = lerp(rough, min(rough, 0.03), smoothstep(0.0, 0.05, envRefl));
    }
    if (wet > 0.01)
    {
        // Rain/wet state: SCCT blends a ripple normal map in, it never becomes a mirror
        rough = lerp(rough, min(rough, 0.24), wet * 0.6);
        f0 = lerp(f0, max(f0, 0.035), wet);
    }

    ScctSpec s;
    s.roughness = clamp(rough, 0.05, 0.95);
    s.F0 = saturate(f0 * hue);
    s.metallic = 0.0;
    if ((inst.flags & INST_FLAG_MIRROR) != 0u)
    {
        s.roughness = 0.03;
        s.metallic = saturate(envRefl);
        s.F0 = lerp(s.F0, float3(0.92, 0.92, 0.92) * hue, s.metallic);
    }
    if (inst.roughnessOverride >= 0.0)
        s.roughness = clamp(inst.roughnessOverride, 0.01, 1.0);
    if (inst.metallicOverride >= 0.0)
        s.metallic = saturate(inst.metallicOverride);
    return s;
}

// Flags above the light grid side in lightGridSide (pt_backend_render.cpp)
#define FLAG_RASTER_ALBEDO (1u << 17)
#define FLAG_RASTER_REFLECTION (1u << 18)
// The game draws water and glass over the traced image: primary rays see what is behind them
#define FLAG_GAME_TRANSLUCENCY (1u << 19)
#define FLAG_RASTER_SURFACE (1u << 20)
#define FLAG_RASTER_AMBIENT (1u << 21)
// PathTracingParity: direct light only (no bounces), for comparing with the game's image
#define FLAG_PARITY (1u << 22)
#define FLAG_RASTER_RECEIVER (1u << 23)
// Pause key (off by default): the game's ambient term (its baked lighting: lightmaps, vertex colour, the zone's ambient) left out, to look at
// what the traced lights and bounces give on their own
#define FLAG_NO_AMBIENT (1u << 24)
// Real relief is on (Graphics.PathTracingDisplacement): the scene holds relief's flat triangles (mask 0x80)
#define FLAG_RELIEF (1u << 25)

// Spatial light grid lookup (lightGridSide^3 cells; high 16 bits carry FLAG_*)
uint2 LightGridCell(float3 worldPos)
{
    const uint side = max(lightGridSide & 0xFFFFu, 1u);
    const uint3 c = uint3(clamp((worldPos - lightGridOrigin) * lightGridScale, 0.0, float(side - 1)));
    const uint cellIndex = c.x + side * (c.y + side * c.z);
    return lightGrid.Load2(cellIndex * 8);
}

// Compute jittered shadow ray direction & distance toward a finite-radius area light for physical soft shadows
void SoftShadowRay(LightRecord light, float3 origin, inout uint rng, out float3 dir, out float dist)
{
    if (light.kind == 2)
    {
        // Directional sun/moon light with angular cone radius
        float3 baseDir = -light.direction;
        float3 t, b;
        BuildBasis(baseDir, t, b);
        const float r = sqrt(Random(rng)) * 0.018;
        const float phi = 2.0 * PI * Random(rng);
        dir = normalize(baseDir + (t * cos(phi) + b * sin(phi)) * r);
        dist = FAR_RAY;
        return;
    }

    const float3 toCenter = light.position - origin;
    const float centerDist = length(toCenter);
    if (centerDist < 1e-3)
    {
        dir = float3(0, 0, 1);
        dist = 0.0;
        return;
    }

    const float3 centerDir = toCenter / centerDist;
    // Keep area-light disk tight so swinging metal lamp shades cast crisp moving shadows
    const float diskR = min(max(light.sourceRadius, 1.2), centerDist * 0.25);
    float3 t, b;
    BuildBasis(centerDir, t, b);
    const float r = sqrt(Random(rng)) * diskR;
    const float phi = 2.0 * PI * Random(rng);
    const float3 samplePos = light.position + (t * cos(phi) + b * sin(phi)) * r;
    const float3 toSample = samplePos - origin;
    const float sampleDist = length(toSample);
    dir = toSample / max(sampleDist, 1e-4);
    // Clear small unlit bulb cores (~3..8cm) around light.position while keeping crisp shadows from shades, bars, and walls
    const float fixtureMargin = (light.kind == 1)
        ? clamp(light.sourceRadius * 0.90, 3.0, 5.5)
        : clamp(light.sourceRadius * 1.15, 4.5, 8.5);
    dist = max(sampleDist - fixtureMargin, 0.0);
}

// ---------------------------------------------------------------------------------------------------------------------
// SCCT's SM3 world lighting (retail-ps3.asm 0x1112a950 / 0x1112d628 / 0x1112df80, retail-vs3.asm 0x11120c10), in the
// shaders' gamma-space units. Light colours come from pt_lights.cpp GameColor.
// Omni light k:  diffuse = colour * sat(N.L') * sat(a * (1/x - 0.25/x^2) + bias)
//                specular = max(specColour * a * (1/x - 0.25/x^2) + 8 * bias, 0) * pow(sat(R.L') + 1e-4, exponent)
//   x = max((lightPos - P).Ng / 100, 0.5)  (vertex shader, c1.x = 0.01, c0.y = 0.5, c3 = (1, -0.25))
//   L' = the light direction with its component along the normal halved: the game's light cube (s3) holds that
//   direction, not the true one, and the lights' N.L use it
//   a = the cube's alpha in the light's direction, a function of L'.Ng (OmniCubeAlpha)
//   bias = -(1/xR + 0.25/xR^2) with xR = radius / 100 (PS c6.w; the specular bias c7.w is 8 times it)
// Projected spot k: diffuse = colour * sat(N.L') * falloff(u) * cookie, specular = specColour * falloff(u) * cookie * pow
//   u = (P - lightPos).forward / radius (VS c106), falloff = the game's 64 texel ramp (s4), cookie = the projected
//   texture (s5..s7, texldp)
// Specular: R = reflect the view vector V' about N; V' and L' have their component along the vertex normal halved
// (c4.zzww = 1, 1, 0.5, 0.5 in tangent space). The game adds mask * specular to albedo * (ambient + diffuse).

static const float OmniCubeAlpha[33] = {
    0.0000, 0.0648, 0.1340, 0.2027, 0.2684, 0.3309, 0.3897, 0.4453, 0.4966, 0.5443, 0.5884, 0.6289, 0.6658, 0.7000,
    0.7310, 0.7594, 0.7858, 0.8095, 0.8313, 0.8512, 0.8699, 0.8865, 0.9021, 0.9163, 0.9292, 0.9411, 0.9519, 0.9621,
    0.9709, 0.9794, 0.9871, 0.9947, 1.0000 };

static const float SpotFalloffRamp[64] = {
    1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000, 1.0000,
    1.0000, 1.0000, 1.0000, 1.0000, 0.9882, 0.9882, 0.9882, 0.9765, 0.9765, 0.9765, 0.9647, 0.9647, 0.9529, 0.9412,
    0.9333, 0.9333, 0.9098, 0.9098, 0.9020, 0.8784, 0.8784, 0.8549, 0.8353, 0.8118, 0.8118, 0.7922, 0.7725, 0.7490,
    0.7255, 0.7059, 0.6745, 0.6431, 0.6118, 0.5804, 0.5451, 0.5137, 0.4824, 0.4510, 0.4157, 0.3725, 0.3294, 0.2902,
    0.2549, 0.2235, 0.1922, 0.1608, 0.1255, 0.0941, 0.0627, 0.0314 };

// The tables are read by an unrolled compare, not OmniCubeAlpha[i]: a constant array indexed by a varying value is a local
// array to the driver, and on RDNA4 a shader holding one returned whole waves (8x4 pixels) of garbage, blocks across the
// lit parts of the frame (as InteriorRoom's texture slot in pt_primary.hlsl did)
float OmniAlpha(float z)
{
    if (z <= 0.0)
        return 0.0;
    const float f = saturate(z) * 32.0;
    const uint i = min(uint(f), 31u);
    float a = 0.0, b = 0.0;
    [unroll]
    for (uint k = 0; k < 32u; ++k)
    {
        a = k == i ? OmniCubeAlpha[k] : a;
        b = k == i ? OmniCubeAlpha[k + 1u] : b;
    }
    return lerp(a, b, f - float(i));
}

// Linear filtering of the 64 texel ramp, clamped at both ends; nothing past the radius
float SpotFalloff(float u)
{
    if (u < 0.0 || u > 1.0)
        return 0.0;
    const float f = clamp(u * 64.0 - 0.5, 0.0, 63.0);
    const uint i = min(uint(f), 62u);
    float a = 0.0, b = 0.0;
    [unroll]
    for (uint k = 0; k < 63u; ++k)
    {
        a = k == i ? SpotFalloffRamp[k] : a;
        b = k == i ? SpotFalloffRamp[k + 1u] : b;
    }
    return lerp(a, b, f - float(i));
}

// The projected texture as the game samples it, in its own (gamma) values
float3 GameCookie(LightRecord light, float3 pos, float3 toLight)
{
    if (light.cookieTexture != NO_TEXTURE)
    {
        const float4 p = float4(pos, 1.0);
        const float w = dot(light.cookieW, p);
        if (w <= 1e-4)
            return 0.0;
        const float2 uv = float2(dot(light.cookieU, p), dot(light.cookieV, p)) / w;
        if (any(uv < 0.0) || any(uv > 1.0))
            return 0.0;
        return textures[NonUniformResourceIndex(light.cookieTexture)].SampleLevel(linearWrap, uv, 0.0).rgb;
    }
    return smoothstep(light.cosOuter, light.cosInner, dot(-toLight, light.direction));
}

// The view or light vector as the specular term sees it: its component along the vertex normal halved
float3 GameSpecularVector(float3 v, float3 Ng)
{
    return normalize(v - 0.5 * dot(v, Ng) * Ng);
}

struct GameLightTerms
{
    float3 diffuse;    // times albedo
    float3 specular;   // times the specular mask
    float3 toLight;
    float  distance;
};

// N: the shading normal (normal map), Ng: the vertex normal on the viewer's side, R: GameReflection(N, V, Ng)
// The constants of the game's pass that lights an object with a light: colours (rgb, w bias: the omni range term, c6.w
// diffuse and c7.w specular) and a spot's falloff plane (u = ramp . (P, 1), VS c106); an omni's ramp.x is 1 + its
// channel in the raster omni falloff layer, 0 without one
struct GameLightConstants
{
    float4 diffuse;
    float4 specular;
    float4 ramp;
};

// range: an omni's range term as the game's rasterizer interpolates it between the vertices, < 0 to evaluate it here
GameLightTerms GameLightWith(LightRecord light, GameLightConstants k, float3 pos, float3 N, float3 Ng, float3 R, float exponent,
    float range)
{
    GameLightTerms t;
    t.diffuse = 0.0;
    t.specular = 0.0;
    const float3 d = light.position - pos;
    t.distance = length(d);
    t.toLight = d / max(t.distance, 1e-4);
    const float3 cubeL = GameSpecularVector(t.toLight, Ng);
    const float NoL = saturate(dot(N, cubeL));
    const float phong = pow(saturate(dot(R, cubeL)) + 1e-4, max(exponent, 0.0));
    if (light.kind == 0)
    {
        const float x = max(dot(d, Ng) * 0.01, 0.5);
        const float raw = OmniAlpha(dot(cubeL, Ng)) * (range >= 0.0 ? range : 1.0 / x - 0.25 / (x * x));
        t.diffuse = k.diffuse.rgb * (NoL * saturate(raw + k.diffuse.w));
        t.specular = max(k.specular.rgb * raw + k.specular.w, 0.0) * phong;
    }
    else
    {
        const float falloff = SpotFalloff(dot(k.ramp, float4(pos, 1.0)));
        if (falloff <= 0.0)
            return t;
        const float3 shape = falloff * GameCookie(light, pos, t.toLight);
        t.diffuse = k.diffuse.rgb * shape * NoL;
        t.specular = k.specular.rgb * shape * phong;
    }
    return t;
}

// With the colours the game derives from the light's own: the omni range bias -(1/xR + 0.25/xR^2), xR = radius / 100,
// eight times that for specular
float GameOmniBias(LightRecord light)
{
    const float xR = max(light.radius * 0.01, 1.0);
    return -(1.0 / xR + 0.25 / (xR * xR));
}

// The constants the game derives from the light's own properties; a spot's ramp runs along its direction over its radius
GameLightConstants GameLightDefaults(LightRecord light)
{
    const float bias = GameOmniBias(light);
    const float3 plane = light.direction / max(light.radius, 1e-3);
    GameLightConstants k;
    k.diffuse = float4(light.color, bias);
    k.specular = float4(light.specularColor, 8.0 * bias);
    k.ramp = float4(plane, -dot(plane, light.position));
    return k;
}

GameLightTerms GameLight(LightRecord light, float3 pos, float3 N, float3 Ng, float3 R, float exponent)
{
    return GameLightWith(light, GameLightDefaults(light), pos, N, Ng, R, exponent, -1.0);
}


float3 GameReflection(float3 N, float3 V, float3 Ng)
{
    const float3 v = GameSpecularVector(V, Ng);
    return 2.0 * dot(N, v) * N - v;
}

// The game's gamma-space values to the linear radiance whose composite encoding (composite.hlsl LinearToScctHdr) gives
// them back exactly, overbright (> 1) values included
float3 GameToLinear(float3 g)
{
    g = max(g, 0.0);
    const float3 s = select(g <= 0.04045, g / 12.92, pow((g + 0.055) / 1.055, 2.4));
    const float3 y = min(s - 1.0, 2.8);
    return select(s <= 1.0, s, 1.0 + y / max(1.6 - 0.55 * y, 1e-3));
}

float3 LinearToGame(float3 c)
{
    c = max(c, 0.0);
    return select(c <= 0.0031308, 12.92 * c, 1.055 * pow(c, 1.0 / 2.4) - 0.055);
}

// Primary hit data packed in S_HIT_POS.w: the game's specular mask (8 bits) and exponent
float PackGameSpecular(float mask, float exponent)
{
    return round(saturate(mask) * 255.0) * 1024.0 + clamp(round(exponent), 0.0, 1023.0);
}

void UnpackGameSpecular(float packed, out float mask, out float exponent)
{
    const float m = floor(packed / 1024.0);
    mask = m / 255.0;
    exponent = packed - m * 1024.0;
}

// S_FACE_NORM.w: the receiver mask, plus this bit where the pixel is one of the game's own surfaces (raster layers),
// above them the pixel the raster layers hold it at, off this one by up to RASTER_SHIFT each way: on real relief, where
// its flat surface lies (pt_primary.hlsl). Under 2048, so a half float holds it exactly.
#define RECEIVER_RASTER 4u
#define RASTER_SHIFT    7

float PackReceiver(uint receiver, int2 shift)
{
    const uint code = uint(shift.x + RASTER_SHIFT) + uint(shift.y + RASTER_SHIFT) * uint(2 * RASTER_SHIFT + 1);
    return float((receiver & 7u) | (code << 3));
}

uint UnpackReceiver(float packed, out int2 shift)
{
    const uint v = uint(packed + 0.5);
    const uint code = v >> 3;
    shift = int2(code % uint(2 * RASTER_SHIFT + 1), code / uint(2 * RASTER_SHIFT + 1)) - RASTER_SHIFT;
    return v & 7u;
}

// The raster layers' texel for a render pixel (display resolution, unjittered)
int3 RasterTexel(uint2 pixel)
{
    uint width, height;
    rasterAlbedo.GetDimensions(width, height);
    const float2 uv = (float2(pixel) + 0.5 - jitter) / float2(renderSize);
    return int3(clamp(int2(uv * float2(width, height)), int2(0, 0), int2(width, height) - 1), 0);
}

// The lights the game lit the object at a raster pixel with (pt_raster.cpp RecordReceiverLights): per receiver id the
// first entry's word in lightGrid and the entry count; an entry is the light's index, then the constants the game lit
// that object with (GameLightConstants). False where the pixel's object is unknown or has no list.
#define RECEIVER_BASE        396672u
#define MAX_RECEIVERS        4096u
#define RECEIVER_ENTRY_WORDS 13u

bool ReceiverLights(uint2 pixel, out uint first, out uint count)
{
    first = 0u;
    count = 0u;
    if ((lightGridSide & FLAG_RASTER_RECEIVER) == 0u)
        return false;
    const uint3 code = uint3(round(saturate(rasterReceiver.Load(RasterTexel(pixel)).rgb) * 255.0));
    const uint id = code.x | (code.y << 8);
    if (id == 0u || id >= MAX_RECEIVERS || code.z != ((id * 151u + 89u) & 255u))
        return false;
    const uint2 entries = lightGrid.Load2((RECEIVER_BASE + 2u * id) * 4u);
    first = entries.x;
    count = entries.y;
    return count != 0xFFFFFFFFu;   // lit by lights the tracer does not have: the light grid's instead
}

uint ReceiverLightIndex(uint entry) { return lightGrid.Load(entry * 4u); }
GameLightConstants ReceiverConstants(uint entry)
{
    GameLightConstants k;
    k.diffuse = asfloat(lightGrid.Load4((entry + 1u) * 4u));
    k.specular = asfloat(lightGrid.Load4((entry + 5u) * 4u));
    k.ramp = asfloat(lightGrid.Load4((entry + 9u) * 4u));
    return k;
}

#include "pt_sky.hlsli"

// 0x20: the sky zone (pt_backend_scene.cpp WriteInstance), which only SkyRay looks for; 0x40 its dome
#define MASK_SKY            0x20u
#define MASK_SKY_DOME       0x40u
#define SKY_LAYERS          6

// The vertex colour a sky draw keeps in its normal slot, packed RGBA8 (gather.hlsl)
float4 SkyVertexColour(InstanceRecord inst, uint primitive, float2 bary)
{
    const uint3 idx = indices.Load3((inst.indexBase + primitive * 3) * 4) + inst.vertexBase;
    const float3 w = float3(1.0 - bary.x - bary.y, bary.x, bary.y);
    float4 c = 0.0;
    [unroll]
    for (uint k = 0; k < 3; ++k)
    {
        const uint p = vertices.Load(idx[k] * VERTEX_STRIDE + 12);
        c += w[k] * float4(p & 0xFFu, (p >> 8) & 0xFFu, (p >> 16) & 0xFFu, p >> 24);
    }
    return c / 255.0;
}

// The sky zone's fog at a point of it, seen from the sky camera (pt::SkyCamera::fog): the share of its colour
float SkyFog(float3 p)
{
    if (skyFogColour.w < 0.5)
        return 0.0;
    const float u = skyFogShape.y + length(p - skyOrigin) * skyFogShape.x;
    return saturate(saturate(u) * skyFogShape.z + skyFogShape.w);
}

// The sky zone's layers in a direction, front to back, as the game's sky shaders colour them (pt_capture.cpp
// CaptureSkyDraw: texture * (vertex colour * tint + emissive), in gamma units, nothing lights them), seen from the camera
// the game draws the sky zone with: an opaque one ends the ray, alpha-blended ones (clouds, horizon, sea) are laid over
// what is behind them in that gamma space. share: of what lies behind the layers; domeCover: the share of it the dome's
// own blended layers (its clouds) cover. physical: the physical sky replaces the dome and all behind it (a backdrop the
// dome hides), so the ray ends at the dome.
// skip: instance flags of layers to look through (pt_sky.hlsl GameMapCS: the game's painted moon glow).
// fog: the zone's layers fogged as the game draws them (SkyFog); domeFog, with physical: the zone's fog where the ray
// ends at the dome, for the physical sky in its place (pt_sky.hlsl measures the sky without fog)
float3 SkyLayersFull(float3 dir, bool physical, uint skip, bool fog, out float share, out float domeCover, out float domeFog)
{
    const float3 d = normalize(float3(dot(dir, skyDirX.xyz), dot(dir, skyDirY.xyz), dot(dir, skyDirZ.xyz)));
    float3 origin = skyOrigin;
    domeFog = 0.0;
    float3 colour = 0.0;   // gamma units
    share = 1.0;
    float domeShare = 1.0;
    for (uint layer = 0; layer < SKY_LAYERS; ++layer)
    {
        const Hit h = TraceTrianglesRange(origin, d, 0.0, FAR_RAY, MASK_SKY | MASK_SKY_DOME);
        if (!h.hit)
            break;
        const InstanceRecord inst = instances[h.instance];
        if (physical && (inst.flags & INST_FLAG_SKY_DOME) != 0u)
        {
            // The zone's fog as it lies over its dome there: the dome's first layer may be one of its glass shaders'
            // (Seoul's clouds), which the game does not fog, laid over a fogged one behind it
            if (fog)
                domeFog = SkyFog(origin + d * h.t);
            break;
        }
        if ((inst.flags & skip) != 0u)
        {
            origin += d * (h.t + 0.05);
            continue;
        }
        const Triangle t = LoadTriangle(inst, h.primitive, h.bary);
        float4 texel = 1.0;
        if (inst.texture != NO_TEXTURE)
        {
            texel = textures[NonUniformResourceIndex(inst.texture)].SampleLevel(linearWrap, t.uv, 0.0);
            // The game's values: a view that decodes sRGB gave linear ones
            if (inst.decodeSrgb == 0u)
                texel.rgb = LinearToGame(texel.rgb);
        }
        const float4 vc = SkyVertexColour(inst, h.primitive, h.bary);
        float3 c = max(texel.rgb * (vc.rgb * inst.tint.rgb + inst.emissive), 0.0);
        if (fog && (inst.flags & INST_FLAG_SKY_FOG) != 0u)
            c = lerp(c, skyFogColour.rgb, SkyFog(origin + d * h.t));
        if ((inst.flags & INST_FLAG_TRANSLUCENT) == 0u)
        {
            colour += share * c;
            share = 0.0;
            break;
        }
        const float a = saturate(texel.a * vc.a * inst.tint.w);
        colour += share * a * c;
        share *= 1.0 - a;
        if ((inst.flags & INST_FLAG_SKY_DOME) != 0u)
            domeShare *= 1.0 - a;
        if (share < 0.004)
            break;
        origin += d * (h.t + 0.05);
    }
    domeCover = 1.0 - domeShare;
    return colour;
}

// The sky zone as the game draws it, fog and all
float3 SkyLayers(float3 dir, out float share, out float domeCover)
{
    float domeFog;
    return SkyLayersFull(dir, false, 0u, true, share, domeCover, domeFog);
}

// What a ray that leaves the world sees (linear radiance): the sky zone, seen from the camera the game draws it with
// and in the same direction (SkyLayers). With the physical sky (pt_sky.hlsli), its map in place of the sky zone's dome,
// behind what else the zone holds. Without a sky zone, the procedural sky.
float3 SkyRay(float3 dir)
{
    if (skyValid == 0u)
        return SkyRadiance(dir);
    float share, domeCover, domeFog;
    const bool physical = PhysicalSkyOn();
    float3 colour = SkyLayersFull(dir, physical, 0u, true, share, domeCover, domeFog);
    if (physical && share > 0.0)
        colour += share * lerp(LinearToGame(SkyMapSample(dir)), skyFogColour.rgb, domeFog);
    return GameToLinear(colour);
}

// A reflected ray that leaves the world, under the volumetric fog (pt_fog.hlsl) as the composite lays it over the sky:
// the fog's whole depth (volumeRange.y) out from the ray's start, lit by its light from everywhere (volumeLight). The sky
// zone has no fog of its own on some maps (the lighthouse's sea below the horizon), which the main view sees only through
// this fog. Without the fog (volumeShape.x 0) the sky as it is.
float3 FogSkyRay(float3 radiance, float3 origin, float3 dir)
{
    const float sigma = volumeShape.x;
    if (!(sigma > 0.0))
        return radiance;
    const float dist = volumeRange.y;
    float depth = sigma * dist;
    // Thinning with height: the density's integral along the ray from its start's height (above the base)
    if (volumeShape.y > 0.0)
    {
        const float k = volumeShape.y;
        const float rise = k * dir.z * dist;
        depth *= exp(-k * max(origin.z - volumeShape.z, 0.0)) * (abs(rise) > 1e-4 ? (1.0 - exp(-rise)) / rise : 1.0);
        depth = min(depth, sigma * dist);
    }
    const float through = exp(-depth);
    return radiance * through + volumeLight.rgb * (1.0 - through);
}

// Shared interface for built-in and level-provided path tracing materials.

struct PtMaterialInput
{
    float3 worldPosition;
    float3 shadingNormal;
    float3 geometricNormal;
    float3 tangent;
    float3 bitangent;
    float2 uv;
    float4 vertexColour;
    float time;
    float rain;
    uint rayKind;
    float lod;          // the mip the maps are read at (the caller's footprint; 0: the finest)
    uint albedoTexture;
    uint normalTexture;
    uint heightTexture;
    uint roughnessTexture;
    uint metallicTexture;
    uint opacityTexture;
    uint emissiveTexture;
    float4 params[8];
};

struct PtMaterialOutput
{
    float3 albedo;
    float3 normal;
    float height;
    float roughness;
    float metallic;
    float opacity;
    float3 emissive;
    float transmission;
    float specular;
};

#define PT_MATERIAL_OPAQUE 0u
#define PT_MATERIAL_MASKED 1u
#define PT_MATERIAL_GLASS 2u
#define PT_MATERIAL_WATER 3u
#define PT_MATERIAL_FOLIAGE 4u
#define PT_MATERIAL_EMISSIVE 5u

void PtCustomMaterial(uint functionId, in PtMaterialInput i, inout PtMaterialOutput o);

float4 PtSample(PtMaterialInput i, uint slot, float2 uv)
{
    return slot == NO_TEXTURE ? 1.0 : textures[NonUniformResourceIndex(slot)].SampleLevel(linearWrap, uv, i.lod);
}

// The three planes' shares: sharpened (to the fourth power), so a face takes the plane it faces and only a narrow band at
// 45 degrees blends two of them (an even blend smeared every texture into a blur over curved rock)
float3 PtTriplanarWeights(float3 n)
{
    float3 w = abs(n);
    w *= w;
    w *= w;
    return w / max(w.x + w.y + w.z, 1e-5);
}

// The one plane a sample takes (0: x, 1: y, 2: z), drawn by the planes' shares: stochastic triplanar. Where a face looks
// along an axis that plane has all the share; only in the narrow blend band does the choice change from sample to sample
// and frame to frame, and the denoiser blends it. One sample per map instead of three: the full blend took 21 samples a
// material, and the traced passes have no registers for them (pt_primary.hlsl spilled to scratch)
uint PtTriplanarPlane(PtMaterialInput i, float3 weights)
{
    uint h = asuint(i.worldPosition.x) * 73856093u ^ asuint(i.worldPosition.y) * 19349663u ^
             asuint(i.worldPosition.z) * 83492791u ^ asuint(i.time) * 2654435761u;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    const float r = float(h >> 8) * (1.0 / 16777216.0);
    return r < weights.x ? 0u : (r < weights.x + weights.y ? 1u : 2u);
}

float2 PtTriplanarUv(float3 p, uint plane)
{
    return plane == 0u ? p.yz : (plane == 1u ? p.xz : p.xy);
}

float4 PtTriplanar(PtMaterialInput i, uint slot, float scale)
{
    const uint plane = PtTriplanarPlane(i, PtTriplanarWeights(normalize(i.shadingNormal)));
    return PtSample(i, slot, PtTriplanarUv(i.worldPosition * scale, plane));
}

// A tangent-space normal map (DirectX: green points to -v) projected on the three planes. Each plane's normal is turned
// onto that plane in world space (whiteout blend: its slopes added to the surface's, its depth along the plane's axis on
// the surface's side), the three are blended by the same shares, and the result is given in the hit's tangent frame (x
// along i.tangent, y along i.bitangent, z along the shading normal), as a mesh's own normal map would be. Blending the
// raw texels instead mixed three unrelated frames: the bumps lit from the wrong side on most of a cliff
float3 PtTriplanarNormal(PtMaterialInput i, uint slot, float scale)
{
    const float3 n = normalize(i.shadingNormal);
    const uint plane = PtTriplanarPlane(i, PtTriplanarWeights(n));
    float3 t = PtSample(i, slot, PtTriplanarUv(i.worldPosition * scale, plane)).xyz * 2.0 - 1.0;
    t.y = -t.y;
    // Plane X: u along world y, v along z; plane Y: u along x, v along z; plane Z: u along x, v along y
    const float3 world = normalize(plane == 0u ? float3(abs(t.z) * n.x, t.x + n.y, t.y + n.z)
                                 : plane == 1u ? float3(t.x + n.x, abs(t.z) * n.y, t.y + n.z)
                                               : float3(t.x + n.x, t.y + n.y, abs(t.z) * n.z));
    return normalize(float3(dot(world, i.tangent), dot(world, i.bitangent), dot(world, n)));
}

float3 PtDecodeSrgb(float3 c)
{
    return select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4));
}

bool PtBuildMaterialFrame(float2 uv0, float2 uv1, float2 uv2, float3 edge1, float3 edge2, float3 normal,
    out float3 tangent, out float3 bitangent)
{
    tangent = float3(1, 0, 0);
    bitangent = float3(0, 1, 0);
    const float2 duv1 = uv1 - uv0;
    const float2 duv2 = uv2 - uv0;
    const float determinant = duv1.x * duv2.y - duv2.x * duv1.y;
    if (abs(determinant) < 1e-12)
        return false;
    const float sign = determinant < 0.0 ? -1.0 : 1.0;
    const float3 du = (edge1 * duv2.y - edge2 * duv1.y) * sign;
    const float3 dv = (edge2 * duv1.x - edge1 * duv2.x) * sign;
    const float3 projected = du - normal * dot(normal, du);
    if (dot(projected, projected) < 1e-12)
        return false;
    tangent = normalize(projected);
    const float3 crossNormal = cross(normal, tangent);
    bitangent = crossNormal * (dot(crossNormal, dv) >= 0.0 ? 1.0 : -1.0);
    return true;
}

float PtHash3(float3 cell)
{
    return frac(sin(dot(cell, float3(127.1, 311.7, 74.7))) * 43758.5453);
}

float PtNoise3(float3 p)
{
    const float3 cell = floor(p);
    const float3 f = frac(p);
    const float3 u = f * f * (3.0 - 2.0 * f);
    const float x00 = lerp(PtHash3(cell), PtHash3(cell + float3(1, 0, 0)), u.x);
    const float x10 = lerp(PtHash3(cell + float3(0, 1, 0)), PtHash3(cell + float3(1, 1, 0)), u.x);
    const float x01 = lerp(PtHash3(cell + float3(0, 0, 1)), PtHash3(cell + float3(1, 0, 1)), u.x);
    const float x11 = lerp(PtHash3(cell + float3(0, 1, 1)), PtHash3(cell + float3(1, 1, 1)), u.x);
    return lerp(lerp(x00, x10, u.y), lerp(x01, x11, u.y), u.z);
}

float PtFbm(float3 p)
{
    float sum = 0.0;
    float weight = 0.5;
    [unroll]
    for (uint octave = 0; octave < 4; ++octave)
    {
        sum += PtNoise3(p) * weight;
        p *= 2.0;
        weight *= 0.5;
    }
    return sum;
}

// What a caller needs of a material: a set of PT_EVAL_ bits, a constant at each call, so the rest folds away. The traced
// passes have no registers to spare (pt_primary.hlsl sits at 256 VGPRs, and a pass that spills to scratch returns blocks of
// garbage on RDNA4): the camera's surface takes its colour, normal and height where it is met (SurfaceAt) and its roughness,
// metallic and glow where it is lit (ShadeSurface), two evaluations; a full one in one place spilled. A map not read
// leaves its channel at the material's factor (as a white map would), so a custom function sees a value in every channel.
#define PT_EVAL_ALBEDO   1u
#define PT_EVAL_NORMAL   2u
#define PT_EVAL_HEIGHT   4u
#define PT_EVAL_PBR      8u    // roughness and metallic
#define PT_EVAL_OPACITY  16u
#define PT_EVAL_EMISSIVE 32u
#define PT_EVAL_FULL      63u
#define PT_EVAL_COLOUR    (PT_EVAL_ALBEDO | PT_EVAL_OPACITY)                     // alpha tests, glass layers, panes
#define PT_EVAL_NO_NORMAL (PT_EVAL_FULL & ~PT_EVAL_NORMAL)
// Bounces and emitters: no normal and no height map. The height map read in the bounce (pt_bounce.hlsli ShadeBounce)
// faulted the GPU on RDNA4 (2026-12-15): the driver's code took the texture's address from a register holding a float
// (every page fault at the texture table's high dword with a float's bits, 76..496, as the low one), only in the passes
// compiled with custom functions, where the read is live. The bounce needs no height: a custom function there sees 0.5 (0 without a height map)
#define PT_EVAL_BOUNCE    (PT_EVAL_ALBEDO | PT_EVAL_PBR | PT_EVAL_OPACITY | PT_EVAL_EMISSIVE)
#define PT_EVAL_SURFACE   (PT_EVAL_ALBEDO | PT_EVAL_NORMAL | PT_EVAL_HEIGHT)     // the camera's surface where it is met
#define PT_EVAL_SHADING   (PT_EVAL_HEIGHT | PT_EVAL_PBR | PT_EVAL_EMISSIVE)      // and where it is lit

float4 PtMaterialMap(PtMaterialInput i, PtMaterialRecord r, uint slot, float2 uv)
{
    return (r.flags & 1u) != 0u ? PtTriplanar(i, slot, r.uvScaleOffset.x) : PtSample(i, slot, uv);
}

PtMaterialOutput PtEvaluateMaterial(PtMaterialRecord r, PtMaterialInput i, uint mode)
{
    PtMaterialOutput o = (PtMaterialOutput)0;
    i.albedoTexture = r.albedoTexture;
    i.normalTexture = r.normalTexture;
    i.heightTexture = r.heightTexture;
    i.roughnessTexture = r.roughnessTexture;
    i.metallicTexture = r.metallicTexture;
    i.opacityTexture = r.opacityTexture;
    i.emissiveTexture = r.emissiveTexture;
    i.params[0] = r.params[0];
    i.params[1] = r.params[1];
    i.params[2] = r.params[2];
    i.params[3] = r.params[3];
    i.params[4] = r.params[4];
    i.params[5] = r.params[5];
    i.params[6] = r.params[6];
    i.params[7] = r.params[7];
    const float2 uv = i.uv * r.uvScaleOffset.xy + r.uvScaleOffset.zw;
    const bool readAlbedo = (mode & PT_EVAL_ALBEDO) != 0u || ((mode & PT_EVAL_OPACITY) != 0u && r.opacityTexture == NO_TEXTURE);
    const float4 base = readAlbedo ? PtMaterialMap(i, r, r.albedoTexture, uv) : 1.0;
    o.albedo = r.albedo.rgb * (((r.flags & 4u) != 0u) ? PtDecodeSrgb(base.rgb) : base.rgb);
    o.normal = float3(0, 0, 1);
    if ((mode & PT_EVAL_NORMAL) != 0u && r.normalTexture != NO_TEXTURE)
    {
        o.normal = (r.flags & 1u) != 0u ? PtTriplanarNormal(i, r.normalTexture, r.uvScaleOffset.x)
                                        : normalize(PtSample(i, r.normalTexture, uv).xyz * 2.0 - 1.0);
        o.normal.xy *= max(r.effects.x, 0.0);
        o.normal = normalize(o.normal);
    }
    const float height = (mode & PT_EVAL_HEIGHT) != 0u && r.heightTexture != NO_TEXTURE ? PtMaterialMap(i, r, r.heightTexture, uv).r : 0.5;
    o.height = r.heightTexture == NO_TEXTURE ? 0.0 : height;
    if ((mode & PT_EVAL_NORMAL) != 0u && i.rayKind != 0u && r.heightTexture != NO_TEXTURE && r.effects.y > 1e-5 &&
        (r.flags & 1u) == 0u)
    {
        uint width, heightPixels, levels;
        textures[NonUniformResourceIndex(r.heightTexture)].GetDimensions(0, width, heightPixels, levels);
        const float2 texel = 1.0 / max(float2(width, heightPixels), 1.0);
        const float heightU = PtSample(i, r.heightTexture, uv + float2(texel.x, 0.0)).r;
        const float heightV = PtSample(i, r.heightTexture, uv + float2(0.0, texel.y)).r;
        o.normal.xy += clamp(float2(height - heightU, height - heightV) * r.effects.y * float2(width, heightPixels), -4.0, 4.0);
        o.normal = normalize(o.normal);
    }
    const bool pbr = (mode & PT_EVAL_PBR) != 0u;
    o.roughness = saturate(r.factors.x * (pbr ? PtMaterialMap(i, r, r.roughnessTexture, uv).r : 1.0));
    o.metallic = saturate(r.factors.y * (pbr ? PtMaterialMap(i, r, r.metallicTexture, uv).r : 1.0));
    const float opacity = (mode & PT_EVAL_OPACITY) != 0u && r.opacityTexture != NO_TEXTURE ? PtMaterialMap(i, r, r.opacityTexture, uv).r : base.a;
    o.opacity = saturate(r.factors.z * opacity);
    float3 emissionTexel = 1.0;
    if ((mode & PT_EVAL_EMISSIVE) != 0u && r.emissiveTexture != NO_TEXTURE)
    {
        emissionTexel = PtMaterialMap(i, r, r.emissiveTexture, uv).rgb;
        if ((r.flags & 8u) != 0u)
            emissionTexel = PtDecodeSrgb(emissionTexel);
    }
    o.emissive = (mode & PT_EVAL_EMISSIVE) != 0u ? r.emissive.rgb * emissionTexel : 0.0;
    o.transmission = r.type == PT_MATERIAL_WATER ? 1.0 : saturate(r.effects.z);
    o.specular = max(r.effects.w, 0.0);
    if (r.customFunction != 0u)
        PtCustomMaterial(r.customFunction, i, o);
    return o;
}

#include "pt_material_custom.hlsli"

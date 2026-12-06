// Pass 1: Primary ray visibility, ray-cone texture LOD, PBR material derivation,
// octahedral normals, ApproximateBRDF specular albedo, 2.5D motion vectors, and depth buffers.

#include "pt_shared.hlsli"

float TextureLod(uint textureIndex, float uvFootprint)
{
    if (textureIndex == NO_TEXTURE)
        return 0.0;
    uint width, height, levels;
    textures[NonUniformResourceIndex(textureIndex)].GetDimensions(0, width, height, levels);
    return max(0.0, log2(max(1e-8, uvFootprint * sqrt(float(width) * float(height)))));
}

bool BuildTangentFrame(float2 uv0, float2 uv1, float2 uv2, float3 e1, float3 e2, float det, float3 normal,
                       out float3 tangent, out float3 bitangent)
{
    tangent = float3(1, 0, 0);
    bitangent = float3(0, 1, 0);
    if (abs(det) < 1e-12)
        return false;
    const float2 duv1 = uv1 - uv0;
    const float2 duv2 = uv2 - uv0;
    const float s = det >= 0.0 ? 1.0 : -1.0;
    const float3 du = (e1 * duv2.y - e2 * duv1.y) * s;
    const float3 dv = (e2 * duv1.x - e1 * duv2.x) * s;
    const float3 projected = du - normal * dot(normal, du);
    if (dot(projected, projected) < 1e-12)
        return false;
    tangent = normalize(projected);
    const float3 b = cross(normal, tangent);
    const float handedness = dot(b, dv) >= 0.0 ? 1.0 : -1.0;
    bitangent = b * handedness;
    return true;
}

float SampleHeight(uint heightTexture, float2 uv, float lod)
{
    const float4 h = textures[NonUniformResourceIndex(heightTexture)].SampleLevel(linearWrap, uv, lod);
    // Works for both L8/DXT1/RGB (a == 1, r == height) and A8 (r == 1, a == height)
    return min(h.r, h.a);
}

// Adaptive steep parallax relief mapping (4 steps close, 2 mid, 0 far) matching SCCT SM3 heightmap depth
float2 ApplyParallax(uint heightTexture, float heightScale, float2 baseUv, float3 V,
                     float3 tangent, float3 bitangent, float3 normal, float footprint, out float outHeight, out float outLod)
{
    outHeight = 1.0;
    outLod = 4.0;
    if (heightTexture == NO_TEXTURE || heightScale <= 1e-5)
        return baseUv;

    const float lod = max(TextureLod(heightTexture, footprint) - 0.5, 0.0);
    outLod = lod;
    const float fade = saturate(1.0 - lod * 0.32);
    if (fade <= 0.08)
        return baseUv;

    const float3 Vts = float3(dot(V, tangent), dot(V, bitangent), max(dot(V, normal), 0.30));
    const float2 maxOffset = (Vts.xy / Vts.z) * (heightScale * fade);

    const uint steps = (lod < 1.35) ? 4u : 2u;
    const float layerStep = 1.0 / float(steps);
    const float2 deltaUv = maxOffset * layerStep;

    float2 curUv = baseUv + maxOffset * 0.5;
    float curLayer = 0.0;
    float curHeight = SampleHeight(heightTexture, curUv, lod);
    float curDepth = 1.0 - curHeight;

    for (uint i = 0; i < steps; ++i)
    {
        if (curLayer >= curDepth)
            break;
        curUv -= deltaUv;
        curLayer += layerStep;
        curHeight = SampleHeight(heightTexture, curUv, lod);
        curDepth = 1.0 - curHeight;
    }

    const float2 prevUv = curUv + deltaUv;
    const float prevHeight = SampleHeight(heightTexture, prevUv, lod);
    const float afterDepth = curDepth - curLayer;
    const float beforeDepth = (1.0 - prevHeight) - (curLayer - layerStep);
    const float weight = saturate(afterDepth / max(afterDepth - beforeDepth, 1e-4));
    outHeight = lerp(curHeight, prevHeight, weight);
    return lerp(curUv, prevUv, weight);
}

// Smoothly bends a shading normal back into the visible hemisphere instead of collapsing it to the flat geometric normal
float3 VisibleNormal(float3 mapped, float3 face, float3 incoming)
{
    const float NoF = dot(mapped, face);
    if (NoF < 0.05)
        mapped = normalize(mapped + face * (0.05 - NoF));
    const float NoV = dot(mapped, -incoming);
    if (NoV < 0.03)
        mapped = normalize(mapped + (-incoming) * (0.03 - NoV));
    return mapped;
}

float3 ShadingNormal(InstanceRecord inst, float2 uv, float3 tangent, float3 bitangent, bool hasFrame,
                     float3 normal, float3 face, float3 incoming, float footprint, float centerHeight, float heightLod, out float4 normalSample)
{
    normalSample = float4(0.5, 0.5, 1.0, 1.0);
    if (!hasFrame)
        return normal;

    float3 ts = float3(0, 0, 1);
    bool haveNormal = false;
    const float nStrength = max(inst.normalStrength, 0.0);

    if (inst.normalTexture != NO_TEXTURE)
    {
        const float nLod = max(TextureLod(inst.normalTexture, footprint) - 1.0, 0.0);
        normalSample = textures[NonUniformResourceIndex(inst.normalTexture)].SampleLevel(linearWrap, uv, nLod);
        ts = (inst.flags & INST_FLAG_SIGNED_NORMAL) != 0 ? normalSample.xyz : (normalSample.xyz * 2.0 - 1.0);
        if ((inst.flags & INST_FLAG_TWO_CHANNEL_NORMAL) != 0 || abs(ts.z) < 1e-4)
            ts.z = sqrt(saturate(1.0 - dot(ts.xy, ts.xy)));
        ts.xy *= nStrength;
        haveNormal = true;
    }

    if (inst.heightTexture != NO_TEXTURE && inst.heightScale > 1e-5 && heightLod < 2.2)
    {
        // Fast 2-tap forward difference reusing centerHeight from ApplyParallax
        uint w, h, levels;
        textures[NonUniformResourceIndex(inst.heightTexture)].GetDimensions(0, w, h, levels);
        const float2 texel = 1.0 / max(float2(w, h), 1.0);
        const float hR = SampleHeight(inst.heightTexture, uv + float2(texel.x, 0.0), heightLod);
        const float hU = SampleHeight(inst.heightTexture, uv + float2(0.0, texel.y), heightLod);
        const float bumpStrength = (haveNormal ? 1.45 : 4.5) * nStrength * saturate(1.0 - heightLod * 0.4);
        ts.xy += float2((centerHeight - hR) * bumpStrength, (centerHeight - hU) * bumpStrength);
        haveNormal = true;
    }

    if (!haveNormal)
        return normal;

    const float3 mapped = tangent * ts.x + bitangent * ts.y + normal * max(ts.z, 0.08);
    if (dot(mapped, mapped) < 1e-10)
        return normal;
    return VisibleNormal(normalize(mapped), face, incoming);
}


// The game's unlit surface colour and reflection strength at the primary ray's sample position, when its world
// shaders drew the pixel. SCCT shades in gamma space, so the colour is decoded like the sRGB texture views the tracer
// samples. reflection is the strength of the cubemap reflection the game adds there, or -1 without that layer.
bool RasterSurface(uint2 pixel, out float3 albedo, out float reflection, out int3 texel)
{
    albedo = 0.0;
    reflection = -1.0;
    texel = 0;
    if ((lightGridSide & FLAG_RASTER_ALBEDO) == 0u)
        return false;
    texel = RasterTexel(pixel);
    const float4 raster = rasterAlbedo.Load(texel);
    if (raster.a <= 1.0 / 255.0)
        return false;
    const float3 c = saturate(raster.rgb);
    albedo = select(c <= 0.04045, c / 12.92, pow((c + 0.055) / 1.055, 2.4));
    if ((lightGridSide & FLAG_RASTER_REFLECTION) != 0u)
    {
        const float3 r = max(rasterReflection.Load(texel).rgb, 0.0);
        reflection = saturate(max(r.r, max(r.g, r.b)));
    }
    return true;
}

float SelectChannel(float4 v, uint ch)
{
    if (ch == 0) return v.r;
    if (ch == 1) return v.g;
    if (ch == 2) return v.b;
    return v.a;
}

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;

    const uint2 pixel = id.xy;
    // Apply inverse projection jitter offset so rays match FSR/DLSS projection jitter convention
    const float3 rayView = normalize(ViewRay(float2(pixel) - jitter));
    const float3 primaryDir = normalize(mul(float4(rayView, 0.0), viewToWorld).xyz);
    const bool isCenterPixel = all(pixel == (renderSize / 2u));

    float3 rayOrig = cameraPos;
    float3 rayDir  = primaryDir;
    // 0x01 opaque/masked + 0x04 translucent water/glass/bottles, unless the game draws those itself
    uint   traceMask = (lightGridSide & FLAG_GAME_TRANSLUCENCY) != 0u ? 0x01 : 0x05;

    bool   passedTrans  = false;
    bool   transIsWater = false;
    float  transOpacity = 0.0;
    float  transRough   = 0.02;
    float  transMetal   = 0.0;
    float  transEnvRefl = 0.0;
    float3 transNormal  = float3(0, 0, 1);
    float3 transTint    = float3(1, 1, 1);
    float3 transHitPos  = float3(0, 0, 0);
    float3 transAlbedo  = float3(0, 0, 0);
    float  transT       = 0.0;

    // Single-RayQuery 2-layer loop: layer 0 can hit water/glass (recording F8 pick + refracting 0.05cm forward),
    // layer 1 hits the real underwater floor or objects behind glass at full primary resolution!
    for (int layer = 0; layer < 2; ++layer)
    {
        const Hit h = TraceClosestMask(rayOrig, rayDir, FAR_RAY, traceMask);
        if (!h.hit)
        {
            if (!passedTrans)
            {
                if (isCenterPixel)
                    pickOut.Store4(0, uint4(0xFFFFFFFFu, 0u, 0u, 0u));
                screen[S_LINEAR_DEPTH][pixel]          = float4(0, 0, 0, 0);
                screen[S_DEVICE_DEPTH][pixel]          = float4(1, 0, 0, 0);
                screen[S_MOTION_VECTORS][pixel]        = float4(0, 0, 0, 0);
                screen[S_NORMALS_OCT_ROUGH_MAT][pixel] = float4(0.5, 0.5, 1.0, 0.0);
                screen[S_WORLD_NORMALS_ROUGH][pixel]   = float4(0, 0, 1, 1.0);
                screen[S_DIFFUSE_ALBEDO][pixel]        = float4(0, 0, 0, 0);
                screen[S_SPECULAR_ALBEDO][pixel]       = float4(0, 0, 0, 0);
                screen[S_EMISSIVE][pixel]              = float4(0, 0, 0, 0);
                screen[S_HIT_POS][pixel]               = float4(0, 0, 0, 0);
                screen[S_FACE_NORM][pixel]             = float4(0, 0, 0, 0);
                screen[S_F0][pixel]                    = float4(0, 0, 0, 0);
                return;
            }

            // Refracted ray through window/water missed all geometry -> open night sky behind glass
            const float3 viewPos = mul(float4(transHitPos, 1.0), worldToView).xyz;
            const float linearDepth = max(viewPos.z, 1e-4);
            const float4 curClip = mul(float4(viewPos, 1.0), viewToClip);
            const float deviceDepth = saturate(curClip.z / max(curClip.w, 1e-6));
            const float3 wF0 = lerp(lerp(0.022, 0.055, saturate(transEnvRefl)).xxx, transTint, transMetal);
            const float NoV = saturate(dot(transNormal, -primaryDir));
            const float3 specAlb = ApproximateBRDF(wF0, transRough * transRough, NoV);
            const float skyT = saturate(rayDir.z * 0.5 + 0.5);
            const float3 skyCol = lerp(skyHorizon, skyZenith, pow(skyT, 0.65)) * transTint * (1.0 - max(specAlb.r, max(specAlb.g, specAlb.b)));

            screen[S_LINEAR_DEPTH][pixel]          = float4(linearDepth, 0, 0, 0);
            screen[S_DEVICE_DEPTH][pixel]          = float4(deviceDepth, 0, 0, 0);
            screen[S_MOTION_VECTORS][pixel]        = float4(0, 0, 0, 0);
            screen[S_NORMALS_OCT_ROUGH_MAT][pixel] = float4(NormalToOctahedronUv(transNormal), transRough, 2.0 / 3.0);
            screen[S_WORLD_NORMALS_ROUGH][pixel]   = float4(transNormal, transRough);
            screen[S_DIFFUSE_ALBEDO][pixel]        = float4(0, 0, 0, 1.0);
            screen[S_SPECULAR_ALBEDO][pixel]       = float4(specAlb, transMetal);
            screen[S_EMISSIVE][pixel]              = float4(skyCol, 0.0);
            screen[S_HIT_POS][pixel]               = float4(transHitPos, 0.0);
            screen[S_FACE_NORM][pixel]             = float4(transNormal, 1.0);
            screen[S_F0][pixel]                    = float4(wF0, 1.0);
            return;
        }

        const InstanceRecord inst = instances[h.instance];
        const Triangle t = LoadTriangle(inst, h.primitive, h.bary);
        const float3x3 rotation = (float3x3)h.objectToWorld;

        const float3 e1 = mul(rotation, t.p1 - t.p0);
        const float3 e2 = mul(rotation, t.p2 - t.p0);
        const float3 cross12 = cross(e1, e2);
        const float worldArea = length(cross12);
        float3 face = worldArea > 1e-12 ? cross12 / worldArea : -rayDir;
        if (dot(face, rayDir) > 0.0)
            face = -face;

        const float3 transformedNormal = mul(t.n, h.worldToObject);
        float3 n = dot(transformedNormal, transformedNormal) > 1e-12 ? normalize(transformedNormal) : face;
        if (dot(n, face) < 0.0)
            n = -n;

        const float2 d1 = t.uv1 - t.uv0;
        const float2 d2 = t.uv2 - t.uv0;
        const float det = d1.x * d2.y - d2.x * d1.y;
        const float2 nd1 = t.nUv1 - t.nUv0;
        const float2 nd2 = t.nUv2 - t.nUv0;
        const float ndet = nd1.x * nd2.y - nd2.x * nd1.y;
        const float totalT = transT + h.t;
        const float coneWidth = totalT * pixelSpread;
        const float grazing = sqrt(max(abs(dot(face, rayDir)), 0.12));
        const float footprint = coneWidth * sqrt(abs(det) / max(worldArea, 1e-12)) / grazing;
        const float nFootprint = coneWidth * sqrt(abs(ndet) / max(worldArea, 1e-12)) / grazing;

        float3 tangent, bitangent;
        const bool hasFrame = BuildTangentFrame(t.nUv0, t.nUv1, t.nUv2, e1, e2, ndet, n, tangent, bitangent);
        const float3 V = -rayDir;
        float parallaxHeight = 1.0;
        float parallaxLod = 4.0;
        const float2 nUv = hasFrame
            ? ApplyParallax(inst.heightTexture, inst.heightScale, t.nUv, V, tangent, bitangent, n, nFootprint, parallaxHeight, parallaxLod)
            : t.nUv;
        const float2 uv = t.uv + (nUv - t.nUv);

        float4 normalSample;
        n = ShadingNormal(inst, nUv, tangent, bitangent, hasFrame, n, face, rayDir, nFootprint, parallaxHeight, parallaxLod, normalSample);

        const float lod = TextureLod(inst.texture, footprint);
        float3 baseColor = saturate(SampleAlbedo(inst, uv, max(lod, 0.0)).rgb);
        if (inst.heightTexture != NO_TEXTURE && inst.heightScale > 1e-5)
            baseColor *= lerp(0.68, 1.0, parallaxHeight);

        const float3 localPos = t.p0 + (t.p1 - t.p0) * h.bary.x + (t.p2 - t.p0) * h.bary.y;
        const float3 hitPos = mul(h.objectToWorld, float4(t.p0, 1.0)) + e1 * h.bary.x + e2 * h.bary.y;

        // Specular mask & shininess extraction from SCCT material
        float specMask = inst.specularStrength;
        if (inst.specularMaskScale != 0.0)
        {
            if (inst.specularChannel == 3 && inst.normalTexture != NO_TEXTURE)
            {
                specMask += inst.specularMaskScale * normalSample.a;
            }
            else if (inst.specularTexture != NO_TEXTURE)
            {
                const float4 sm = textures[NonUniformResourceIndex(inst.specularTexture)]
                    .SampleLevel(linearWrap, uv, TextureLod(inst.specularTexture, footprint));
                specMask += inst.specularMaskScale * SelectChannel(sm, inst.specularChannel);
            }
        }
        specMask = saturate(specMask);

        float exponent = inst.specularExponent;
        if (inst.specularExponentScale != 0.0 && inst.normalTexture != NO_TEXTURE)
            exponent += inst.specularExponentScale * normalSample.a;

        // Behind water or glass the raster data belongs to the translucent surface, not this hit
        float3 raster;
        float rasterRefl;
        int3 rasterTexel;
        const bool rasterHit = !passedTrans && RasterSurface(pixel, raster, rasterRefl, rasterTexel);
        // The normal, specular mask and exponent the game's world shaders light this pixel with
        if (rasterHit && (lightGridSide & FLAG_RASTER_SURFACE) != 0u)
        {
            const float4 surface = rasterSpecular.Load(rasterTexel);
            const float3 shading = rasterNormal.Load(rasterTexel).xyz;
            if (dot(shading, shading) > 0.25)
                n = VisibleNormal(normalize(shading), face, rayDir);
            if (surface.a > 0.5)
            {
                specMask = saturate(surface.r);
                exponent = surface.g;
            }
        }

        float roughness;
        float metallic;
        float3 F0;
        const float envRefl = rasterHit && rasterRefl >= 0.0 ? rasterRefl : saturate(inst.envReflectivity);
        const float wet = saturate(inst.wetness);
        {
            const ScctSpec spec = ScctSpecular(inst, specMask, exponent, envRefl, wet);
            roughness = spec.roughness;
            metallic = spec.metallic;
            F0 = spec.F0;
        }
        // The game's surfaces have no metal: the whole colour is diffuse, as the world shaders light it
        if (rasterHit)
            metallic = 0.0;
        const float3 albedo = rasterHit ? raster : baseColor;

        const bool isTranslucent = (inst.flags & INST_FLAG_TRANSLUCENT) != 0u;
        const bool isWater = (inst.flags & INST_FLAG_WATER) != 0u;
        // Mostly opaque glass (tinted or frosted window panes) reads as a coloured reflective surface in SCCT
        const bool solidGlass = isTranslucent && !isWater && inst.tint.a >= 0.5;
        if (solidGlass && inst.roughnessOverride < 0.0)
            roughness = min(roughness, 0.06);

        // Layer 0 hit a water surface or glass bottle/window: pick it for F8, refract, and trace to the opaque scene behind!
        if (layer == 0 && isTranslucent && !solidGlass)
        {
            if (inst.roughnessOverride < 0.0)
                roughness = min(roughness, 0.02);
            if (inst.metallicOverride < 0.0)
                metallic = 0.0;

            if (isCenterPixel)
                pickOut.Store4(0, uint4(h.instance, asuint(roughness), asuint(metallic), asuint(envRefl)));

            float3 surfN = n;
            if (isWater)
            {
                // Subtle animated water micro-ripples for living refraction & reflection even on flat water planes
                const float tAnim = float(frameIndex) * 0.035;
                const float rx = sin(hitPos.x * 0.11 + tAnim) * cos(hitPos.y * 0.09 - tAnim * 0.7)
                               + 0.5 * sin(hitPos.x * 0.27 - hitPos.y * 0.23 + tAnim * 1.3);
                const float ry = cos(hitPos.x * 0.10 - tAnim * 0.8) * sin(hitPos.y * 0.13 + tAnim * 0.6)
                               + 0.5 * cos(hitPos.x * 0.24 + hitPos.y * 0.29 - tAnim * 1.1);
                surfN = normalize(surfN + float3(rx, ry, 0.0) * 0.032);
            }

            passedTrans  = true;
            transIsWater = isWater;
            transOpacity = clamp(inst.tint.a, 0.06, 0.85);
            transRough   = roughness;
            transMetal   = metallic;
            transEnvRefl = envRefl;
            transNormal  = surfN;
            transTint    = isWater ? lerp(float3(0.85, 0.92, 0.90), max(baseColor, float3(0.30, 0.35, 0.35)), 0.25)
                                   : lerp(float3(0.95, 0.96, 0.96), max(baseColor, float3(0.20, 0.25, 0.22)), transOpacity * 0.5);
            transHitPos  = hitPos;
            transT       = h.t;
            transAlbedo  = baseColor;

            // Water bends the ray (Snell, IOR 1.333). Glass panes, domes and bottles are thin shells: entry and exit
            // refraction cancel out, so the view ray continues straight through without distorting what is behind.
            if (isWater)
            {
                const float3 refr = refract(rayDir, surfN, 1.0 / 1.333);
                rayDir = (dot(refr, refr) > 1e-4) ? normalize(lerp(rayDir, normalize(refr), 0.65)) : rayDir;
            }
            rayOrig = hitPos + rayDir * 0.05;
            traceMask = 0x01; // Opaque/masked geometry only behind the water/glass
            continue;
        }

        if (!passedTrans && isCenterPixel)
            pickOut.Store4(0, uint4(h.instance, asuint(roughness), asuint(metallic), asuint(envRefl)));

        float3 diffuseAlbedo = albedo * (1.0 - metallic);
        const float NoV = saturate(dot(n, V));
        float3 specularAlbedo = ApproximateBRDF(F0, roughness * roughness, NoV);

        // Emissive: base emissive + HDR glow mask texture
        float3 emissive = rasterHit ? 0.0 : max(inst.emissive, 0.0);
        if (!rasterHit && inst.emissiveMaskScale > 0.0 && inst.emissiveTexture != NO_TEXTURE)
        {
            const float4 emTex = textures[NonUniformResourceIndex(inst.emissiveTexture)]
                .SampleLevel(linearWrap, uv, TextureLod(inst.emissiveTexture, footprint));
            const float mask = max(emTex.b, emTex.r);
            emissive += mask * inst.emissiveMaskScale * max(baseColor, float3(0.25, 0.25, 0.25));
        }

        float3 outNormal = n;
        float  outRough  = roughness;
        float  outMetal  = metallic;
        float  transReflDist = 0.0;
        uint   outMatType = inst.materialType;

        if (passedTrans)
        {
            // h.t is the exact refracted ray distance from the water/glass surface to the underwater floor or object behind!
            const float depthThrough = h.t;
            // Water tapers smoothly from 0% at the shoreline (0cm) to 100% at ~24cm depth -> seamless wet edge, zero hard border!
            const float shoreFade = transIsWater ? smoothstep(0.0, 24.0, depthThrough) : clamp(max(transOpacity, 0.35), 0.35, 1.0);
            // Beer-Lambert water/glass depth tint (crystal clear in shallow puddles, rich subtle cave teal in deeper water)
            const float3 absorb = transIsWater
                ? lerp(float3(1, 1, 1), exp(-min(depthThrough, 350.0) * float3(0.006, 0.0035, 0.0030)) * transTint, shoreFade)
                : lerp(float3(1, 1, 1), transTint, transOpacity * 0.48);

            const float3 wF0 = lerp(lerp(0.022, 0.055, saturate(transEnvRefl)).xxx, transTint, transMetal);
            const float wNoV = saturate(dot(transNormal, -primaryDir));
            const float3 wSpecAlb = ApproximateBRDF(wF0, transRough * transRough, wNoV) * shoreFade;

            // Keep razor-sharp refracted underwater floor/behind-glass albedo while attenuating by Fresnel reflection + Beer-Lambert
            diffuseAlbedo = diffuseAlbedo * absorb * saturate(1.0 - max(wSpecAlb.r, max(wSpecAlb.g, wSpecAlb.b)));
            // Thin glass shows its own colour in proportion to its authored opacity
            if (!transIsWater)
                diffuseAlbedo = lerp(diffuseAlbedo, transAlbedo, transOpacity);
            // Blend surface reflection properties smoothly using shoreFade so shallow water edges vanish seamlessly
            specularAlbedo = lerp(specularAlbedo, max(specularAlbedo, wSpecAlb * 1.45), shoreFade);
            F0        = lerp(F0, wF0, shoreFade);
            outRough  = lerp(outRough, transRough, shoreFade);
            outMetal  = lerp(outMetal, transMetal, shoreFade);
            outNormal = normalize(lerp(n, transNormal, shoreFade * 0.85));
            transReflDist = (shoreFade > 0.02) ? depthThrough : 0.0;
            if (shoreFade > 0.25)
                outMatType = 2u;
        }

        // World hit position & view-space depth
        const float3 viewPos = mul(float4(hitPos, 1.0), worldToView).xyz;
        const float linearDepth = max(viewPos.z, 1e-4);

        const float4 curClip = mul(float4(viewPos, 1.0), viewToClip);
        const float deviceDepth = saturate(curClip.z / max(curClip.w, 1e-6));

        float4 motion = float4(0, 0, 0, 0);
        if (historyValid != 0 && curClip.w > 1e-5)
        {
            const float2 curUV = float2(curClip.x / curClip.w * 0.5 + 0.5, 0.5 - curClip.y / curClip.w * 0.5);
            const float3 prevWorldPos = float3(
                dot(inst.prevObjRow0, float4(localPos, 1.0)),
                dot(inst.prevObjRow1, float4(localPos, 1.0)),
                dot(inst.prevObjRow2, float4(localPos, 1.0)));
            const float3 prevView = mul(float4(prevWorldPos, 1.0), prevWorldToView).xyz;
            const float4 prevClip = mul(float4(prevView, 1.0), prevViewToClip);
            if (prevView.z > 0.01 && prevClip.w > 1e-5)
            {
                const float2 prevUV = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5);
                motion = float4(prevUV - curUV, prevView.z - linearDepth, 0.0);
            }
        }

        const float2 octNormal = NormalToOctahedronUv(outNormal);
        const float matFrac = float(min(outMatType, 3u)) / 3.0;

        screen[S_LINEAR_DEPTH][pixel]          = float4(linearDepth, 0, 0, 0);
        screen[S_DEVICE_DEPTH][pixel]          = float4(deviceDepth, 0, 0, 0);
        screen[S_MOTION_VECTORS][pixel]        = motion;
        screen[S_NORMALS_OCT_ROUGH_MAT][pixel] = float4(octNormal, outRough, matFrac);
        screen[S_WORLD_NORMALS_ROUGH][pixel]   = float4(outNormal, outRough);
        screen[S_DIFFUSE_ALBEDO][pixel]        = float4(diffuseAlbedo, 1.0);
        screen[S_SPECULAR_ALBEDO][pixel]       = float4(specularAlbedo, outMetal);
        screen[S_EMISSIVE][pixel]              = float4(emissive, transReflDist);
        screen[S_HIT_POS][pixel]               = float4(hitPos, PackGameSpecular(specMask, exponent));
        screen[S_FACE_NORM][pixel]             = float4(face, float(inst.receiverMask | (rasterHit ? RECEIVER_RASTER : 0u)));
        screen[S_F0][pixel]                    = float4(F0, wet);
        return;
    }
}

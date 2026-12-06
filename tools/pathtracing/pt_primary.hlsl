// Pass 1: Primary ray visibility, ray-cone texture LOD, PBR material derivation,
// octahedral normals, ApproximateBRDF specular albedo, 2.5D motion vectors, and depth buffers.

#include "pt_bounce.hlsli"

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

// ---------------------------------------------------------------------------------------------------------------------
// Glass and water, traced (PathTracingNativeWaterGlass = 0). SCCT draws a glass surface over what is behind it as
//   behind * (1 - alpha) + alpha * coat, then adds its environment pass: reflection * envColour * Fresnel,
// all in gamma space (pt_capture.cpp GlassPass): coat = texture * material colour * lighting, alpha = texture.a *
// opacity. Here the lighting is the traced lights' game terms with a shadow ray to each, the reflection a traced mirror
// ray lit the same way: exact, so neither needs the denoiser. The denoiser gets the surface behind, and the
// reconstructor's compose pass (reconstruct_compose.hlsl) lays the glass over it in the game's gamma space:
// S_EMISSIVE rgb = the overlay of the glass in front (gamma units), a = 1 + the share of the surface behind that shows
// through it; a = 0 where no glass is in front, rgb then the surface's own emission.

#define GLASS_LAYERS 3
#define COPLANAR_GLASS 0.5   // Unreal units along the ray: glass this close to a surface lies on it
// Water darkens what is under it with depth (Beer-Lambert): at its reference depth it lets WATER_DEEP times its colour
// through, and the ground it soaks is darker still (WET_GROUND: water fills its pores, it scatters less light)
#define WATER_DEEP      0.6
#define WET_GROUND      0.55
#define SCX_WATER_DEPTH 200.0  // Unreal units: SCX water (pools, the sea)
#define PUDDLE_DEPTH    4.0    // a puddle (water drawn with the glass shaders) where it is wettest
// What a mirror ray off glass or water sees (linear radiance), the surface it hits lit as GameLighting lights
float3 MirrorRadiance(float3 pos, float3 n, float3 R)
{
    const Hit h = TraceClosestMask(RayOffset(pos, n), R, FAR_RAY, MASK_SECONDARY);
    if (!h.hit)
        return SkyRay(R);
    const BounceHit bh = ShadeBounce(h, R);
    return bh.emissive + GameToLinear(LinearToGame(bh.albedo) * GameLighting(bh.position, bh.normal, bh.receiverMask, false));
}

// The render pixel a point lies on (its ray: pixel - jitter, ViewRay), or the fallback off screen
uint2 ProjectToPixel(float3 worldPos, uint2 fallback)
{
    const float3 viewPos = mul(float4(worldPos, 1.0), worldToView).xyz;
    const float4 clip = mul(float4(viewPos, 1.0), viewToClip);
    if (viewPos.z <= 0.01 || clip.w <= 1e-5)
        return fallback;
    const float2 at = float2(clip.x / clip.w * 0.5 + 0.5, 0.5 - clip.y / clip.w * 0.5) * float2(renderSize) + jitter;
    if (any(at < 0.0) || any(at >= float2(renderSize)))
        return fallback;
    return uint2(at);
}

float4 MotionVector(InstanceRecord inst, float3 localPos, float3 viewPos)
{
    const float4 curClip = mul(float4(viewPos, 1.0), viewToClip);
    if (historyValid == 0 || curClip.w <= 1e-5)
        return 0.0;
    const float2 curUV = float2(curClip.x / curClip.w * 0.5 + 0.5, 0.5 - curClip.y / curClip.w * 0.5);
    const float3 prevWorldPos = float3(
        dot(inst.prevObjRow0, float4(localPos, 1.0)),
        dot(inst.prevObjRow1, float4(localPos, 1.0)),
        dot(inst.prevObjRow2, float4(localPos, 1.0)));
    const float3 prevView = mul(float4(prevWorldPos, 1.0), prevWorldToView).xyz;
    const float4 prevClip = mul(float4(prevView, 1.0), prevViewToClip);
    if (prevView.z <= 0.01 || prevClip.w <= 1e-5)
        return 0.0;
    const float2 prevUV = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5);
    return float4(prevUV - curUV, prevView.z - max(viewPos.z, 1e-4), 0.0);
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
    // 0x01 opaque/masked + 0x04 glass and water, unless the game draws those itself
    const bool tracedTranslucency = (lightGridSide & FLAG_GAME_TRANSLUCENCY) == 0u;
    uint traceMask = tracedTranslucency ? 0x05 : 0x01;

    // The glass and water in front of the surface: what they add (gamma units) and the share of it they let through
    float  glassT = 1.0;
    float3 glassOverlay = 0.0;
    bool   inFront = false;
    bool   refracted = false;      // through water: the raster layers do not show the surface behind
    float  travelled = 0.0;        // ray length to this hit, for texture LOD
    bool   waterAbove = false;     // the last surface passed was water: its depth darkens and tints what is under it
    float3 waterColour = 1.0;      // its hue: what deep water of it absorbs least (WaterAbsorption)
    float  waterDepth = 0.0;       // a puddle's depth where its ground lies flush with it (its wetness); else 0
    float  waterRefDepth = SCX_WATER_DEPTH;
    float  waterMaxDepth = 350.0;
    float  waterWet = 0.0;         // how soaked the ground under it is
    float3 puddleGround = 0.0;     // a puddle: its ground at its depth along the bent ray (ProjectToPixel)
    // The first of them, for the G-buffer where nothing is behind them
    float3 frontPos = 0.0, frontNormal = float3(0, 0, 1), frontLocal = 0.0;
    uint   frontInstance = 0;

    // Glass the game lays flush on a surface (puddles): drawn after it with a less-or-equal depth test, so on top of it.
    // A ray meeting such a surface looks for glass about that distance, and the surface waits behind the glass.
    Hit behindGlass = (Hit)0;

    for (int layer = 0; layer <= GLASS_LAYERS; ++layer)
    {
        Hit h;
        if (behindGlass.hit)
        {
            h = behindGlass;
            behindGlass.hit = false;
        }
        else
        {
            h = TraceClosestMask(rayOrig, rayDir, FAR_RAY, traceMask);
            if (h.hit && (traceMask & 0x04u) != 0u && (instances[h.instance].flags & INST_FLAG_TRANSLUCENT) == 0u)
            {
                const float window = COPLANAR_GLASS + h.t * 1e-3;
                const Hit g = TraceClosestRange(rayOrig, rayDir, max(h.t - window, 0.0), h.t + window, 0x04u);
                if (g.hit)
                {
                    behindGlass = h;
                    behindGlass.t = max(h.t - g.t, 0.0);
                    h = g;
                }
            }
        }
        if (!h.hit)
        {
            if (!inFront)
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

            // Open sky behind the glass or water: the G-buffer is the front surface's, the overlay what the glass adds.
            // The game draws its sky zone after the composite; the glass is laid over that sky afterwards with the share
            // of it the glass lets through (emissive.a = 3 + that share: composite.hlsl TransferGlassOverSky).
            const bool gameSky = !refracted;
            if (!gameSky)
                glassOverlay += glassT * LinearToGame(SkyRay(rayDir));
            const float3 viewPos = mul(float4(frontPos, 1.0), worldToView).xyz;
            const float4 clip = mul(float4(viewPos, 1.0), viewToClip);
            screen[S_LINEAR_DEPTH][pixel]          = float4(max(viewPos.z, 1e-4), 0, 0, 0);
            screen[S_DEVICE_DEPTH][pixel]          = float4(saturate(clip.z / max(clip.w, 1e-6)), 0, 0, 0);
            screen[S_MOTION_VECTORS][pixel]        = MotionVector(instances[frontInstance], frontLocal, viewPos);
            screen[S_NORMALS_OCT_ROUGH_MAT][pixel] = float4(NormalToOctahedronUv(frontNormal), 0.05, 2.0 / 3.0);
            screen[S_WORLD_NORMALS_ROUGH][pixel]   = float4(frontNormal, 0.05);
            screen[S_DIFFUSE_ALBEDO][pixel]        = float4(0, 0, 0, 1.0);
            screen[S_SPECULAR_ALBEDO][pixel]       = float4(0, 0, 0, 0);
            screen[S_EMISSIVE][pixel]              = float4(glassOverlay, gameSky ? 3.0 + glassT : 1.0);
            screen[S_HIT_POS][pixel]               = float4(frontPos, 0.0);
            screen[S_FACE_NORM][pixel]             = float4(frontNormal, 1.0);
            screen[S_F0][pixel]                    = float4(0, 0, 0, 0);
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
        const float3 vertexNormal = n;

        const float2 d1 = t.uv1 - t.uv0;
        const float2 d2 = t.uv2 - t.uv0;
        const float det = d1.x * d2.y - d2.x * d1.y;
        const float2 nd1 = t.nUv1 - t.nUv0;
        const float2 nd2 = t.nUv2 - t.nUv0;
        const float ndet = nd1.x * nd2.y - nd2.x * nd1.y;
        const float totalT = travelled + h.t;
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
        const float4 texel = SampleAlbedo(inst, uv, max(lod, 0.0));
        float3 baseColor = saturate(texel.rgb);
        if (inst.heightTexture != NO_TEXTURE && inst.heightScale > 1e-5)
            baseColor *= lerp(0.68, 1.0, parallaxHeight);

        const float3 localPos = t.p0 + (t.p1 - t.p0) * h.bary.x + (t.p2 - t.p0) * h.bary.y;
        const float3 hitPos = mul(h.objectToWorld, float4(t.p0, 1.0)) + e1 * h.bary.x + e2 * h.bary.y;

        const bool isTranslucent = (inst.flags & INST_FLAG_TRANSLUCENT) != 0u;
        const bool isWater = (inst.flags & INST_FLAG_WATER) != 0u;

        if (isTranslucent && layer < GLASS_LAYERS)
        {
            if (!inFront)
            {
                if (isCenterPixel)
                    pickOut.Store4(0, uint4(h.instance, asuint(0.02), asuint(0.0), asuint(inst.envReflectivity)));
                frontPos = hitPos;
                frontNormal = n;
                frontLocal = localPos;
                frontInstance = h.instance;
            }
            const float NoV = saturate(dot(n, V));

            if (isWater)
            {
                // Water the game draws with its glass shaders (puddles, streams) is traced where the game shows it wet,
                // its environment pass's mask (GlassEnvMask), with a mirror ray and a refracted ray in place of that
                // pass's cubemap; under that its base pass, as the game draws it (GlassLayerColour, opacity
                // GlassLayerAlpha). Its ripples are its normal map, already in n (the environment pass's, scrolling).
                const bool glassShaders = (inst.flags & INST_FLAG_GLASS_SHADERS) != 0u;
                float3 surfN = n;
                if (inst.normalTexture == NO_TEXTURE)
                {
                    // No normal map: subtle animated micro-ripples, so even flat water planes reflect and refract with life
                    const float tAnim = float(frameIndex) * 0.035;
                    const float rx = sin(hitPos.x * 0.11 + tAnim) * cos(hitPos.y * 0.09 - tAnim * 0.7)
                                   + 0.5 * sin(hitPos.x * 0.27 - hitPos.y * 0.23 + tAnim * 1.3);
                    const float ry = cos(hitPos.x * 0.10 - tAnim * 0.8) * sin(hitPos.y * 0.13 + tAnim * 0.6)
                                   + 0.5 * cos(hitPos.x * 0.24 + hitPos.y * 0.29 - tAnim * 1.1);
                    surfN = normalize(n + float3(rx, ry, 0.0) * 0.032);
                }
                float4 raw = 0.0, vc = 0.0;
                float wet = 1.0;
                if (glassShaders)
                {
                    raw = SampleTexel(inst, uv, max(lod, 0.0));
                    vc = VertexColour(inst, h.primitive, h.bary);
                    // Without the environment pass seen yet, where the base pass lays the water
                    wet = any(inst.specularColor > 0.0) ? GlassEnvMask(inst, uv, max(lod, 0.0), vc) : saturate(raw.a * vc.a);
                }
                // Fresnel of water (IOR 1.333): where the game shows it wet, or scaled by the SCX material's environment brightness
                const float F = FresnelSchlick(0.02, saturate(dot(surfN, V))).x *
                    (glassShaders ? wet : lerp(0.6, 1.0, saturate(inst.envReflectivity)));
                if (glassT * F > 0.002)
                    glassOverlay += glassT * F * LinearToGame(MirrorRadiance(hitPos, surfN, reflect(rayDir, surfN)));
                glassT *= 1.0 - F;
                if (glassShaders)
                {
                    const float alpha = GlassLayerAlpha(inst, raw, vc);
                    if (glassT * alpha > 0.002)
                    {
                        const float3 lights = GlassLayerNeedsLights(inst) ? GameLights(hitPos, vertexNormal, inst.receiverMask, true) : 0.0;
                        glassOverlay += glassT * alpha * GlassLayerColour(inst, raw, vc, lights, 1.0);
                    }
                    glassT *= 1.0 - alpha;
                }
                // What is under it: darkened and tinted by its depth, its ground soaked. Its colour: a puddle's base texture
                // (WaterBrown_LGH: brown), SCX water's own colour; only the hue, the depth sets how dark
                const float3 hue = glassShaders ? saturate(raw.rgb) : saturate(inst.tint.rgb);
                waterColour = hue / max(max(hue.r, max(hue.g, hue.b)), 1e-3);
                waterAbove = wet > 0.01;
                waterWet = glassShaders ? wet : 1.0;
                waterDepth = glassShaders ? wet * PUDDLE_DEPTH : 0.0;
                waterRefDepth = glassShaders ? PUDDLE_DEPTH : SCX_WATER_DEPTH;
                waterMaxDepth = glassShaders ? 3.0 * PUDDLE_DEPTH : 350.0;
                const float bend = 0.65 * wet;
                const float3 refr = refract(rayDir, surfN, 1.0 / 1.333);
                if (bend > 0.01 && dot(refr, refr) > 1e-4)
                {
                    rayDir = normalize(lerp(rayDir, normalize(refr), bend));
                    refracted = !glassShaders;   // a puddle: the ground under it is the one the game drew (ProjectToPixel)
                }
                // Where its ground would lie at its depth along the bent ray, for the ground the game drew
                puddleGround = hitPos + rayDir * (waterDepth / max(abs(dot(rayDir, vertexNormal)), 0.2));
            }
            else
            {
                // Glass: the coat over what is behind, lit as the game lights it (from both sides, the vertex normal),
                // then the environment pass, here a mirror ray along the shading normal (frosted glass: its normal map)
                // The game's base pass (its glass vertex and pixel shaders): 4 * texture * ((vertex colour + 4 lights) *
                // c29 + c28), alpha texture.a * vertex alpha * c29.w (the vertex colour only in the variant that reads it:
                // INST_FLAG_VERTEX_COLOUR). Here the lights are traced and shadowed. c28 and whether the game lit it at all
                // come from that pass (INST_FLAG_GAME_AMBIENT); without them, the zone's ambient stands for c28.
                // The materials the game layers over this surface follow, each under the one drawn after it
                // (pt_backend_scene.cpp LinkGlassLayers); this one is the top.
                float3 lights = 0.0;
                bool haveLights = false;
                const float parallaxShade = inst.heightTexture != NO_TEXTURE && inst.heightScale > 1e-5 ? lerp(0.68, 1.0, parallaxHeight) : 1.0;
                const float fresnelBase = pow(1.0 - NoV, 5.0);
                float3 reflSum = 0.0;   // every layer reflects along this hit's normal: one mirror ray for them all
                uint layerRecord = h.instance;
                for (uint stack = 0; stack < GLASS_STACK && layerRecord != NO_LAYER; ++stack)
                {
                    const InstanceRecord li = instances[layerRecord];
                    float2 luv = uv;
                    float llod = lod;
                    float shade = parallaxShade;
                    if (stack > 0)
                    {
                        const Triangle lt = LoadTriangle(li, h.primitive, h.bary);
                        const float2 ld1 = lt.uv1 - lt.uv0;
                        const float2 ld2 = lt.uv2 - lt.uv0;
                        const float ldet = ld1.x * ld2.y - ld2.x * ld1.y;
                        luv = lt.uv;
                        llod = TextureLod(li.texture, coneWidth * sqrt(abs(ldet) / max(worldArea, 1e-12)) / grazing);
                        shade = 1.0;
                    }
                    const float4 raw = SampleTexel(li, luv, max(llod, 0.0));
                    const float4 vc = VertexColour(li, h.primitive, h.bary);
                    const float alpha = GlassLayerAlpha(li, raw, vc);
                    if (glassT * alpha > 0.002)
                    {
                        if (GlassLayerNeedsLights(li) && !haveLights)
                        {
                            lights = GameLights(hitPos, vertexNormal, inst.receiverMask, true);
                            haveLights = true;
                        }
                        glassOverlay += glassT * alpha * GlassLayerColour(li, raw, vc, lights, shade);
                    }
                    // Its strength: the environment pass's colour, mask (a channel of the base texture, as the game reads
                    // it: pt_capture.cpp GlassPass, its bias times the vertex alpha when it reads that channel) and Fresnel
                    const float mask = GlassEnvMask(li, luv, max(llod, 0.0), vc);
                    const float3 envColour = saturate(li.specularColor) * mask;
                    const float fresnel = saturate(fresnelBase * li.envFresnelScale + li.envFresnelBias);
                    reflSum += glassT * envColour * fresnel;
                    glassT *= 1.0 - alpha;
                    layerRecord = li.nextLayer;
                }
                if (max(reflSum.r, max(reflSum.g, reflSum.b)) > 0.002)
                    glassOverlay += reflSum * LinearToGame(MirrorRadiance(hitPos, n, reflect(rayDir, n)));
                waterAbove = false;
            }

            inFront = true;
            travelled += h.t;
            rayOrig = hitPos + rayDir * 0.05;
            if (layer + 1 >= GLASS_LAYERS)
                traceMask = 0x01;
            continue;
        }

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

        // Glass does not bend the view, so the raster layers (the game's opaque pass) hold the surface behind it too;
        // behind water they hold another
        float3 raster;
        float rasterRefl;
        int3 rasterTexel;
        // Under a puddle: the ground the game drew, where the bent ray meets it (screen-space refraction)
        const uint2 rasterPixel = waterAbove && waterDepth > 0.0 ? ProjectToPixel(h.t >= waterDepth ? hitPos : puddleGround, pixel) : pixel;
        const bool rasterHit = !refracted && RasterSurface(rasterPixel, raster, rasterRefl, rasterTexel);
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
        if (!inFront && isCenterPixel)
            pickOut.Store4(0, uint4(h.instance, asuint(roughness), asuint(metallic), asuint(envRefl)));
        const float3 albedo = rasterHit ? raster : baseColor;

        float3 diffuseAlbedo = albedo * (1.0 - metallic);
        const float NoV = saturate(dot(n, V));
        const float3 specularAlbedo = ApproximateBRDF(F0, roughness * roughness, NoV);
        // Under water: Beer-Lambert by the depth through it, its ground soaked. SCX water fades in from the shoreline; a
        // puddle as the game blends it, by its wetness per pixel: the depth too, its mesh can lie above the ground at its edge
        if (waterAbove)
        {
            const float realDepth = min(h.t, waterMaxDepth);
            const float depth = waterDepth > 0.0 ? waterWet * max(realDepth, PUDDLE_DEPTH) : realDepth;
            const float3 absorbed = pow(max(WATER_DEEP * waterColour, 0.02), depth / waterRefDepth);
            const float shoreFade = waterDepth > 0.0 ? 1.0 : smoothstep(0.0, 24.0, h.t);
            diffuseAlbedo *= lerp(1.0, absorbed * lerp(1.0, WET_GROUND, waterWet), shoreFade);
        }

        // Emissive: base emissive + HDR glow mask texture
        float3 emissive = rasterHit ? 0.0 : max(inst.emissive, 0.0);
        if (!rasterHit && inst.emissiveMaskScale > 0.0 && inst.emissiveTexture != NO_TEXTURE)
        {
            const float4 emTex = textures[NonUniformResourceIndex(inst.emissiveTexture)]
                .SampleLevel(linearWrap, uv, TextureLod(inst.emissiveTexture, footprint));
            const float mask = max(emTex.b, emTex.r);
            emissive += mask * inst.emissiveMaskScale * max(baseColor, float3(0.25, 0.25, 0.25));
        }
        // Behind glass the slot carries the glass instead, this surface's light folded into it as seen through it
        float4 emissiveOut = float4(emissive, 0.0);
        if (inFront)
            emissiveOut = float4(glassOverlay + glassT * LinearToGame(emissive), 1.0 + glassT);

        // World hit position & view-space depth
        const float3 viewPos = mul(float4(hitPos, 1.0), worldToView).xyz;
        const float linearDepth = max(viewPos.z, 1e-4);
        const float4 curClip = mul(float4(viewPos, 1.0), viewToClip);
        const float deviceDepth = saturate(curClip.z / max(curClip.w, 1e-6));
        const float4 motion = MotionVector(inst, localPos, viewPos);

        const float2 octNormal = NormalToOctahedronUv(n);
        const float matFrac = float(min(inst.materialType, 3u)) / 3.0;

        screen[S_LINEAR_DEPTH][pixel]          = float4(linearDepth, 0, 0, 0);
        screen[S_DEVICE_DEPTH][pixel]          = float4(deviceDepth, 0, 0, 0);
        screen[S_MOTION_VECTORS][pixel]        = motion;
        screen[S_NORMALS_OCT_ROUGH_MAT][pixel] = float4(octNormal, roughness, matFrac);
        screen[S_WORLD_NORMALS_ROUGH][pixel]   = float4(n, roughness);
        screen[S_DIFFUSE_ALBEDO][pixel]        = float4(diffuseAlbedo, 1.0);
        screen[S_SPECULAR_ALBEDO][pixel]       = float4(specularAlbedo, metallic);
        screen[S_EMISSIVE][pixel]              = emissiveOut;
        screen[S_HIT_POS][pixel]               = float4(hitPos, PackGameSpecular(specMask, exponent));
        screen[S_FACE_NORM][pixel]             = float4(face, float(inst.receiverMask | (rasterHit ? RECEIVER_RASTER : 0u)));
        screen[S_F0][pixel]                    = float4(F0, wet);
        return;
    }
}

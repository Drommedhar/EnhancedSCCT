// Pass 2: direct lighting as SCCT's world shaders compute it (pt_shared.hlsli GameLight), with ray-traced shadows.
// The game lights in gamma space: colour = albedo * (ambient + sum of diffuse) + mask * sum of specular. This pass forms
// that sum with each light's visibility, then turns it into linear radiance (GameToLinear), so an unshadowed pixel gets
// exactly the game's value. The dominant light is shadowed deterministically, the rest by one RIS-chosen light.
// Ambient: the game's own ambient term on its surfaces (raster ambient layer: vertex colour, lightmap or constant),
// else the zone's. A character's blended vertex lights are part of it, and their specular is added as the game adds it.
// Lights: on the game's surfaces the ones the game lit that object with, with the colours it gave them for it (SCCT
// keeps a light list per object, and scales some objects' lighting); elsewhere the light grid's.
// The PBR variant (a surface with a loose PBR set, S_HIT_POS.w = -(1 + code) < 0): the lights as they arrive, where the
// game drew it its object's own (LooseLightLists, RECEIVER_RASTER), metal/roughness GGX (pt_shared.hlsli PbrLightWith);
// the zone's ambient, or the game's ambient layer at the pixel (PBR_CODE_GAME_AMBIENT). Its diffuse either as the game's
// lights deliver it (PBR_CODE_GAME_RESPONSE: the game's N.L' terms and ambient summed in gamma, then linear times the
// albedo, as the game sums them) or Lambert in linear light; its specular GGX in linear light.

#include "pt_shared.hlsli"

#define RIS_CANDIDATES 16
// Thin cloth, leaves, paper (INST_FLAG_TWO_SIDED): the share of the diffuse light from behind that comes through, tinted
// by the surface as its own diffuse is. No specular comes through. A thick or closed two-sided mesh lets none through:
// the shadow ray from its back side meets its other side.
#define TRANSMISSION 0.35
#define THROUGH_BIT  0x80000000u
#define PBR_CODE_GAME_AMBIENT  1u
#define PBR_CODE_GAME_RESPONSE 2u

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;

    const uint2 pixel = id.xy;
    const float4 diffAlb = screen[S_DIFFUSE_ALBEDO][pixel];
    if (diffAlb.a <= 0.5)
    {
        screen[S_NOISY_DIRECT_DIFFUSE][pixel]  = float4(0, 0, 0, 0);
        screen[S_NOISY_DIRECT_SPECULAR][pixel] = float4(0, 0, 0, 0);
        return;
    }

    const float4 hitPos   = screen[S_HIT_POS][pixel];
    const float3 pos      = hitPos.xyz;
    const float4 normalRough = screen[S_WORLD_NORMALS_ROUGH][pixel];
    const float3 N        = normalize(normalRough.xyz);
    const bool   pbr      = hitPos.w < 0.0;
    const uint   pbrCode  = pbr ? uint(-hitPos.w - 0.5) : 0u;
    const bool   pbrGameResponse = (pbrCode & PBR_CODE_GAME_RESPONSE) != 0u;
    const float3 F0       = pbr ? screen[S_F0][pixel].rgb : 0.0;
    const float4 faceMask = screen[S_FACE_NORM][pixel];
    const float3 face     = normalize(faceMask.xyz);
    const bool   twoSided = dot(faceMask.xyz, faceMask.xyz) < 0.5;   // pt_primary.hlsl: length 0.5
    // On real relief the raster layers hold the surface off this pixel (pt_primary.hlsl)
    int2 rasterShift;
    const uint   receiver = UnpackReceiver(faceMask.w, rasterShift);
    const uint2  rasterPixel = uint2(clamp(int2(pixel) + rasterShift, int2(0, 0), int2(renderSize) - 1));
    const uint   recMask  = max(receiver & 3u, 1u);
    const bool   gameSurface = (receiver & RECEIVER_RASTER) != 0u;
    const float3 V        = normalize(cameraPos - pos);
    // The frame the game's lights halve the light and view vectors in: on its surfaces the interpolated vertex normal
    // and its normal as it lights with it: the normal map's texel as stored, not normalized
    // and the normal its specular reflects about, with the rain's droplets
    float3 frameN = face;
    float3 gameN = N;
    float3 specularN = N;
    if (gameSurface && (lightGridSide & FLAG_RASTER_SURFACE) != 0u)
    {
        const float3 vertexNormal = rasterVertexNormal.Load(RasterTexel(rasterPixel)).xyz;
        if (dot(vertexNormal, vertexNormal) > 0.25)
            frameN = normalize(vertexNormal);
        // A loose set's normal map (RECEIVER_LOOSE): the traced normal, not the game's normal map in the layers
        const float3 shading = rasterNormal.Load(RasterTexel(rasterPixel)).xyz;
        if ((receiver & RECEIVER_LOOSE) == 0u && dot(shading, shading) > 0.01)
            gameN = shading;
        const float3 rain = rasterRainNormal.Load(RasterTexel(rasterPixel)).xyz;
        specularN = dot(rain, rain) > 0.01 ? rain : gameN;
    }
    const float3 R        = GameReflection(specularN, V, frameN);
    const float3 shadowOrigin = RayOffset(pos, face);
    float mask, exponent;
    UnpackGameSpecular(hitPos.w, mask, exponent);

    // The diffuse albedo in the game's units, for the lights' weights; it and the ambient terms are formed again after
    // the shadow rays (held across them, they spilled registers on RDNA4)
    const float3 weightAlbedo = LinearToGame(diffAlb.rgb);

    uint rng = Hash(pixel.x * 1973u + pixel.y * 9277u + frameIndex * 26699u + 11u);

    // Unshadowed terms of the object's lights, or those of this cell: the strongest kept, the rest one weighted pick
    uint   topIdx = 0;
    float  topW = 0.0;
    float3 topDiff = 0.0, topSpec = 0.0;
    float  tailWeightSum = 0.0, tailChosenW = 0.0;
    uint   tailIdx = 0;
    float3 tailDiff = 0.0, tailSpec = 0.0;

    uint listFirst, listCount;
    const bool listed = gameSurface && ReceiverLights(rasterPixel, listFirst, listCount);
    // The listed omnis' range terms as the game interpolates them (raster omni falloff layer, bound with the receivers)
    const float4 omniFalloff = listed ? rasterOmniFalloff.Load(RasterTexel(rasterPixel)) : float4(-1.0, -1.0, -1.0, -1.0);
    const uint2 cell = listed ? uint2(listFirst, listCount) : lightCount > 0 ? LightGridCell(pos) : uint2(0, 0);
    const uint scanCount = min(cell.y, (uint)RIS_CANDIDATES);
    const bool exhaustive = cell.y <= (uint)RIS_CANDIDATES;
    const float cellScale = exhaustive ? 1.0 : float(cell.y) / float(max(scanCount, 1u));
    for (uint k = 0; k < scanCount; ++k)
    {
        const uint pick = exhaustive ? k : min(uint(Random(rng) * float(cell.y)), cell.y - 1u);
        const uint entry = listed ? cell.x + pick * RECEIVER_ENTRY_WORDS : cell.x + pick;
        const uint lightIdx = listed ? ReceiverLightIndex(entry) : lightGrid.Load(entry * 4u);
        const LightRecord light = lights[lightIdx];
        if (!listed && (light.receiverMask & recMask) == 0u)
            continue;
        GameLightConstants constants = GameLightDefaults(light);
        float range = -1.0;
        if (listed)
        {
            constants = ReceiverConstants(entry);
            const uint channel = uint(constants.ramp.x + 0.5);
            // A select, not omniFalloff[channel - 1u]: indexing a vector by a varying value makes a local array, and on RDNA4
            // a shader holding one returned whole waves (8x4 pixels) of garbage, black blocks across the frame (the same
            // bug as InteriorRoom's texture slot in pt_primary.hlsl)
            if (light.kind == 0u && channel >= 1u && channel <= 4u)
                range = channel == 1u ? omniFalloff.x : channel == 2u ? omniFalloff.y : channel == 3u ? omniFalloff.z : omniFalloff.w;
        }
        float3 dTerm, sTerm;
        // A light behind a two-sided surface comes through it, lit about the normals of its back side (the light functions
        // take the light vector as these do: a directional light's own direction only for the PBR variant)
        const float3 toL = pbr && light.kind == 2u ? -light.direction : light.position - pos;
        const bool through = twoSided && dot(face, toL) <= 0.0;
        const float3 fN = through && dot(frameN, face) > 0.0 ? -frameN : frameN;
        if (pbr)
        {
            // With the game's response the diffuse term is in gamma units, as the game's below
            const PbrLightTerms p = PbrLightWith(light, constants, through ? -1.0 : range, pos, through && dot(N, face) > 0.0 ? -N : N, fN, V, F0,
                normalRough.w, pbrGameResponse);
            if (!through && dot(face, p.toLight) <= 0.0)
                continue;
            dTerm = p.diffuse;
            sTerm = through ? 0.0 : p.specular;
        }
        else
        {
            // The game's range term at the pixel is of the side it lit: through, the range is evaluated here
            const GameLightTerms t = GameLightWith(light, constants, pos, through && dot(gameN, face) > 0.0 ? -gameN : gameN, fN, R,
                exponent, through ? -1.0 : range);
            // The game's omnis end at the vertex normal's plane (OmniAlpha), its spots do not
            if (!through && !listed && dot(frameN, t.toLight) <= 0.0)
                continue;
            dTerm = t.diffuse;
            sTerm = through ? 0.0 : t.specular * mask;
        }
        dTerm *= through ? TRANSMISSION : 1.0;
        const float w = Luminance(dTerm * (pbr && !pbrGameResponse ? diffAlb.rgb : weightAlbedo) + sTerm);
        if (w <= 1e-6)
            continue;
        // A light that comes through (two-sided) is marked in its index's top bit, for its shadow ray from the back side
        uint   evIdx = lightIdx | (through ? THROUGH_BIT : 0u);
        float  evW = w;
        float3 evDiff = dTerm, evSpec = sTerm;
        if (evW > topW)
        {
            const uint i0 = topIdx; const float w0 = topW; const float3 d0 = topDiff, s0 = topSpec;
            topIdx = evIdx; topW = evW; topDiff = evDiff; topSpec = evSpec;
            evIdx = i0; evW = w0; evDiff = d0; evSpec = s0;
        }
        if (evW > 1e-6)
        {
            tailWeightSum += evW;
            if (Random(rng) * tailWeightSum < evW)
            {
                tailIdx = evIdx;
                tailChosenW = evW;
                tailDiff = evDiff;
                tailSpec = evSpec;
            }
        }
    }

    // The moon, with the physical sky (pt_sky.hlsli): a light of the world, not of the game, so added in linear below
    float3 toMoon;
    const float3 moon = MoonLight(pos, rng, toMoon);
    const float moonNoL = saturate(dot(N, toMoon));
    const bool moonLit = any(moon > 0.0) && moonNoL > 0.0 && dot(toMoon, face) > 0.0;
    float3 moonDiffuse = 0.0;

    // One shadow-ray loop (a single RayQuery site): the strongest light, then the tail pick, then the moon
    float3 sumDiff = 0.0, sumSpec = 0.0;
    for (uint i = 0; i < 3u; ++i)
    {
        bool lit = true, traced = false, through = false;
        float3 sDir = toMoon;
        float sDist = FAR_RAY;
        float scale = 1.0;
        const bool tail = i == 1u;
        if (i == 2u)
        {
            if (!moonLit)
                continue;
            traced = true;
        }
        else
        {
            if (tail ? tailChosenW <= 0.0 : topW <= 0.0)
                continue;
            const uint lIdx = tail ? tailIdx : topIdx;
            through = (lIdx & THROUGH_BIT) != 0u;
            scale = (tail ? tailWeightSum / tailChosenW : 1.0) * cellScale;
            const LightRecord light = lights[lIdx & ~THROUGH_BIT];
            if (light.castShadows != 0)
            {
                SoftShadowRay(light, shadowOrigin, rng, sDir, sDist);
                // In front of the surface, or behind it for a light that comes through it (traced from its back side)
                if ((dot(sDir, face) <= 0.0) != through)
                    lit = false;
                else
                    traced = sDist > 0.0;
            }
        }
        // What reaches the point of the light, glass and water on the way let through (Visible), linear
        float3 trans = 1.0;
        if (lit && traced)
        {
            // A light that comes through: the ray from the front side's origin starts past the surface, twice as far along
            // as it crosses it (an origin of its own per ray spilled registers on RDNA4)
            const float crossing = dot(shadowOrigin - pos, face) / max(-dot(sDir, face), 0.05);
            const float start = through ? 2.0 * crossing : 0.0;
            const float3 receiverN = through ? -face : face;
            trans = Visible(shadowOrigin, sDir, sDist, receiverN, start);
            lit = any(trans > 0.0);
        }
        if (!lit || all(trans <= 0.0))
            continue;
        if (i == 2u)
            moonDiffuse = moon * moonNoL * trans;
        else
        {
            // The sums are in the game's units but where the PBR variant keeps them linear
            const float3 transGame = LinearToGame(trans);
            sumDiff += (tail ? tailDiff : topDiff) * scale * (pbr && !pbrGameResponse ? trans : transGame);
            sumSpec += (tail ? tailSpec : topSpec) * scale * (pbr ? trans : transGame);
        }
    }

    // The ambient in the game's units (the zone's, or the game's ambient layer at the pixel), and the specular it adds
    // unshadowed (a character's blended vertex lights), already times its mask
    float3 ambientTerm = LinearToGame(ambient);
    float3 gameSpecular = 0.0;
    if ((lightGridSide & FLAG_NO_AMBIENT) != 0u)
        ambientTerm = 0.0;
    else if (gameSurface && (lightGridSide & FLAG_RASTER_AMBIENT) != 0u)
    {
        ambientTerm = max(rasterAmbient.Load(RasterTexel(rasterPixel)).rgb, 0.0);
        gameSpecular = max(rasterGameSpecular.Load(RasterTexel(rasterPixel)).rgb, 0.0);
    }
    const float3 albedoGame = LinearToGame(diffAlb.rgb);
    const float3 specAlb = screen[S_SPECULAR_ALBEDO][pixel].rgb;

    // The game's sum, then linear radiance split into the demodulated diffuse and specular signals. The PBR variant's
    // specular sum is linear already, its diffuse too without the game's response.
    float3 diffuseLinear, specularLinear;
    if (pbr)
    {
        // The ambient in gamma units: the zone's, or the game's ambient layer at the pixel
        float3 pbrAmbient = (lightGridSide & FLAG_NO_AMBIENT) != 0u ? 0.0 : LinearToGame(ambient);
        if ((pbrCode & PBR_CODE_GAME_AMBIENT) != 0u && (lightGridSide & FLAG_RASTER_AMBIENT) != 0u &&
            (lightGridSide & FLAG_NO_AMBIENT) == 0u)
            pbrAmbient = max(rasterAmbient.Load(RasterTexel(rasterPixel)).rgb, 0.0);
        if (pbrGameResponse)
            diffuseLinear = GameToLinear(albedoGame * (pbrAmbient + sumDiff)) + diffAlb.rgb * moonDiffuse;
        else
            diffuseLinear = diffAlb.rgb * (GameToLinear(pbrAmbient) + sumDiff + moonDiffuse);
        specularLinear = sumSpec;
    }
    else
    {
        const float3 diffuseGame = albedoGame * (ambientTerm + sumDiff);
        const float3 gameDiffuseLinear = GameToLinear(diffuseGame);
        specularLinear = max(GameToLinear(diffuseGame + sumSpec + gameSpecular) - gameDiffuseLinear, 0.0);
        diffuseLinear = gameDiffuseLinear + diffAlb.rgb * moonDiffuse;
    }
    const float3 dirDiff = min(diffuseLinear / max(diffAlb.rgb, 0.004), 64.0);
    const float3 dirSpec = min(specularLinear / max(specAlb, 0.004), 64.0);

    screen[S_NOISY_DIRECT_DIFFUSE][pixel]  = float4(dirDiff, 0.0);
    screen[S_NOISY_DIRECT_SPECULAR][pixel] = float4(dirSpec, 0.0);
}

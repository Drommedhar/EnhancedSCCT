// Pass 2: direct lighting as SCCT's world shaders compute it (pt_shared.hlsli GameLight), with ray-traced shadows.
// The game lights in gamma space: colour = albedo * (ambient + sum of diffuse) + mask * sum of specular. This pass forms
// that sum with each light's visibility and hands the denoiser the diffuse light (ambient + sum) in those units; the
// compose pass lays the albedo on and turns it into linear radiance (GameToLinear), so an unshadowed pixel gets exactly
// the game's value. The specular goes as the linear radiance it adds. The dominant light is shadowed
// deterministically, the rest by one RIS-chosen light.
// Ambient: the game's own ambient term on its surfaces (raster ambient layer: vertex colour, lightmap or constant),
// else the zone's. A character's blended vertex lights are part of it, and their specular is added as the game adds it.
// Lights: on the game's surfaces the ones the game lit that object with, with the colours it gave them for it (SCCT
// keeps a light list per object, and scales some objects' lighting); elsewhere the light grid's.
// The PBR variant (a surface with a loose PBR set, S_HIT_POS.w = -(1 + code) < 0): the lights as they arrive, where the
// game drew it its object's own (LooseLightLists, RECEIVER_RASTER), metal/roughness GGX (pt_shared.hlsli PbrLightWith);
// the zone's ambient, or the game's ambient layer at the pixel (PBR_CODE_GAME_AMBIENT). Its diffuse either as the game's
// lights deliver it (PBR_CODE_GAME_RESPONSE: the game's N.L' terms and ambient summed in gamma, then linear times the
// albedo, as the game sums them) or Lambert in linear light; its specular GGX in linear light.
// The emissive lighting (common.hlsli EMIT_LIGHTING): no placed lights, no ambient; the light is linear (Lambert, GGX), and
// so is what the denoiser gets. Its lights are the glowing surfaces' in the light list (LightRecord kind 3), lit and
// shadowed as the level's lights are, every surface through the PBR variant; or, with EMIT_ON, a point picked on them
// (EmitPickCS).

// Own water's caustics on the strongest light: kept out of the light, the denoiser's input, and laid on the diffuse
// albedo as the share they change the diffuse light by (pt_shared.hlsli GlassThrough). The tail light's stay in its
// light: a random pick each frame, as a factor they would flicker unfiltered.
#define WATER_CAUSTIC_SPLIT
#include "pt_shared.hlsli"
#include "pt_emitters.hlsli"

// Thin cloth, leaves, paper (INST_FLAG_TWO_SIDED): the share of the diffuse light from behind that comes through, tinted
// by the surface as its own diffuse is. No specular comes through. A thick or closed two-sided mesh lets none through:
// the shadow ray from its back side meets its other side.
#define THROUGH_BIT  0x80000000u
#define PBR_CODE_GAME_AMBIENT  1u
#define PBR_CODE_GAME_RESPONSE 2u

// The emissive lighting (common.hlsli EMIT_LIGHTING): the glowing surfaces' light. EmitPickCS picks EMIT_CANDIDATES points
// on them (pt_emitters.hlsli SampleEmitter), weighs each by what it would give here unshadowed (its emitter's mean light
// through EmitResponse) over the chance it was picked with, and keeps one by its weight (RIS); main takes its own light
// over its weight times the weights' mean, traced by the shadow ray loop as the strongest light is. The shadow ray ends
// EMIT_SHADOW_MARGIN short of the point: a glowing mesh that is a surface too does not shadow its own light.
#define EMIT_CANDIDATES     16u
#define EMIT_SHADOW_MARGIN  1.0
// The emissive lighting's shadow rays: how far along them the boxes' relief is searched (Visible nearEnd), world units:
// the reach, and from a relief's point on until EMIT_RELIEF_LEAVE above its flat surface. At the lighthouse 8 cost as
// little as 0 and as much as 128 (the search costs per box met, not per unit searched)
#define EMIT_RELIEF_REACH   8.0
#define EMIT_RELIEF_LEAVE   0.5

struct EmitTerms
{
    float3 diffuse;    // light per unit of diffuse albedo
    float3 specular;   // radiance
    bool   through;    // from behind a two-sided surface
};

// What a point on a glowing surface gives here per unit of its radiance, unshadowed: as PbrBrdf takes a light's light,
// that radiance times the solid angle the point's unit of area fills from here, over pi (a white Lambert surface facing a
// glowing one of radiance L that fills the half space shows L). It sends light to both sides. From behind a two-sided
// surface its diffuse light comes through at its transmission, no specular.
EmitTerms EmitResponse(EmitterSample s, float3 pos, float3 N, float3 face, float3 V, float3 F0, float roughness,
    bool twoSided, float transmission)
{
    EmitTerms r;
    r.diffuse = 0.0;
    r.specular = 0.0;
    const float3 d = s.position - pos;
    const float dist2 = dot(d, d);
    const float3 L = d * rsqrt(max(dist2, 1e-8));
    r.through = dot(face, L) <= 0.0;
    if (dist2 <= 1e-4 || (r.through && !twoSided))
        return r;
    const float arriving = abs(dot(s.normal, L)) / (dist2 * PI);
    if (r.through)
    {
        r.diffuse = arriving * transmission * saturate(dot(dot(N, face) > 0.0 ? -N : N, L));
        return r;
    }
    const PbrTerms p = PbrBrdf(N, V, L, F0, roughness);
    r.diffuse = arriving * p.diffuse;
    r.specular = arriving * p.specular;
    return r;
}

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
        if (all(pixel == PickPixel()))
            pickOut.Store4(PICK_DIRECT, uint4(0xFFFFFFFFu, 0u, 0u, 0u));   // read back after the next frame's camera pass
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
    const bool   pbrGameResponse = !EmitLighting() && (pbrCode & PBR_CODE_GAME_RESPONSE) != 0u;
    // The emissive lighting lights every surface with GGX: its F0 (a cloth's sheen colour, stored negated, taken as it)
    const float3 F0       = pbr ? screen[S_F0][pixel].rgb : EmitLighting() ? abs(screen[S_F0][pixel].rgb) : 0.0;
    const float4 faceMask = screen[S_FACE_NORM][pixel];
    const float3 face     = normalize(faceMask.xyz);
    const bool   twoSided = dot(faceMask.xyz, faceMask.xyz) < 0.5;   // pt_primary.hlsl: length 0.5
    const float faceLength = length(faceMask.xyz);
    const float transmission = twoSided ? (faceLength < 0.49 ? saturate((faceLength - 0.01) / 0.48) : 0.35) : 0.0;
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
    // Every light of the list or the cell is weighed. A random 16 of a fuller cell, scaled up, made the light grainy and
    // dimmer, and which cells were fuller than that moved with the grid's edges: far lights switching on and off made a
    // whole wall jump (the lighthouse's tunnel lamp)
    for (uint k = 0; k < cell.y; ++k)
    {
        const uint entry = listed ? cell.x + k * RECEIVER_ENTRY_WORDS : cell.x + k;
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
        if (pbr || EmitLighting())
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
        dTerm *= through ? transmission : 1.0;
        const float w = Luminance(dTerm * (EmitLighting() || (pbr && !pbrGameResponse) ? diffAlb.rgb : weightAlbedo) + sTerm);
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

    // The emissive lighting: the point on the glowing surfaces EmitPickCS kept, in the strongest light's place (the level's
    // lights are none, the loop above took none)
    float3 emitPoint = 0.0;
    if (EmitLighting() && EmittersOn())
    {
        const float4 pick = screen[S_NOISY_DIRECT_DIFFUSE][pixel];
        const float2 factor = screen[S_NOISY_DIRECT_SPECULAR][pixel].rg;
        if (factor.x > 0.0)
        {
            const uint emitter = min(uint(pick.x + 0.5) + (uint(pick.y + 0.5) << 11), MAX_EMITTERS - 1u);
            const EmitterSample s = EmitterAt(emitter, saturate(pick.zw));
            const EmitTerms t = EmitResponse(s, pos, N, face, V, F0, normalRough.w, twoSided, transmission);
            const float3 radiance = EmitterSampleRadiance(s) * ldexp(factor.x, factor.y);
            topDiff = radiance * t.diffuse;
            topSpec = radiance * t.specular;
            topW = 1.0;
            topIdx = t.through ? THROUGH_BIT : 0u;
            emitPoint = s.position;
        }
    }

    // The moon, with the physical sky (pt_sky.hlsli): a light of the world, not of the game, so added in linear below
    float3 toMoon;
    const float3 moon = SceneMoonLight(pos, rng, toMoon);
    const float moonNoL = saturate(dot(N, toMoon));
    const bool moonLit = any(moon > 0.0) && moonNoL > 0.0 && dot(toMoon, face) > 0.0;
    float3 moonDiffuse = 0.0;

    // One shadow-ray loop (a single RayQuery site): the strongest light, then the tail pick, then the moon
    float3 sumDiff = 0.0, sumSpec = 0.0;
    float topLum = 0.0;   // the strongest light's share of sumDiff as it arrived (luminance): own water's caustics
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
            scale = tail ? tailWeightSum / tailChosenW : 1.0;
            bool shadowed = true;
            if (EmitLighting() && EmittersOn())
            {
                // The point on a glowing surface the emissive lighting kept, itself a sample of its area
                const float3 toPoint = emitPoint - shadowOrigin;
                const float reach = length(toPoint);
                sDir = toPoint / max(reach, 1e-4);
                sDist = max(reach - EMIT_SHADOW_MARGIN, 0.0);
            }
            else
            {
                const LightRecord light = lights[lIdx & ~THROUGH_BIT];
                shadowed = light.castShadows != 0;
                if (shadowed)
                    SoftShadowRay(light, shadowOrigin, rng, sDir, sDist);
            }
            if (shadowed)
            {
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
            // The emissive lighting's rays search the boxes' relief only near the surface (Visible nearEnd), in its own
            // variant (PT_EMIT_LIGHTING): the reach, and on real relief on until the ray has left it, above its flat
            // surface (S_BOUNCE_LIFT): further on the ray meets relief flat, and below its own flat surface it would meet
            // that from behind. The moon's searches the whole way.
            // The relief's shadows on itself as deep as ReliefShadowDepth's relief (reliefShadow, the ratio of the depths):
            // relief k times as deep shadows itself as the shallow one does a light k times as steep, so until the ray
            // has left the relief (above its flat surface) it goes that much steeper, from there on its own way
            // (Visible's far direction). Not for a light that comes through, nor the moon's
#if defined(PT_EMIT_LIGHTING) || defined(PT_NO_BOX_RELIEF)
            float nearEnd = FAR_RAY;
            float3 nearDir = sDir, farDir = 0.0;
            if (i != 2u)
            {
                const float4 lift = screen[S_BOUNCE_LIFT][pixel];
                const float below = abs(lift.w);
                const float rise = dot(sDir, lift.xyz);
                if (below > 0.0 && !through && abs(reliefShadow - 1.0) > 1e-3 && rise > 1e-4)
                {
                    nearDir = normalize(sDir + lift.xyz * (rise * (reliefShadow - 1.0)));
                    farDir = sDir;
                    nearEnd = (below + EMIT_RELIEF_LEAVE) / max(dot(nearDir, lift.xyz), 1e-3);
                }
#ifdef PT_EMIT_LIGHTING
                else
                {
                    const float leave = lift.w > 0.0 ? (lift.w + EMIT_RELIEF_LEAVE) / max(rise, 1e-3) : 0.0;
                    nearEnd = start + max(EMIT_RELIEF_REACH, leave);
                }
#endif
            }
            trans = Visible(shadowOrigin, nearDir, sDist, receiverN, start, nearEnd, farDir);
#else
            trans = Visible(shadowOrigin, sDir, sDist, receiverN, start, FAR_RAY);
#endif
            lit = any(trans > 0.0);
        }
        if (!lit || all(trans <= 0.0))
            continue;
        if (i == 2u)
            moonDiffuse = moon * moonNoL * trans;
        else
        {
            // The sums are in the game's units but where the PBR variant or the emissive lighting keeps them linear
            const float3 transGame = LinearToGame(trans);
            const bool linearDiffuse = EmitLighting() || (pbr && !pbrGameResponse);
            const float3 part = (tail ? tailDiff : topDiff) * scale * (linearDiffuse ? trans : transGame);
            const float3 partSpec = (tail ? tailSpec : topSpec) * scale * (pbr || EmitLighting() ? trans : transGame);
            sumDiff += part;
            sumSpec += partSpec;
            if (i == 0u)
                topLum = Luminance(part);
        }
    }
    if (all(pixel == PickPixel()))   // PathTracingDev.PickAt (pt_shared.hlsli PICK_DIRECT)
        pickOut.Store4(PICK_DIRECT, uint4(cell.y, asuint(topW), asuint(Luminance(sumDiff)), asuint(tailWeightSum)));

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

    // The game's sum: the diffuse light without the surface's colour, the specular as linear radiance (demodulated). The
    // PBR variant's specular sum is linear already, its diffuse too without the game's response.
    // lightSum: the light the diffuse sum is of, in its units (the game's, or linear): the strongest light's share of it
    // lightGame: what the denoiser gets, the diffuse light in the game's units (the compose pass lays the surface's colour
    // on as the game does, then turns it linear: reconstruct_compose.hlsl). The moon (linear) joins it as light; a linear
    // sum (the PBR variant without the game's response) is put in the game's units as light, its colour laid on there.
    // Demodulating the linear radiance instead, whose curve (GameToLinear) runs into a pole near 1.8, gave every texel a
    // light of its own, a bright texel's many times a dark one's next to it, and the denoiser averaging them lit the
    // dark ones far past the game (03_bank's monitor room: 1.6 where the game has 0.6, rising over a second or two and
    // changing with the view).
    float3 specularLinear, lightSum, lightGame;
    if (EmitLighting())
    {
        // The emissive lighting (common.hlsli EMIT_LIGHTING): physical, no ambient. What the denoiser gets is linear, the
        // light per unit of diffuse albedo (Lambert: the albedo times it is the radiance), the compose pass lays the albedo
        // on in linear; the specular linear radiance as everywhere
        lightSum = sumDiff + moonDiffuse;
        lightGame = lightSum;
        specularLinear = sumSpec;
    }
    else if (pbr)
    {
        // The ambient in gamma units: the zone's, or the game's ambient layer at the pixel
        float3 pbrAmbient = (lightGridSide & FLAG_NO_AMBIENT) != 0u ? 0.0 : LinearToGame(ambient);
        if ((pbrCode & PBR_CODE_GAME_AMBIENT) != 0u && (lightGridSide & FLAG_RASTER_AMBIENT) != 0u &&
            (lightGridSide & FLAG_NO_AMBIENT) == 0u)
            pbrAmbient = max(rasterAmbient.Load(RasterTexel(rasterPixel)).rgb, 0.0);
        if (pbrGameResponse)
        {
            lightSum = pbrAmbient + sumDiff;
            lightGame = LinearToGame(GameLightToLinear(lightSum) + moonDiffuse);
        }
        else
        {
            lightSum = GameToLinear(pbrAmbient) + sumDiff + moonDiffuse;
            lightGame = LinearToGame(lightSum);
        }
        specularLinear = sumSpec;
    }
    else
    {
        const float3 diffuseGame = albedoGame * (ambientTerm + sumDiff);
        specularLinear = max(GameToLinear(diffuseGame + sumSpec + gameSpecular) - GameToLinear(diffuseGame), 0.0);
        lightSum = ambientTerm + sumDiff;
        lightGame = LinearToGame(GameLightToLinear(lightSum) + moonDiffuse);
    }
    const float3 dirDiff = min(lightGame, 64.0);
    const float3 dirSpec = min(specularLinear / max(specAlb, 0.004), 64.0);

    // Under own water (pt_primary.hlsl S_F0.a), for CausticCS: diffuse a = 2 + the strongest light's share of the
    // diffuse light (negated where the sum is linear), specular a = that light's index. Elsewhere diffuse a = 1, the
    // caustics' factor (none). The denoiser keeps both alphas as they are.
    float shareOut = 1.0, lightOut = 0.0;
    // Own water's: not yet in the emissive lighting. Sheets of the game's water (CausticCS SheetCaustic, waterPrev.w the
    // level's WaterSheetCaustics): wherever, the emissive lighting's surface lights too (lights of the list); not its points
    // on the glowing surfaces (EmittersOn: its strongest light is no light of the list)
    const bool underOwnWater = abs(screen[S_F0][pixel].a) >= OWN_WATER_DEPTH_BASE;
    if ((waterInfo.x & WATER_CAUSTICS) != 0u && topLum > 0.0 &&
        (underOwnWater ? !EmitLighting() : waterPrev.w > 0.0 && !(EmitLighting() && EmittersOn())))
    {
        const float share = saturate(topLum / max(Luminance(lightSum), 1e-6));
        shareOut = (pbr && !pbrGameResponse) || EmitLighting() ? -(2.0 + share) : 2.0 + share;
        lightOut = float(topIdx & ~THROUGH_BIT);
    }

    screen[S_NOISY_DIRECT_DIFFUSE][pixel]  = float4(dirDiff, shareOut);
    screen[S_NOISY_DIRECT_SPECULAR][pixel] = float4(dirSpec, lightOut);
}

// Own water's caustics on the strongest light at a camera hit under it (pt_shared.hlsli WaterCaustic, toward that
// light's centre where it crosses the water's flat plane, on a light above it), after the direct pass: the factor they
// change the direct diffuse light by, in its alpha (1: none). The compose pass lays it on the denoised light
// (reconstruct_compose.hlsl): the light under rippling water changes where nothing moves, the denoiser would smear it. A
// pass of its own: in the direct pass it spilled registers on RDNA4.
//
// Over it: the light its surface reflects onto what stands above it (walls, ledges, a wading leg), from the lights the
// direct pass takes (this cell's), each as the water's flat plane mirrors it (the light seen in it: below the plane as far
// as it stands above). A light's share comes from where the line to its mirror image crosses the plane: the game's light
// there (inside its radius where it lights the water, its own N.L taken out), carried on over the rest of the path (inverse
// square over the path's whole length), this point's N.L toward the image, the water's Fresnel term at that angle. As in
// the direct pass the strongest is traced and the rest are one weighted pick: own water must lie where it reflects, nothing
// between it and this point or the light (a ray each way), its curvature there gathers or spreads it (pt_water.hlsli
// WaterReflectCaustic), times the level's WaterReflection (waterPrev.z). It changes where nothing moves, so it is kept out
// of the denoiser as well: added to the emissive slot (linear, the compose pass adds it), its alpha REFLECT_MARK for the
// upscaler's reactive mask.
#define REFLECT_MARK      0.25    // emissive.a: < 0.5, no glass in front (reconstruct_compose.hlsl)
#define REFLECT_HEIGHT    1200.0  // units over the water a surface takes its light up to
#define REFLECT_F0        0.02    // water's reflectance head on (IOR 1.333)

// One light's reflected light at pos (game units, unshadowed); water: where it reflects
float3 MirroredLight(LightRecord light, float3 pos, float3 N, float3 Ng, float plane, out float3 water)
{
    water = pos;
    if (light.kind == 2u || light.position.z <= plane + 1.0)
        return 0.0;
    const float3 toImage = float3(light.position.xy, 2.0 * plane - light.position.z) - pos;
    if (dot(toImage, Ng) <= 0.0 || toImage.z >= -1e-3)
        return 0.0;
    water = pos + toImage * ((plane - pos.z) / toImage.z);
    const float3 Z = float3(0.0, 0.0, 1.0);
    const GameLightTerms t = GameLightWith(light, GameLightDefaults(light), water, Z, Z, Z, 1.0, -1.0);
    if (all(t.diffuse <= 0.0))
        return 0.0;
    const float cosWater = saturate(GameSpecularVector(t.toLight, Z).z);
    const float NoL = saturate(dot(N, GameSpecularVector(normalize(toImage), Ng)));
    const float cosI = saturate(t.toLight.z);
    const float fresnel = REFLECT_F0 + (1.0 - REFLECT_F0) * pow(1.0 - cosI, 5.0);
    const float carry = t.distance / max(t.distance + length(water - pos), 1e-3);
    return t.diffuse * (NoL * fresnel * carry * carry / max(cosWater, 0.05));
}

void ReflectedCaustic(uint2 pixel, float3 albedo)
{
    if ((lightGridSide & FLAG_GAME_TRANSLUCENCY) != 0u || pickOut.Load(WATER_VALID) == 0u || lightCount == 0u ||
        waterPrev.z <= 0.0)
        return;
    const float4 emissive = screen[S_EMISSIVE][pixel];
    if (emissive.a >= 0.5)
        return;   // glass or water in front: the slot holds what it lays over
    const float plane = WaterGridPlane();
    const float3 pos = screen[S_HIT_POS][pixel].xyz;
    const float height = pos.z - plane;
    if (height <= 0.5 || height > REFLECT_HEIGHT)
        return;
    const float3 N = normalize(screen[S_WORLD_NORMALS_ROUGH][pixel].xyz);
    const float4 faceMask = screen[S_FACE_NORM][pixel];
    const float3 face = normalize(faceMask.xyz);
    const float3 Ng = dot(face, N) < 0.0 ? -face : face;
    int2 shift;
    const uint recMask = max(UnpackReceiver(faceMask.w, shift) & 3u, 1u);

    // This cell's lights as the direct pass scans them: the strongest kept, the rest one weighted pick
    uint rng = Hash(pixel.x * 1973u + pixel.y * 9277u + frameIndex * 26699u + 29u);
    const uint2 cell = LightGridCell(pos);
    uint topIdx = 0u, tailIdx = 0u;
    float topW = 0.0, tailSum = 0.0, tailW = 0.0;
    float3 topLight = 0.0, tailLight = 0.0, topWater = 0.0, tailWater = 0.0;
    for (uint k = 0; k < cell.y; ++k)
    {
        const uint lightIdx = lightGrid.Load((cell.x + k) * 4u);
        const LightRecord light = lights[lightIdx];
        if ((light.receiverMask & recMask) == 0u)
            continue;
        float3 water;
        float3 term = MirroredLight(light, pos, N, Ng, plane, water);
        float w = Luminance(term);
        if (w <= 1e-6)
            continue;
        uint idx = lightIdx;
        if (w > topW)
        {
            const uint i0 = topIdx; const float w0 = topW; const float3 t0 = topLight, p0 = topWater;
            topIdx = idx; topW = w; topLight = term; topWater = water;
            idx = i0; w = w0; term = t0; water = p0;
        }
        if (w > 1e-6)
        {
            tailSum += w;
            if (Random(rng) * tailSum < w)
            {
                tailIdx = idx;
                tailW = w;
                tailLight = term;
                tailWater = water;
            }
        }
    }
    if (topW <= 0.0)
        return;

    // The two picked, traced: for each, own water where it reflects (the first thing the ray from this point to it meets,
    // about where the flat plane lies: its waves within its shell), then nothing between that water and the light, as the
    // direct pass traces it (SoftShadowRay): not for a light that casts no shadows, and short of the light by its fixture's
    // margin (the lamp's own mesh around it). One RayQuery site for all four rays: two spilled registers on RDNA4
    const bool ripples = RipplesOn();
    const float shell = WaterShell(ripples);
    float3 light = 0.0;
    bool reaches = false;
    [loop]
    for (uint step = 0; step < 4u; ++step)
    {
        const bool tail = step >= 2u;
        const bool toLight = (step & 1u) != 0u;
        if ((tail ? tailW : topW) <= 0.0 || (toLight && !reaches))
            continue;
        const LightRecord l = lights[tail ? tailIdx : topIdx];
        const float3 water = tail ? tailWater : topWater;
        const float reach = length(water - pos);
        const float3 up = l.position - water;
        const float sourceDist = length(up);
        if (toLight && l.castShadows == 0)
        {
            light += (tail ? tailLight * (tailSum / tailW) : topLight) * WaterReflectCaustic(water.xy, reach, sourceDist, ripples);
            continue;
        }
        const float3 down = (water - pos) / max(reach, 1e-3);
        const float slack = (shell + 1.0) / max(-down.z, 0.05);
        const float3 origin = toLight ? water + float3(0.0, 0.0, shell + 0.5) : RayOffset(pos, face);
        const float3 dir = toLight ? up / max(sourceDist, 1e-3) : down;
        const float range = toLight ? max(sourceDist - LightFixtureMargin(l), 0.0) : reach + slack;
        const Hit h = TraceClosestRange(origin, dir, 0.0, range, toLight ? 0x02u : 0x05u);
        if (!toLight)
            reaches = h.hit && (instances[h.instance].flags & INST_FLAG_OWN_WATER) != 0u && h.t >= reach - slack;
        else if (!h.hit)
            light += (tail ? tailLight * (tailSum / tailW) : topLight) * WaterReflectCaustic(water.xy, reach, sourceDist, ripples);
    }
    light *= waterPrev.z;
    if (all(light <= 0.0))
        return;

    // The game sums its lights in gamma units (main): this one joins the sum the direct pass formed, the radiance it adds
    // what that sum gains (the PBR variant's linear sum: its albedo times it)
    const float4 hitPos = screen[S_HIT_POS][pixel];
    const bool linearSum = hitPos.w < 0.0 && (uint(-hitPos.w - 0.5) & PBR_CODE_GAME_RESPONSE) == 0u;
    const float3 beforeGame = LinearToGame(albedo) * max(screen[S_NOISY_DIRECT_DIFFUSE][pixel].rgb, 0.0);
    const float3 radiance = linearSum ? albedo * GameToLinear(light)
                                      : GameToLinear(beforeGame + LinearToGame(albedo) * light) - GameToLinear(beforeGame);
    if (all(radiance <= 0.0) || any(!isfinite(radiance)))
        return;
    screen[S_EMISSIVE][pixel] = float4(emissive.rgb + max(radiance, 0.0), REFLECT_MARK);
}

// Caustics of a sheet of the game's water (water running down a wall or a pane: Kokubo's WaterFall01_KKS) on what lies
// behind it from a light: the sheet's own normal map (scrolling, as the game draws it) bends the light through it, and at
// d units behind the sheet a point x of it lands at x + a * slope(x), a = d * (IOR - 1) (a thin film on a flat pane: a
// prism's deviation). The light spreads over det(I + a * H), H the slope's change across the sheet, read over the blur the
// light's size makes across the gap (its source radius times d over its distance from the sheet): a ripple's crest
// gathers it as a lens does. The level's WaterSheetCaustics (waterPrev.w) scales how far it leaves 1. Only sheets that stand
// (steeper than 45 degrees): water lying flat is own water's (CausticCS above) or a puddle on its ground.
#define SHEET_CAUSTIC_REACH 800.0   // units behind a sheet its caustics reach

// The sheet's slope at uv along its normal map's u and v (its tangent-space normal's x and y over z)
float2 SheetSlope(InstanceRecord inst, float2 uv, float lod)
{
    const float4 raw = textures[NonUniformResourceIndex(inst.normalTexture)].SampleLevel(linearWrap, uv, lod);
    float3 ts = (inst.flags & INST_FLAG_SIGNED_NORMAL) != 0u ? raw.xyz : raw.xyz * 2.0 - 1.0;
    if ((inst.flags & INST_FLAG_TWO_CHANNEL_NORMAL) != 0u || abs(ts.z) < 1e-4)
        ts.z = sqrt(saturate(1.0 - dot(ts.xy, ts.xy)));
    return ts.xy * max(inst.normalStrength, 0.0) / max(ts.z, 0.2);
}

// The factor a sheet between pos and the light changes its light by (1: none on the way). Up to two of the scene's glass
// and water on the way are looked at (Kokubo's wall is two layers, one without a normal map). code, what the way met (the
// caustics view): SHEET_NONE nothing (or the light behind the surface), SHEET_GLASS glass first, SHEET_FLAT water lying
// flat or a sheet's normal map with no extent, SHEET_PLAIN water without a normal map alone, SHEET_BENT a sheet that bends it
#define SHEET_NONE  0u
#define SHEET_GLASS 1u
#define SHEET_FLAT  2u
#define SHEET_PLAIN 3u
#define SHEET_BENT  4u
float SheetCaustic(float3 pos, float3 face, LightRecord light, out uint code)
{
    code = SHEET_NONE;
    const float3 toLight = light.kind == 2u ? -light.direction * FAR_RAY : light.position - pos;
    const float reach = length(toLight);
    const float3 dir = toLight / max(reach, 1e-3);
    if (dot(dir, face) <= 0.0)
        return 1.0;
    const float range = min(max(reach - LightFixtureMargin(light), 0.0), SHEET_CAUSTIC_REACH);
    float start = 0.0;
    [loop]
    for (uint layer = 0; layer < 2u; ++layer)
    {
        const Hit h = TraceClosestRange(RayOffset(pos, face), dir, start, range, 0x04u);
        if (!h.hit)
            return 1.0;
        start = h.t + 0.05;
        const InstanceRecord inst = instances[h.instance];
        if ((inst.flags & INST_FLAG_WATER) == 0u)
        {
            code = max(code, SHEET_GLASS);   // glass first: the light is not the water's to bend
            return 1.0;
        }
        code = SHEET_PLAIN;
        if (inst.normalTexture == NO_TEXTURE)
            continue;
        code = SHEET_FLAT;
        const Triangle t = LoadTriangle(inst, h.primitive, h.bary);
        const float3x3 rotation = (float3x3)h.objectToWorld;
        const float3 e1 = mul(rotation, t.p1 - t.p0);
        const float3 e2 = mul(rotation, t.p2 - t.p0);
        const float3 c = cross(e1, e2);
        const float area = length(c);
        if (area < 1e-8 || abs(c.z) > 0.7071 * area)
            return 1.0;
        const float2 d1 = t.nUv1 - t.nUv0;
        const float2 d2 = t.nUv2 - t.nUv0;
        const float det = d1.x * d2.y - d2.x * d1.y;
        if (abs(det) < 1e-12)
            return 1.0;
        code = SHEET_BENT;
        // World units per unit of the normal map's u and v
        const float lenU = length((e1 * d2.y - e2 * d1.y) / det);
        const float lenV = length((e2 * d1.x - e1 * d2.x) / det);
        const float d = h.t;
        const float blur = max(light.sourceRadius * d / max(reach - d, 1.0), 0.5);
        const float2 step = blur / max(float2(lenU, lenV), 1e-4);
        uint width, height, levels;
        textures[NonUniformResourceIndex(inst.normalTexture)].GetDimensions(0, width, height, levels);
        const float lod = max(0.0, log2(max(1e-8, max(step.x, step.y) * sqrt(float(width) * float(height)))));
        const float2 s0 = SheetSlope(inst, t.nUv, lod);
        const float2 hu = (SheetSlope(inst, t.nUv + float2(step.x, 0.0), lod) - s0) / blur;
        const float2 hv = (SheetSlope(inst, t.nUv + float2(0.0, step.y), lod) - s0) / blur;
        const float a = d * (1.333 - 1.0);
        const float spread = (1.0 + a * hu.x) * (1.0 + a * hv.y) - a * a * hu.y * hv.x;
        const float gather = 1.0 / max(abs(spread), 1.0 / WATER_CAUSTIC_PEAK);
        return max(1.0 + (gather - 1.0) * waterPrev.w, 0.0);
    }
    return 1.0;
}

// A pixel the direct pass marked for them (not under own water): the factor in the direct light's alpha, 1 where no
// sheet stands between it and its strongest light. What the factor is of: the light in the game's units (a share of a
// sum in those units scales as its power 1 / 2.4), a linear sum in the game's units (the PBR variant), or the emissive
// lighting's linear light, which the compose pass takes as it is (COMPOSE_LINEAR_LIGHT)
void SheetCausticAt(uint2 pixel, bool debug)
{
    const float4 direct = screen[S_NOISY_DIRECT_DIFFUSE][pixel];
    if (abs(direct.a) < 1.5)
        return;
    float factor = 1.0, caustic = 1.0;
    uint code = SHEET_NONE;
    const float share = saturate(abs(direct.a) - 2.0);
    if (share > 0.0)
    {
        const float3 pos = screen[S_HIT_POS][pixel].xyz;
        const float3 face = normalize(screen[S_FACE_NORM][pixel].xyz);
        const LightRecord light = lights[min(uint(screen[S_NOISY_DIRECT_SPECULAR][pixel].a + 0.5), lightCount - 1u)];
        caustic = SheetCaustic(pos, face, light, code);
        factor = EmitLighting() ? max(1.0 + share * (caustic - 1.0), 0.0)
               : direct.a > 0.0 ? max(1.0 + share * (pow(max(caustic, 0.0), 1.0 / 2.4) - 1.0), 0.0)
                                : pow(max(1.0 + share * (caustic - 1.0), 0.0), 1.0 / 2.4);
    }
    screen[S_NOISY_DIRECT_DIFFUSE][pixel] = float4(direct.rgb, min(factor, 32.0));
    // The caustics view, where no own water lies above: orange no share of a strongest light; dark blue nothing between
    // the point and it (brighter the larger its share); violet glass first; purple water lying flat; teal water without
    // a normal map; else a sheet bends it, the factor laid on: red more light (full at 4 times), green less (full at a
    // quarter), blue the light's share
    if (debug)
        screen[S_DIFFUSE_ALBEDO][pixel] =
            share <= 0.0           ? float4(0.6, 0.3, 0.0, 1.0)
            : code == SHEET_NONE   ? float4(0.0, 0.0, 0.1 + 0.2 * share, 1.0)
            : code == SHEET_GLASS  ? float4(0.25, 0.2, 0.6, 1.0)
            : code == SHEET_FLAT   ? float4(0.45, 0.0, 0.45, 1.0)
            : code == SHEET_PLAIN  ? float4(0.0, 0.35, 0.35, 1.0)
                                   : float4(saturate((factor - 1.0) / 3.0) + 0.1, saturate(1.0 - factor) * 1.33 + 0.1, 0.6 * share, 1.0);
}

[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void CausticCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const uint2 pixel = id.xy;
    const float4 albedo = screen[S_DIFFUSE_ALBEDO][pixel];
    if (albedo.a <= 0.5)
        return;
    // Debug view 9 (DEBUG_CAUSTICS): how far each pixel gets, in the albedo the compose pass shows unlit: dark grey no own
    // water above it (pt_primary.hlsl S_F0.a); red under it, but the direct pass left no strongest light's share (none
    // lit it, or the caustics are off); orange a share of 0; magenta the light below the water's plane or out of reach;
    // else green the factor laid on (0.5 none, brighter more light, darker less), blue the share
    const bool debug = debugView == DEBUG_CAUSTICS;
    const float waterMark = abs(screen[S_F0][pixel].a);
    if (waterMark < OWN_WATER_DEPTH_BASE)
    {
        if (debug)
            screen[S_DIFFUSE_ALBEDO][pixel] = float4(Luminance(albedo.rgb) * 0.35, Luminance(albedo.rgb) * 0.35, Luminance(albedo.rgb) * 0.35, 1.0);
        SheetCausticAt(pixel, debug);
        if (!debug)
            ReflectedCaustic(pixel, albedo.rgb);
        return;
    }
    const float4 direct = screen[S_NOISY_DIRECT_DIFFUSE][pixel];
    if (abs(direct.a) < 1.5)
    {
        if (debug)
            screen[S_DIFFUSE_ALBEDO][pixel] = float4(0.8, 0.05, 0.05, 1.0);
        return;
    }
    float factor = 1.0;
    bool laid = false;
    const float share = saturate(abs(direct.a) - 2.0);
    if (share > 0.0)
    {
        const float3 pos = screen[S_HIT_POS][pixel].xyz;
        const float depth = waterMark - OWN_WATER_DEPTH_BASE;
        const LightRecord light = lights[min(uint(screen[S_NOISY_DIRECT_SPECULAR][pixel].a + 0.5), lightCount - 1u)];
        const float3 toLight = light.kind == 2u ? -light.direction : light.position - pos;
        const float reach = light.kind == 2u ? FAR_RAY : length(toLight);
        const float3 dir = normalize(toLight);
        if (dir.z > 0.05 && depth / dir.z < reach)
        {
            const bool ripples = RipplesOn() && abs(pos.z + depth - WaterGridPlane()) < WATER_PLANE_BAND;
            const float caustic = WaterCaustic(pos.xy + dir.xy * (depth / dir.z), depth, ripples);
            // The factor is of the light the direct pass stores, in the game's units: a share of a sum in those units
            // scales as its light's power 1 / 2.4 (LinearToGame); a linear sum scales as a whole, its light in the
            // game's units as that factor's power 1 / 2.4
            factor = direct.a > 0.0 ? max(1.0 + share * (pow(max(caustic, 0.0), 1.0 / 2.4) - 1.0), 0.0)
                                    : pow(max(1.0 + share * (caustic - 1.0), 0.0), 1.0 / 2.4);
            laid = true;
        }
    }
    screen[S_NOISY_DIRECT_DIFFUSE][pixel] = float4(direct.rgb, min(factor, 32.0));
    if (debug)
        screen[S_DIFFUSE_ALBEDO][pixel] = float4(share <= 0.0 ? float3(1.0, 0.5, 0.0)
                                                 : laid ? float3(0.0, saturate(0.5 * factor), share)
                                                        : float3(0.8, 0.1, 0.8), 1.0);
}

// The emissive lighting's point on the glowing surfaces per pixel, before main (EMIT_CANDIDATES, RIS). A pass of its own,
// with few registers: its picks are chains of reads (the cell's and the cluster's running sums, searched), which the many
// waves it runs at once hide; in main, whose registers are all taken, they cost 30 ms at the lighthouse. It leaves its
// choice in main's own outputs, which main reads first: diffuse rg the emitter (its 11 low bits and the rest, whole numbers
// a half float holds exactly), ba the point (the weights of the emitter's corners 1 and 2); specular rg the factor its light
// is taken times (the weights' mean over its own weight: an area, past a half float's range) as mantissa and exponent,
// 0 for none.
[RootSignature(PT_RS)]
[numthreads(8, 8, 1)]
void EmitPickCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= renderSize))
        return;
    const uint2 pixel = id.xy;
    const float4 diffAlb = screen[S_DIFFUSE_ALBEDO][pixel];
    if (diffAlb.a <= 0.5)
        return;
    const float3 pos = screen[S_HIT_POS][pixel].xyz;
    const float4 normalRough = screen[S_WORLD_NORMALS_ROUGH][pixel];
    const float3 N = normalize(normalRough.xyz);
    const float4 faceMask = screen[S_FACE_NORM][pixel];
    const float3 face = normalize(faceMask.xyz);
    const bool twoSided = dot(faceMask.xyz, faceMask.xyz) < 0.5;   // pt_primary.hlsl: length 0.5
    const float faceLength = length(faceMask.xyz);
    const float transmission = twoSided ? (faceLength < 0.49 ? saturate((faceLength - 0.01) / 0.48) : 0.35) : 0.0;
    const float3 F0 = abs(screen[S_F0][pixel].rgb);
    const float3 V = normalize(cameraPos - pos);

    uint rng = Hash(pixel.x * 7919u + pixel.y * 104729u + frameIndex * 31337u + 53u);
    uint keptEmitter = 0u;
    float2 keptBary = 0.0;
    float keptTarget = 0.0, weightSum = 0.0;
    for (uint c = 0; c < EMIT_CANDIDATES; ++c)
    {
        EmitterSample s;
        if (!SampleEmitter(pos, float3(Random(rng), Random(rng), Random(rng)), Random(rng), s))
            continue;
        const EmitTerms t = EmitResponse(s, pos, N, face, V, F0, normalRough.w, twoSided, transmission);
        const float target = s.estimate * Luminance(t.diffuse * diffAlb.rgb + t.specular);
        const float w = target / max(s.pdfArea, 1e-30);
        if (!(w > 0.0) || !isfinite(w))
            continue;
        weightSum += w;
        if (Random(rng) * weightSum < w)
        {
            keptEmitter = s.emitter;
            keptBary = s.bary;
            keptTarget = target;
        }
    }
    float exponent = 0.0;
    const float mantissa = keptTarget > 0.0 ? frexp(weightSum / (float(EMIT_CANDIDATES) * keptTarget), exponent) : 0.0;
    screen[S_NOISY_DIRECT_DIFFUSE][pixel] = float4(float(keptEmitter & 2047u), float(keptEmitter >> 11), keptBary);
    screen[S_NOISY_DIRECT_SPECULAR][pixel] = float4(mantissa, exponent, 0.0, 0.0);
}


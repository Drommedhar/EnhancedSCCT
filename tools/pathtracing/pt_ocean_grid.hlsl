// The ocean's surface as a mesh (docs/PathTracing_Ocean_Plan.md step 2), made each frame around the camera: OCEAN_LEVELS
// square grids of (2 OCEAN_HALF + 1)^2 vertices, each twice as coarse as the one inside it, their vertices where the
// world's lattice of their spacing is (the grid moves with the camera a cell at a time, so the waves do not swim
// through it). A grid leaves out what the finer one inside it covers, all but a cell's width of it (the two overlap
// there: no crack between them). The outermost grid's edge reaches out to the horizon.
// VerticesCS: each vertex displaced by the waves (pt_ocean_fft.hlsl, the cascades a grid this coarse can hold), the waves
//   dying away as the water gets shallow (the coast map's depth: they are flat over the land, under it). A vertex in a
//   cellar or inside rock under the sea level (the coast map's land at the sea level) is left out (NaN: its triangles
//   are inactive), so the sea is not in a room the sea does not reach. A vertex as the scene's (pt_shared.hlsli
//   LoadTriangle, VERTEX_STRIDE): position (world), normal, uv = where it lies undisplaced (the waves' slopes are read
//   there: pt_water.hlsli OceanSlopeAt). Round a ship at sea (OceanVessel, where.w: pt_ocean.hlsl) the waves are whole
//   up to the ship and under it, the ship's wake (pt_ocean_surf.hlsl WakeResolveCS) lies over them where the surf
//   would, and a vertex is left out once it and all round it are inside the ship.
// IndicesCS: the grids' triangles, once (they never change).
// SeabedCS, SeabedIndicesCS: the ocean's own seabed, once per coast map (pt_backend_scene.cpp): a grid of SEABED_CELLS
//   cells a side over the coast map, each vertex SEABED_UNDER under the ground the map found under the water (under the
//   level's own ground where it has some, so that stays what is seen; where it has none, the map's seabed: ShoreCS), its
//   edge ring out to the horizon at OceanSeabedDepth (spare.x). Under land over the sea level it lies just under the sea
//   level (inside the land), or as deep as the water beside it; in a cellar or rock under the sea level (land at 0) it is left out.

#define OCEAN_GRID_RS "RootFlags(0), RootConstants(num32BitConstants=28, b0), UAV(u0), UAV(u1), " \
    "DescriptorTable(SRV(t0, space=9, numDescriptors=8)), " \
    "StaticSampler(s0, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_WRAP, addressV=TEXTURE_ADDRESS_WRAP), " \
    "StaticSampler(s1, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP)"

#include "pt_ocean_shore.hlsli"

#define OCEAN_HALF      48          // pt_backend_ocean.cpp OceanGridHalf
#define OCEAN_SIDE      (2 * OCEAN_HALF + 1)
#define OCEAN_CASCADES  3
#define OCEAN_HORIZON   2000000.0   // units: how far the outermost grid's edge is put
#define SEABED_CELLS    512         // pt_backend_internal.hpp OceanSeabedCells
#define SEABED_SIDE     (SEABED_CELLS + 3)   // the map's SEABED_CELLS + 1 vertices and the ring around them
#define SEABED_UNDER    10.0        // units under the ground the coast map found
#define VESSEL_CALM     300.0       // units off a ship's hull over which the mesh takes up the chop

RWByteAddressBuffer vertexOut : register(u0);
RWByteAddressBuffer indexOut  : register(u1);
Texture2D<float4> oceanDisplace[OCEAN_CASCADES] : register(t0, space9);   // pt_ocean_fft.hlsl, the two of a cascade
Texture2D<float4> oceanDerive[OCEAN_CASCADES]   : register(t3, space9);   // side by side: the C++ binds them so
Texture2D<float4> oceanShow                     : register(t6, space9);   // pt_ocean_surf.hlsl ResolveCS: the surf
Texture2D<float4> oceanCoast                    : register(t7, space9);   // pt_ocean.hlsl
SamplerState wrapSampler  : register(s0);
SamplerState clampSampler : register(s1);

cbuffer OceanGrid : register(b0)
{
    float4 camera;     // xy: the camera (world), z: the finest grid's spacing (units), w: the sea level
    float4 lengths;    // the cascades' squares (units); w: the grids
    float4 longest;    // the longest wave of each cascade (units): a grid holds a cascade while its spacing is well under
                       // it; w: the depth over which the waves die away towards the shore (units)
    float4 coast;      // the coast map: its corner (xy, world), a texel's side, 1 once it is made
    uint4  where;      // x: the first vertex's byte in vertexOut, y: the first index's byte in indexOut, z: the level's
                       // time (asfloat, seconds), w 1: a ship at sea (OceanVessel)
    float4 spare;      // SeabedCS: x the seabed's depth outside the coast map (OceanSeabedDepth); VerticesCS: yzw the
                       // swell at the shore (pt_ocean_shore.hlsli OceanShore)
    float4 surf;       // the surf's grid (pt_ocean_surf.hlsl): its first cell's corner (xy, world), a cell's side (0: none)
};

// A grid's cascades: each faded out as the grid gets too coarse for it
float CascadeWeight(uint c, float spacing)
{
    return saturate(1.5 - 4.0 * spacing / longest[c]);
}

// The coast map at a world point: depth, land height, openness, shore distance; open sea outside it
float4 CoastAt(float2 p)
{
    if (coast.w < 0.5)
        return float4(1e4, -1.0, 1.0, 1e5);
    const float2 uv = (p - coast.xy) / (coast.z * 2048.0);
    if (any(uv < 0.0) || any(uv > 1.0))
        return float4(1e4, -1.0, 1.0, 1e5);
    return oceanCoast.SampleLevel(clampSampler, uv, 0.0);
}

[RootSignature(OCEAN_GRID_RS)]
[numthreads(64, 1, 1)]
void VerticesCS(uint3 id : SV_DispatchThreadID)
{
    const uint level = id.y;
    const uint index = id.x;
    if (index >= OCEAN_SIDE * OCEAN_SIDE || float(level) >= lengths.w)
        return;
    const int2 ij = int2(index % OCEAN_SIDE, index / OCEAN_SIDE);
    const float spacing = camera.z * float(1u << level);
    const float2 centre = round(camera.xy / (2.0 * spacing)) * (2.0 * spacing);
    float2 p = centre + float2(ij - OCEAN_HALF) * spacing;
    float3 pos = float3(p, camera.w);
    float3 n = float3(0, 0, 1);
    bool skip = false;
    if (level > 0u)
    {
        // Inside the finer grid by more than a cell of this one: it is there
        const float2 inner = round(camera.xy / spacing) * spacing;
        const float2 d = abs(p - inner);
        skip = all(d < OCEAN_HALF * 0.5 * spacing - spacing - 0.01);
    }
    const bool edge = any(ij == 0) || any(ij == 2 * OCEAN_HALF);
    if (edge && float(level) + 1.0 >= lengths.w)
    {
        // The outermost grid's edge, out to the horizon, flat
        p = centre + normalize(float2(ij - OCEAN_HALF)) * OCEAN_HORIZON;
        pos = float3(p, camera.w);
    }
    else if (!skip)
    {
        const float4 shore = CoastAt(p);
        const bool vessel = where.w != 0u;
        // A cellar, or rock under the sea level: no sea
        skip = shore.y == 0.0;
        float amp = OceanOpenWaves(shore, longest.w);
        float chop = OceanChop(shore, amp);
        float sideways = 1.0;
        if (vessel)
        {
            // A ship: the waves as high under it as beside it (the sheet is looked through there: pt_water.hlsli
            // OceanDryAt; the map's depth inside it is the open sea's), flattened only over what the level has under
            // the water. And no sea where a cell and a half round the vertex is all ship (a triangle with a vertex
            // outside it keeps all three)
            // At the hull the mesh is the long waves alone, moved up and down only: the wind's chop and the crests' pull
            // sideways draw them to points, and where those met the plates the water's line was a row of teeth, each a
            // wave long (the user, 2026-12-14: "can we stop these steep triangles on the hull?"). The chop is still in
            // the slopes the water is shaded by there (pt_water.hlsli OceanWavesAt)
            amp = saturate(shore.x / max(longest.w, 1.0));
            chop = smoothstep(0.0, 1.0, saturate(shore.z / VESSEL_CALM));
            sideways = chop;
            const float r = 1.5 * spacing;
            skip = shore.y > 0.99 * VESSEL_LAND;
            [unroll]
            for (int k = 0; k < 8 && skip; ++k)
            {
                const float2 to = float2(k < 3 ? -1.0 : k < 5 ? 0.0 : 1.0, k == 0 || k == 3 || k == 5 ? -1.0 : k == 1 || k == 6 ? 0.0 : 1.0);
                skip = CoastAt(p + r * to).y > 0.99 * VESSEL_LAND;
            }
        }
        float3 d = 0.0;
        float sx = 0.0, sy = 0.0, dxx = 0.0, dyy = 0.0, dxy = 0.0;
        [unroll]
        for (uint c = 0u; c < OCEAN_CASCADES; ++c)
        {
            const float w = CascadeWeight(c, spacing) * (c > 0u ? chop : amp);
            if (w <= 0.0)
                continue;
            const float2 uv = p / lengths[c];
            const float4 disp = oceanDisplace[c].SampleLevel(wrapSampler, uv, 0.0);
            const float4 der = oceanDerive[c].SampleLevel(wrapSampler, uv, 0.0);
            d += w * disp.xyz;
            dxy += w * disp.w;
            sx += w * der.x;
            sy += w * der.y;
            dxx += w * der.z;
            dyy += w * der.w;
        }
        pos = float3(p + sideways * d.xy, camera.w + d.z);
        n = cross(float3(1.0 + dxx, dxy, sx), float3(dxy, 1.0 + dyy, sy));
        // The swell at the shore (its distance's way out to sea from the next texels)
        if (coast.w > 0.5)
        {
            const float4 east = CoastAt(p + float2(coast.z, 0.0)), north = CoastAt(p + float2(0.0, coast.z));
            const float2 grad = float2(east.w, north.w) - shore.w;
            const OceanShoreWave sw = OceanShore(shore, grad / max(length(grad), 1e-4), p, asfloat(where.z), spare.yzw, 2.0 * spacing);
            pos.z += sw.height;
            // The surf near the camera (pt_ocean_surf.hlsl): its simulated surface in place of the shore's waves, over
            // the open sea's
            float2 surfSlope = sw.slope;
            const float show = SurfWeight(p, surf.xyz);
            const float2 toSurf = 1.0 / (surf.z * SURF_CELLS);
            if (show > 0.0)
            {
                const float4 s = oceanShow.SampleLevel(clampSampler, (p - surf.xy) * toSurf, 0.0);
                pos.z = lerp(pos.z, camera.w + d.z + s.x, show);
                surfSlope = lerp(sw.slope, s.yz, show);
            }
            // Over land near the water's line: a little over the land (by what a cell's slant could take from it), so
            // no triangle hides water under the land; pt_primary.hlsl looks through it where the water has not come
            // (pt_water.hlsli OceanDryAt), so the edge is the water's line, not the grid's triangles. The surf's
            // surface too: without it the sheet went under the sand between a wet vertex and a dry one, along the
            // triangles (2026-12-14)
            // The level's bed under the sea level as the land (SurfGround), as deep as a wave's draw-back lays it bare
            const float ground = SurfGround(shore);
            if (!vessel && (shore.y > 0.0 || (show > 0.5 && ground > -3.0 * spare.w)))
            {
                const float landSlope = length(float2(SurfGround(east), SurfGround(north)) - ground) / coast.z;
                const float over = ground + 2.0 + min(0.5 * spacing * landSlope, spacing);
                // In the surf: over all the land the water may come to (three times the swash's reach over the sea
                // level: a storm's run-up on a steep beach), and level at that height inside higher land. Only where the surface was already
                // near the land's height, a vertex up a bank stayed under the sea level and its triangles cut the
                // water off along themselves: a sawtooth where the shore is steep
                if (show > 0.5)
                {
                    // ...but beside water no higher than a little over that water (the highest of the wet vertices
                    // round it; wet as pt_water.hlsli OceanDryAt has it). Up a rock's face the vertex stood as high
                    // as the swash may run, a man's height over the water a cell away, and the triangle between them
                    // was a shard of water standing against the rock wherever the coast map's texel still had it wet
                    // (the user, 2026-12-14: "these steep triangles [...] noticed this on rocks on lighthouse too").
                    // Level with its water the sheet runs into the rock, and the rock itself is its edge. A beach rises
                    // less than this in a cell: nothing changes there
                    float beside = -1e6;
                    [unroll]
                    for (int k = 0; k < 8; ++k)
                    {
                        const float2 q = p + spacing * float2(k < 3 ? -1.0 : k < 5 ? 0.0 : 1.0, k == 0 || k == 3 || k == 5 ? -1.0 : k == 1 || k == 6 ? 0.0 : 1.0);
                        const float there = oceanShow.SampleLevel(clampSampler, (q - surf.xy) * toSurf, 0.0).x;
                        if (there >= SurfGround(CoastAt(q)) + 0.3)
                            beside = max(beside, there);
                    }
                    const float cap = min(3.0 * spare.w + spacing, beside > -1e5 ? beside + 2.0 + 0.6 * spacing : 1e6);
                    pos.z = max(pos.z, camera.w + min(over, cap));
                }
                else if (pos.z > camera.w + ground - spacing)
                    pos.z = max(pos.z, camera.w + over);
            }
            n = float3(n.xy / max(n.z, 0.05) - surfSlope, 1.0);
        }
        n = normalize(n);
    }
    const uint at = where.x + (level * OCEAN_SIDE * OCEAN_SIDE + index) * 32u;
    if (skip)
        pos.x = asfloat(0x7FC00000u);   // NaN: its triangles are inactive
    vertexOut.Store3(at, asuint(pos));
    vertexOut.Store3(at + 12u, asuint(n));
    vertexOut.Store2(at + 24u, asuint(p));
}

[RootSignature(OCEAN_GRID_RS)]
[numthreads(64, 1, 1)]
void IndicesCS(uint3 id : SV_DispatchThreadID)
{
    const uint level = id.y;
    const uint cell = id.x;
    if (cell >= 2u * OCEAN_HALF * 2u * OCEAN_HALF || float(level) >= lengths.w)
        return;
    const uint cx = cell % (2u * OCEAN_HALF), cy = cell / (2u * OCEAN_HALF);
    const uint base = level * OCEAN_SIDE * OCEAN_SIDE;
    const uint v00 = base + cy * OCEAN_SIDE + cx, v10 = v00 + 1u, v01 = v00 + OCEAN_SIDE, v11 = v01 + 1u;
    const uint at = where.y + (level * 4u * OCEAN_HALF * OCEAN_HALF + cell) * 24u;
    // The diagonal alternates (no grain along one direction); counter-clockwise from above
    if (((cx ^ cy) & 1u) == 0u)
    {
        indexOut.Store3(at, uint3(v00, v10, v11));
        indexOut.Store3(at + 12u, uint3(v00, v11, v01));
    }
    else
    {
        indexOut.Store3(at, uint3(v00, v10, v01));
        indexOut.Store3(at + 12u, uint3(v10, v11, v01));
    }
}

// The seabed's height at a coast map point (world xy), NaN where there is none
float SeabedHeight(float2 p)
{
    // A ship at sea (where.w): the sea's bed, as deep as it is, under the ship too. Left out under it, the water beside
    // the ship and the sheet looked through inside it showed the sky under the level
    if (where.w != 0u)
        return camera.w - spare.x - SEABED_UNDER;
    const float4 c = CoastAt(p);
    if (c.y == 0.0)
        return asfloat(0x7FC00000u);
    if (c.y < 0.0)
        return camera.w - max(c.x, 1.0) - SEABED_UNDER;
    // Under land: just under the sea level, or as deep as the water a cell away is (a rock's face straight into deep
    // water: the storm's troughs at its foot go lower than the sea level less a little, and the seabed's triangles
    // reach out past the face; they stood through the troughs)
    const float cell = coast.z * 2048.0 / SEABED_CELLS;
    float h = camera.w - 20.0 - SEABED_UNDER;
    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            const float4 n = CoastAt(p + float2(x, y) * cell);
            if (n.y < 0.0)
                h = min(h, camera.w - max(n.x, 1.0) - SEABED_UNDER);
        }
    }
    return h;
}

[RootSignature(OCEAN_GRID_RS)]
[numthreads(64, 1, 1)]
void SeabedCS(uint3 id : SV_DispatchThreadID)
{
    const uint index = id.x;
    if (index >= SEABED_SIDE * SEABED_SIDE)
        return;
    const int2 ij = int2(index % SEABED_SIDE, index / SEABED_SIDE);
    const float span = coast.z * 2048.0;
    const float cell = span / SEABED_CELLS;
    const float2 centre = coast.xy + 0.5 * span;
    float3 pos, n = float3(0, 0, 1);
    if (any(ij == 0) || any(ij == SEABED_SIDE - 1))
        pos = float3(centre + normalize(float2(ij) - 0.5 * (SEABED_SIDE - 1)) * OCEAN_HORIZON, camera.w - spare.x);
    else
    {
        // Just inside the map's edge at the border, so it reads the map and not the open sea outside it
        const float2 p = coast.xy + clamp(float2(ij - 1) * cell, 0.5 * coast.z, span - 0.5 * coast.z);
        pos = float3(p, SeabedHeight(p));
        const float hx = SeabedHeight(p + float2(cell, 0.0)) - SeabedHeight(p - float2(cell, 0.0));
        const float hy = SeabedHeight(p + float2(0.0, cell)) - SeabedHeight(p - float2(0.0, cell));
        if (!isnan(hx) && !isnan(hy))
            n = normalize(float3(-hx, -hy, 2.0 * cell));
    }
    const uint at = where.x + index * 32u;
    vertexOut.Store3(at, asuint(pos));
    vertexOut.Store3(at + 12u, asuint(n));
    vertexOut.Store2(at + 24u, asuint(pos.xy / 512.0));
}

[RootSignature(OCEAN_GRID_RS)]
[numthreads(64, 1, 1)]
void SeabedIndicesCS(uint3 id : SV_DispatchThreadID)
{
    const uint cell = id.x;
    if (cell >= (SEABED_SIDE - 1) * (SEABED_SIDE - 1))
        return;
    const uint cx = cell % (SEABED_SIDE - 1), cy = cell / (SEABED_SIDE - 1);
    const uint v00 = cy * SEABED_SIDE + cx, v10 = v00 + 1u, v01 = v00 + SEABED_SIDE, v11 = v01 + 1u;
    const uint at = where.y + cell * 24u;
    if (((cx ^ cy) & 1u) == 0u)
    {
        indexOut.Store3(at, uint3(v00, v10, v11));
        indexOut.Store3(at + 12u, uint3(v00, v11, v01));
    }
    else
    {
        indexOut.Store3(at, uint3(v00, v10, v01));
        indexOut.Store3(at + 12u, uint3(v10, v11, v01));
    }
}

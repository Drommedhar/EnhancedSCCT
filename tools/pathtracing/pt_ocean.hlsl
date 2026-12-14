// The ocean's coast map (docs/PathTracing_Ocean_Plan.md step 1): what lies under and around the sea, once per level, from
// rays into the level's geometry. A square of OCEAN_COAST x OCEAN_COAST texels over the level (coast.x, .y: its corner,
// world units; .z: a texel's side), the sea level coast.w.
// ColumnCS: rows of it (rows.x the first, rows.y how many) a frame. A walk down through the surfaces from OCEAN_TOP over the
//   sea level to it: the point at the sea level is inside something (rock, a floor that stands on nothing under it) when
//   the last surface crossed faced up (the walk went into it), in the open when it faced down (out of it: a cave's roof, a
//   pier's deck) or there was none. Inside is land, as high as that surface. (A floor with nothing under it, a room hung
//   over the sea, is land too: level rays from under it cannot tell it from terrain that ends over the sea.) In the open a ray down from the sea level
//   gives the ground under the water (its depth; -1 where it meets none: the seabed of ShoreCS), and a first surface that
//   faces down there is a rock's inside (land). The texel's seed for the shore's distance: itself where it is land.
// SealCS: water the CPU found shut off from the open sea (a cellar under the sea level: pt_backend_render.cpp
//   OceanCoastStep, a fill from the map's edge through the water) is land: its seed (uploaded) is set
// ShelterCS: rows of it a frame: how open the water is to the sea: OCEAN_SHELTER_RAYS level rays just over the water, how
//   far each gets (up to OCEAN_REACH), and one ray up (a roof: a cave)
// JumpCS: one step of the jump flood (rows.x the step): each texel keeps the nearest land seed of itself and its eight
//   neighbours that far away
// ShoreCS: the distance to the shore from that seed, signed (+ water, - land); where the level has no ground under the water
//   the seabed falls from the shore at OceanShelfSlope (rows.w) down to OceanSeabedDepth (rows.z)
// The map (RGBA16F): x the water's depth under the sea level (0 on land), y the land's height over the sea level (-1 over
// water), z how open the water is (0..1, 0 on land), w the distance to the shore (units, + water, - land).
//
// A ship at sea (OceanVessel, rows.z's top bit: the cargo ship): a hollow shell of rooms, with no outer skin, that the
// walk down cannot tell from the sea (a room's walls stand upright: no column crosses them, and at the water's line most
// of the ship is the air of its rooms). There the ship is what the level has at the sea level (a floor, a crate:
// VESSEL_OVER, VESSEL_UNDER), and all that its walls shut off from the open sea: ColumnCS notes for each water texel
// whether a wall stands between it and the next one east and north (level rays at three heights about the sea level),
// and the CPU's fill stops at them. A texel walled in all round but for a gap (a passage whose walls have a hole to the
// void between the ship's rooms: the fill gets in there) is the ship too: of VESSEL_RAYS level rays from it, fewer than
// VESSEL_OPEN get VESSEL_REACH units away. What lies wholly under the sea level is under the sea: the water's depth over it is
// in the map, and the waves flatten over it as they do over a shoal, so they do not come down through its ceiling
// (the cargo ship's lower decks are wider than its hull above them, and its hull's plates end 60 units under the
// water's line). The map of a ship: y VESSEL_LAND inside it (-1 over water), x the water's depth over what the level
// has under it (OceanSeabedDepth where it has nothing, and inside the ship), z the distance to the ship (units, +
// water, - inside), w +-VESSEL_FAR: no shore, so the storm's waves are whole up to it (pt_ocean_shore.hlsli
// OceanOpenWaves) and nothing of the shore's is there.

#include "pt_shared.hlsli"

#define OCEAN_RS PT_RS_BASE ", DescriptorTable(UAV(u0, space=7, numDescriptors=3, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "RootConstants(num32BitConstants=8, b1)"

#define OCEAN_COAST          2048        // pt_backend_render.cpp OceanCoastSize
#define OCEAN_SWASH          600.0       // units over the sea level the land's height is looked for (the waves' run up)
#define OCEAN_SHELTER_RAYS   16
#define OCEAN_REACH          6000.0      // units: a level ray that gets this far has open sea before it
#define OCEAN_ROOF           4000.0      // units: a roof closer than this over the water makes it a cave's
#define OCEAN_NO_SEED        0xFFFFFFFFu
#define OCEAN_TOP            20000.0     // units over the sea level the walk down starts
#define OCEAN_CROSSINGS      32          // surfaces it crosses at most
#define OCEAN_NEAR_DEPTH     20.0        // the seabed's least depth at the shore
#define VESSEL_BIT           0x80000000u // rows.z: the level is a ship at sea
// Units over and under the sea level in which what the level has is the ship. Narrow: a floor well under the sea level
// with no walls round it is under water (the cargo ship's lowest deck reaches out past its bow's plates, 200 units
// under the water's line: with 200 here the sea stopped at that deck's edge, a hole round the bow, 2026-12-14)
#define VESSEL_OVER          60.0
#define VESSEL_UNDER         40.0
#define VESSEL_WALLS_LOW     -30.0       // the heights over the sea level at which the walls between texels are
#define VESSEL_WALLS_HIGH    60.0        // looked for, and at the sea level
#define VESSEL_RAYS          16          // level rays from a texel, to tell a room with a gap in its walls from the sea
#define VESSEL_OPEN          4           // ...of which this many get away from open water (beside a hull: half of them)
#define VESSEL_REACH         3000.0      // units
#define VESSEL_LAND          30000.0     // the ship's inside, as land this high: always dry (pt_water.hlsli OceanDryAt)
#define VESSEL_FAR           30000.0     // its map's w: no shore within reach
#define VESSEL_WATER         0xFFFFFFF0u // a water texel's seed for the fill: | 1 a wall to the texel east, | 2 north

RWTexture2D<float4> coastMap   : register(u0, space7);
RWTexture2D<uint>   coastSeeds[2] : register(u1, space7);   // the nearest land texel (x | y << 16), alternate steps

cbuffer OceanCoast : register(b1)
{
    float4 coast;      // the map's corner (xy, world), a texel's side, the sea level
    uint4  rows;       // ColumnCS, ShelterCS: the first row, the rows; JumpCS: the step, the seeds it reads (0, 1);
                       // z: the seabed's depth (OceanSeabedDepth), w: its slope from the shore (asfloat, OceanShelfSlope)
};

float2 TexelWorld(uint2 texel)
{
    return coast.xy + (float2(texel) + 0.5) * coast.z;
}

bool Vessel()
{
    return (rows.z & VESSEL_BIT) != 0u;
}

float SeabedDepth()
{
    return float(rows.z & ~VESSEL_BIT);
}

// Whether the surface a ray met faces along it (the ray leaves a solid there)
bool FacesAlong(Hit h, float3 dir)
{
    const InstanceRecord inst = instances[h.instance];
    const Triangle tri = LoadTriangle(inst, h.primitive, h.bary);
    float3 n = mul(tri.n, h.worldToObject);
    if (dot(n, n) < 1e-12)
        n = mul((float3x3)h.objectToWorld, cross(tri.p1 - tri.p0, tri.p2 - tri.p0));
    return dot(n, dir) > 0.0;
}

// The first surface a ray meets and whether it faces along the ray (the ray starts inside a solid)
bool Meet(float3 origin, float3 dir, float reach, out float t, out bool facesAlong)
{
    t = reach;
    facesAlong = false;
    const Hit h = TraceTrianglesRange(origin, dir, 0.0, reach, MASK_SECONDARY);
    if (!h.hit)
        return false;
    t = h.t;
    facesAlong = FacesAlong(h, dir);
    return true;
}

[RootSignature(OCEAN_RS)]
[numthreads(8, 8, 1)]
void ColumnCS(uint3 id : SV_DispatchThreadID)
{
    const uint2 texel = uint2(id.x, rows.x + id.y);
    if (id.y >= rows.y || texel.y >= OCEAN_COAST)
        return;
    const float2 xy = TexelWorld(texel);
    const float level = coast.w;
    const float3 down = float3(0, 0, -1);

    if (Vessel())
    {
        // A ship: what the level has about the water's line is it
        if (TraceTrianglesRange(float3(xy, level + VESSEL_OVER), down, 0.0, VESSEL_OVER + VESSEL_UNDER, MASK_SECONDARY).hit)
        {
            coastMap[texel] = float4(0.0, VESSEL_LAND, 0.0, 0.0);
            coastSeeds[0][texel] = texel.x | (texel.y << 16);
            return;
        }
        // Walled in all round but for a gap: the ship. The four ways along the map first: open water has most of them free
        const float3 eye = float3(xy, level + 10.0);
        uint shut = 0u;
        [unroll]
        for (uint a = 0u; a < 4u; ++a)
        {
            const float3 way = float3(a == 0u ? 1.0 : a == 1u ? -1.0 : 0.0, a == 2u ? 1.0 : a == 3u ? -1.0 : 0.0, 0.0);
            if (TraceTrianglesRange(eye, way, 0.0, VESSEL_REACH, MASK_SECONDARY).hit)
                ++shut;
        }
        if (shut >= 3u)
        {
            uint free = 4u - shut;
            for (uint r = 0u; r < VESSEL_RAYS && free < VESSEL_OPEN; ++r)
            {
                if ((r & 3u) == 0u)
                    continue;   // the four above
                const float turn = float(r) * (6.2831853 / VESSEL_RAYS);
                if (!TraceTrianglesRange(eye, float3(cos(turn), sin(turn), 0.0), 0.0, VESSEL_REACH, MASK_SECONDARY).hit)
                    ++free;
            }
            if (free < VESSEL_OPEN)
            {
                coastMap[texel] = float4(0.0, VESSEL_LAND, 0.0, 0.0);
                coastSeeds[0][texel] = texel.x | (texel.y << 16);
                return;
            }
        }
        // ...and the walls between this texel and the next ones, for the fill
        uint walls = 0u;
        [unroll]
        for (int i = -1; i <= 1; ++i)
        {
            const float3 from = float3(xy, level + (i < 0 ? VESSEL_WALLS_LOW : i > 0 ? VESSEL_WALLS_HIGH : 0.0));
            if (TraceTrianglesRange(from, float3(1, 0, 0), 0.0, coast.z, MASK_SECONDARY).hit)
                walls |= 1u;
            if (TraceTrianglesRange(from, float3(0, 1, 0), 0.0, coast.z, MASK_SECONDARY).hit)
                walls |= 2u;
        }
        // The water's depth over what lies under it (-1: nothing, ShoreCS's seabed)
        const Hit under = TraceTrianglesRange(float3(xy, level), down, 0.0, SeabedDepth(), MASK_SECONDARY);
        coastMap[texel] = float4(under.hit ? max(under.t, 1.0) : -1.0, -1.0, 0.0, 0.0);
        coastSeeds[0][texel] = VESSEL_WATER | walls;
        return;
    }

    // The walk down to the sea level
    const float3 top = float3(xy, level + OCEAN_TOP);
    float t = 0.0;
    bool crossed = false, inside = false;
    float enteredAt = 0.0;   // over the sea level, where the walk last went into something
    for (uint i = 0; i < OCEAN_CROSSINGS; ++i)
    {
        const Hit h = TraceTrianglesRange(top, down, t + 0.05, OCEAN_TOP - 1.0, MASK_SECONDARY);
        if (!h.hit)
            break;
        t = h.t;
        crossed = true;
        inside = !FacesAlong(h, down);
        if (inside)
            enteredAt = OCEAN_TOP - h.t;
    }

    float depth = 0.0, height = -1.0;
    if (crossed && inside)
        height = enteredAt;
    else
    {
        // In the open at the sea level: the ground under it
        float under;
        bool along;
        if (Meet(float3(xy, level + 1.0), down, SeabedDepth(), under, along))
        {
            // (the ray starts a unit over the sea level)
            if (along)
                height = 0.0;                       // inside a rock under the sea level
            else if (under < 1.0)
                height = max(1.0 - under, 0.05);    // ground a hair over the sea level: a beach's edge. As a rock's
                                                    // inside (0: under half a unit down) it stood in the surf as posts
                                                    // along the water's line, 16 on the lighthouse's beach, holes in
                                                    // the swash's sheet (2026-12-14)
            else
                depth = under;
        }
        else
            depth = -1.0;       // none: ShoreCS's seabed
    }
    const bool land = height >= 0.0;
    coastMap[texel] = float4(depth, height, 0.0, 0.0);
    coastSeeds[0][texel] = land ? (texel.x | (texel.y << 16)) : OCEAN_NO_SEED;
}

[RootSignature(OCEAN_RS)]
[numthreads(8, 8, 1)]
void SealCS(uint3 id : SV_DispatchThreadID)
{
    const uint2 texel = id.xy;
    if (any(texel >= OCEAN_COAST))
        return;
    const float4 m = coastMap[texel];
    if (m.y < 0.0 && coastSeeds[0][texel] != OCEAN_NO_SEED)
        coastMap[texel] = float4(0.0, Vessel() ? VESSEL_LAND : 0.0, 0.0, 0.0);
}

[RootSignature(OCEAN_RS)]
[numthreads(8, 8, 1)]
void ShelterCS(uint3 id : SV_DispatchThreadID)
{
    const uint2 texel = uint2(id.x, rows.x + id.y);
    if (id.y >= rows.y || texel.y >= OCEAN_COAST)
        return;
    float4 m = coastMap[texel];
    if (m.y >= 0.0 || Vessel())
    {
        // (a ship: the open sea all round it; ShoreCS writes z)
        m.z = 0.0;
        coastMap[texel] = m;
        return;
    }
    const float3 origin = float3(TexelWorld(texel), coast.w + 40.0);
    // The rays' start turns from texel to texel, so the map holds no pattern of the fixed directions
    const float turn = frac(sin(dot(float2(texel), float2(12.9898, 78.233))) * 43758.5453) * (6.2831853 / OCEAN_SHELTER_RAYS);
    float open = 0.0;
    for (uint i = 0; i < OCEAN_SHELTER_RAYS; ++i)
    {
        const float a = turn + i * (6.2831853 / OCEAN_SHELTER_RAYS);
        float t;
        bool along;
        Meet(origin, float3(cos(a), sin(a), 0.0), OCEAN_REACH, t, along);
        open += saturate(t / OCEAN_REACH);
    }
    open /= OCEAN_SHELTER_RAYS;
    float up;
    bool upAlong;
    if (Meet(origin, float3(0, 0, 1), OCEAN_ROOF, up, upAlong) && !upAlong)
        open *= 0.25 + 0.75 * saturate(up / OCEAN_ROOF);
    m.z = open;
    coastMap[texel] = m;
}

[RootSignature(OCEAN_RS)]
[numthreads(8, 8, 1)]
void JumpCS(uint3 id : SV_DispatchThreadID)
{
    const int2 texel = int2(id.xy);
    if (any(texel >= OCEAN_COAST))
        return;
    const int step = int(rows.x);
    const uint read = rows.y;
    uint best = coastSeeds[read][texel];
    float bestD = 1e30;
    if (best != OCEAN_NO_SEED)
    {
        const float2 d = float2(int2(best & 0xFFFFu, best >> 16) - texel);
        bestD = dot(d, d);
    }
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            const int2 at = texel + int2(x, y) * step;
            if ((x == 0 && y == 0) || any(at < 0) || any(at >= OCEAN_COAST))
                continue;
            const uint seed = coastSeeds[read][at];
            if (seed == OCEAN_NO_SEED)
                continue;
            const float2 d = float2(int2(seed & 0xFFFFu, seed >> 16) - texel);
            const float dd = dot(d, d);
            if (dd < bestD)
            {
                bestD = dd;
                best = seed;
            }
        }
    coastSeeds[1 - read][texel] = best;
}

[RootSignature(OCEAN_RS)]
[numthreads(8, 8, 1)]
void ShoreCS(uint3 id : SV_DispatchThreadID)
{
    const int2 texel = int2(id.xy);
    if (any(texel >= OCEAN_COAST))
        return;
    float4 m = coastMap[texel];
    const uint seed = coastSeeds[rows.y][texel];
    const bool land = m.y >= 0.0;
    if (Vessel())
    {
        // A ship: the distance to it in z (inside it: the seeds hold the ship's texels, so only that it is inside), no
        // shore in w, deep water all round
        const float far = seed == OCEAN_NO_SEED ? VESSEL_FAR : length(float2(int2(seed & 0xFFFFu, seed >> 16) - texel)) * coast.z;
        m = land ? float4(SeabedDepth(), VESSEL_LAND, -coast.z, -VESSEL_FAR)
                 : float4(m.x < 0.0 ? SeabedDepth() : m.x, -1.0, min(far, VESSEL_FAR), VESSEL_FAR);
    }
    else if (land)
    {
        // Land: how far in from the water. The seeds hold land, so a land texel's distance to the water is not in them;
        // its own height over the sea stands for it (the beach's slope), as a small negative distance
        m.w = -max(m.y, coast.z);
    }
    else
    {
        m.w = seed == OCEAN_NO_SEED ? 1e5 : length(float2(int2(seed & 0xFFFFu, seed >> 16) - texel)) * coast.z;
        // No ground under the water: the seabed, falling from the shore
        if (m.x < 0.0)
            m.x = clamp(m.w * asfloat(rows.w), OCEAN_NEAR_DEPTH, SeabedDepth());
    }
    coastMap[texel] = m;
}

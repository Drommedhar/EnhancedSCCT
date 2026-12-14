// The ocean's surf (docs/PathTracing_Ocean_Plan.md, step 3 again, 2026-12-14): the water near the camera where it meets the
// shore is simulated, not drawn from a formula. A grid of SURF_CELLS x SURF_CELLS cells round the camera (domain.z units
// a cell) holds the shallow-water equations over the coast map's ground (pt_ocean.hlsl): each cell the water's depth, the
// flow through its two far faces (a staggered grid) and its foam. The swell comes in at the grid's edge (held there to
// pt_ocean_shore.hlsli's waves over SURF_RING cells), and from there the water does the rest by itself: the waves slow
// and steepen as it shallows, turn towards the shore, break into fronts that run in, wash up the sand, drain back, meet
// the next one, and wrap round rocks. After Chentanez and Mueller, "Real-time simulation of large bodies of water with
// small bodies" (2010): the flow carried along itself (semi-Lagrangian, so no step is too long for it), then pushed by
// the surface's slope; the depth moved by the flow through the faces, each face carrying its upwind cell's depth. The
// flow is kept under a quarter cell a step, so no cell gives more water than it holds.
// VelocityCS: a step's first half: the flow. The first one of a frame also moves the grid with the camera (shift: a cell
//   that was outside it starts as the shore's waves; all of them at a reset).
// HeightCS: its second half: the depth; the foam (made where a front rises fast or a thin sheet runs fast, carried with the
//   flow, dying over tune.x seconds); the hold on the grid's edge; the sand drinking the thin water left on it.
// ResolveCS: the surface the tracing passes and the mesh read (pt_water.hlsli, pt_ocean_grid.hlsl): each cell its water's
//   height over the sea level (a dry cell: its wet neighbours', so the surface goes on level under the land and the
//   water's edge is where the land's own geometry comes through it), its slope and its foam.
// PatternCS: the foam's pattern, once: r the amount of foam a point needs to be white (lace), g slow patches, b clumps.
// WakeCS, WakeResolveCS: a ship at sea in place of a shore (OceanVessel): its wake in the grid, below.

#define OCEAN_SURF_RS "RootFlags(0), RootConstants(num32BitConstants=24, b0), " \
    "DescriptorTable(SRV(t0)), DescriptorTable(SRV(t1)), DescriptorTable(UAV(u0)), " \
    "StaticSampler(s0, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP)"

#include "pt_ocean_shore.hlsli"

#define SURF_WALL     4000.0    // a cellar's or a rock's inside under the sea level: ground no wave gets over
#define SURF_DRY      0.05      // units of water under which a cell is dry
#define SURF_CLIMB    1.0       // the steepest dry ground (rise per run) the water's front runs up (VelocityCS)
#define SURF_PATTERN  512

Texture2D<float4>   stateIn  : register(t0);   // x depth, y the flow through the +x face, z through the +y face, w foam
Texture2D<float4>   coastMap : register(t1);   // pt_ocean.hlsl
RWTexture2D<float4> stateOut : register(u0);
SamplerState clampSampler : register(s0);

cbuffer OceanSurf : register(b0)
{
    float4 coast;    // the coast map: its corner (xy, world), a texel's side, the sea level
    float4 domain;   // the grid: its first cell's corner (xy, world), a cell's side, the step (seconds)
    int4   shift;    // VelocityCS: xy the cells the grid moved since the state was written, z 1: start afresh
    float4 swell;    // the swell at the shore (pt_ocean_shore.hlsli OceanShore): height, period, reach; w the time
    float4 tune;     // x the foam's life (seconds), y the ground's drag, z units a second the land drinks, w the edge's hold (1/s)
    float4 spare;    // x units off the shore: nearer, the water is its own; past y held to the swell (HeightCS;
                     // OceanSurfWidth and 2.2 of it. Nearer than 600 and 1500, no wave broke before the beach)
                     // The wake's passes (WakeCS, WakeResolveCS): swell: xy the way the ship's bow points, z its speed
                     // (units a second), w the time; tune: x the foam's life, y how much wake, z half the ship's beam;
                     // spare: its bow (xy) and stern (zw) on its middle line
};

float4 CoastAt(float2 p)
{
    const float2 uv = (p - coast.xy) / (coast.z * 2048.0);
    if (any(uv < 0.0) || any(uv > 1.0))
        return float4(1e4, -1.0, 1.0, 1e5);
    return coastMap.SampleLevel(clampSampler, uv, 0.0);
}

// The ground at a world point, over the sea level
float Ground(float2 p)
{
    const float2 uv = (p - coast.xy) / (coast.z * 2048.0);
    if (any(uv < 0.0) || any(uv > 1.0))
        return -SURF_DEEP;
    // Shut off from the sea (the map's texel there, unfiltered: land at exactly the sea level)
    if (coastMap.Load(int3(min(int2(uv * 2048.0), 2047), 0)).y == 0.0)
        return SURF_WALL;
    const float4 c = coastMap.SampleLevel(clampSampler, uv, 0.0);
    return c.y >= 0.0 ? c.y : -ShoreDepth(c);
}

float2 CellCentre(int2 cell)
{
    return domain.xy + (float2(cell) + 0.5) * domain.z;
}

// The shore's waves at a cell (pt_ocean_shore.hlsli) as a state: what the grid starts as and is held to at its edge
float4 Waves(float2 p, float ground)
{
    if (ground >= 0.0)
        return 0.0;
    const float4 here = CoastAt(p);
    const float2 grad = float2(CoastAt(p + float2(coast.z, 0.0)).w, CoastAt(p + float2(0.0, coast.z)).w) - here.w;
    const float2 away = grad / max(length(grad), 1e-4);
    const OceanShoreWave w = OceanShore(here, away, p, swell.w, swell.xyz, 2.0 * domain.z);
    // Only the swell on its way in: close to the shore the formula's water is its swash (a sheet at one height, up to
    // the reach over the sea level), which here stood as a ridge along every shore and fell outwards as one great ring.
    // The grid's own water does the last of the way
    const float height = w.height * saturate((here.w - SHORE_BLEND) / 400.0) * saturate(-ground / 60.0);
    const float depth = max(height - ground, 0.0);
    // A wave running in: the water under its crest moves with it, by the height's share of the depth
    const float2 flow = -away * height * sqrt(SHORE_GRAVITY / max(depth, 40.0));
    return float4(depth, flow, 0.0);
}

int2 Inside(int2 cell)
{
    return clamp(cell, 0, SURF_CELLS - 1);
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void VelocityCS(uint3 id : SV_DispatchThreadID)
{
    const int2 cell = id.xy;
    if (any(cell >= SURF_CELLS))
        return;
    const int2 src = cell + shift.xy;
    const float2 p = CellCentre(cell);
    const float b0 = Ground(p);
    if (shift.z != 0 || any(src < 0) || any(src >= SURF_CELLS))
    {
        stateOut[cell] = Waves(p, b0);
        return;
    }
    const float dx = domain.z, dt = domain.w;
    const float4 s0 = stateIn[src];
    const float4 sx = stateIn[Inside(src + int2(1, 0))];
    const float4 sy = stateIn[Inside(src + int2(0, 1))];
    const float bx = Ground(p + float2(dx, 0.0));
    const float by = Ground(p + float2(0.0, dx));
    const float e0 = b0 + s0.x, ex = bx + sx.x, ey = by + sy.x;
    const float limit = 0.25 * dx / dt;

    // The flow through the +x face: carried along itself, then pushed by the surface's slope.
    // At the water's front (a wet cell beside a dry one) the face takes the speed of the water behind it, and the
    // ground's rise slows it as it would a ball rolled up it: so the swash runs up the sand on the speed it came in
    // with. Shut wherever the dry cell's ground stood over the water beside it, as it was first, the face never had
    // a speed of its own to carry, a sheet thinner than a cell's rise (4 units on the lighthouse's beach) stopped dead,
    // and the water's edge stood at the sea level's line, 10 units up at most (the user, 2026-12-14: "water needs to
    // go higher up on the shore"). Still shut: ground steeper than SURF_CLIMB (rock, walls), and any flow out of a dry
    // cell
    const bool wet0 = s0.x > SURF_DRY, wetx = sx.x > SURF_DRY, wety = sy.x > SURF_DRY;
    float u = 0.0;
    if ((wet0 || wetx) && !(!wet0 && b0 - ex > SURF_CLIMB * dx) && !(!wetx && bx - e0 > SURF_CLIMB * dx))
    {
        const float across = 0.25 * (s0.z + sx.z + stateIn[Inside(src + int2(0, -1))].z + stateIn[Inside(src + int2(1, -1))].z);
        const float2 back = float2(src) + float2(1.0, 0.5) - dt / dx * float2(s0.y, across);
        u = stateIn.SampleLevel(clampSampler, (back - float2(0.5, 0.0)) / SURF_CELLS, 0.0).y;
        if (wet0 && !wetx)
            u = max(u, max(stateIn[Inside(src - int2(1, 0))].y, 0.0));
        else if (wetx && !wet0)
            u = min(u, min(sx.y, 0.0));
        u -= SHORE_GRAVITY * dt * (ex - e0) / dx;
        const float depth = max(u > 0.0 ? s0.x : sx.x, 2.0);
        u /= 1.0 + dt * tune.y * abs(u) / depth;
        u = clamp(u, -limit, limit);
        if ((u > 0.0 && !wet0) || (u < 0.0 && !wetx))
            u = 0.0;
    }
    float v = 0.0;
    if ((wet0 || wety) && !(!wet0 && b0 - ey > SURF_CLIMB * dx) && !(!wety && by - e0 > SURF_CLIMB * dx))
    {
        const float across = 0.25 * (s0.y + sy.y + stateIn[Inside(src + int2(-1, 0))].y + stateIn[Inside(src + int2(-1, 1))].y);
        const float2 back = float2(src) + float2(0.5, 1.0) - dt / dx * float2(across, s0.z);
        v = stateIn.SampleLevel(clampSampler, (back - float2(0.0, 0.5)) / SURF_CELLS, 0.0).z;
        if (wet0 && !wety)
            v = max(v, max(stateIn[Inside(src - int2(0, 1))].z, 0.0));
        else if (wety && !wet0)
            v = min(v, min(sy.z, 0.0));
        v -= SHORE_GRAVITY * dt * (ey - e0) / dx;
        const float depth = max(v > 0.0 ? s0.x : sy.x, 2.0);
        v /= 1.0 + dt * tune.y * abs(v) / depth;
        v = clamp(v, -limit, limit);
        if ((v > 0.0 && !wet0) || (v < 0.0 && !wety))
            v = 0.0;
    }
    stateOut[cell] = float4(s0.x, u, v, s0.w);
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void HeightCS(uint3 id : SV_DispatchThreadID)
{
    const int2 cell = id.xy;
    if (any(cell >= SURF_CELLS))
        return;
    const float dx = domain.z, dt = domain.w;
    const float4 s0 = stateIn[cell];
    const float4 sl = stateIn[Inside(cell - int2(1, 0))];
    const float4 sd = stateIn[Inside(cell - int2(0, 1))];
    const float hr = stateIn[Inside(cell + int2(1, 0))].x;
    const float hu = stateIn[Inside(cell + int2(0, 1))].x;
    // At the grid's first row and column nothing comes in from outside
    const float ul = cell.x > 0 ? sl.y : 0.0, vd = cell.y > 0 ? sd.z : 0.0;
    const float ur = s0.y, vu = s0.z;
    // Each face carries its upwind cell's depth
    const float outflow = (ur > 0.0 ? s0.x : hr) * ur - (ul > 0.0 ? sl.x : s0.x) * ul
                    + (vu > 0.0 ? s0.x : hu) * vu - (vd > 0.0 ? sd.x : s0.x) * vd;
    float depth = max(s0.x - dt / dx * outflow, 0.0);
    const float2 p = CellCentre(cell);
    const float ground = Ground(p);
    // The land drinks what is left on it
    if (ground > 0.0)
        depth = max(depth - dt * tune.z, 0.0);

    // The foam: carried with the flow, dying; made where a front rises fast (a broken wave's face) and where a thin sheet
    // runs fast (the swash, the water round a rock)
    const float2 flow = 0.5 * float2(ul + ur, vd + vu);
    const float2 back = float2(cell) + 0.5 - dt / dx * flow;
    float foam = stateIn.SampleLevel(clampSampler, back / SURF_CELLS, 0.0).w;
    foam *= exp(-dt / (depth > SURF_DRY ? tune.x : 0.25 * tune.x));
    // A front is broken where the surface rises faster than a share of the waves' speed there (a swell's own rise is a
    // small share of it at any depth; a bore's face passes a cell at about that speed, a step high)
    const float rise = (depth - s0.x) / dt;
    const float front = saturate((rise / sqrt(SHORE_GRAVITY * max(depth, 6.0)) - 0.45) / 0.3);
    const float thin = saturate(1.0 - depth / 14.0) * saturate((length(flow) - 50.0) / 120.0) * step(SURF_DRY, depth);
    // (not where the water is held to the swell, below: that is no breaking wave, and its crests stood as bands of foam
    // over all the open water)
    const int2 from = min(cell, SURF_CELLS - 1 - cell);
    const float e = float(min(from.x, from.y));
    const float ring = saturate(1.0 - (e - SURF_RIM) / (SURF_RING - SURF_RIM));
    const float far = ground < 0.0 ? saturate((CoastAt(p).w - spare.x) / max(spare.y - spare.x, 1.0)) : 0.0;
    const float held = max(ring, far);
    foam = saturate(foam + dt * (8.0 * front * (1.0 - held) + 2.5 * thin));

    float4 next = float4(depth, s0.y, s0.z, foam);
    // The edge: held to the shore's waves, fully at the rim, less and less over the ring.
    // And the water out from the shore, past spare.y units off it (less and less in to spare.x): only the
    // last of the way in is the water's own. Left to itself from the grid's edge, 100 m of it, every wave steepened
    // to a wall of foam some 60 m out and wore itself down on the way in (shallow water's equations break a wave by
    // the way it has come, not by the depth): crests 90 units high there came to the sand 5 to 20 high, and no size
    // of wave reached the beach (the dump of 2026-12-14; the user: "a huge wave still just creates a small
    // shoreline", then "still not much")
    if (held > 0.0)
    {
        const float4 target = Waves(p, ground);
        const float hold = e <= SURF_RIM ? 1.0 : 1.0 - exp(-dt * tune.w * held * held);
        next.xyz = lerp(next.xyz, target.xyz, hold);
    }
    stateOut[cell] = next;
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void ResolveCS(uint3 id : SV_DispatchThreadID)
{
    const int2 cell = id.xy;
    if (any(cell >= SURF_CELLS))
        return;
    const float dx = domain.z;
    // The wet cells of the 3 x 3 round it: their surface, weighed (4 the cell, 2 beside it, 1 at its corners)
    float sum = 0.0, weight = 0.0;
    float eW = 0.0, eE = 0.0, eS = 0.0, eN = 0.0;
    bool wW = false, wE = false, wS = false, wN = false;
    float4 own = 0.0;
    float ownGround = 0.0;
    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            const int2 c = Inside(cell + int2(x, y));
            const float4 s = stateIn[c];
            const float ground = Ground(CellCentre(c));
            const bool wet = s.x > SURF_DRY;
            const float e = ground + s.x;
            const float w = wet ? (x == 0 ? 2.0 : 1.0) * (y == 0 ? 2.0 : 1.0) : 0.0;
            sum += w * e;
            weight += w;
            if (x == 0 && y == 0) { own = s; ownGround = ground; }
            if (x == -1 && y == 0) { eW = e; wW = wet; }
            if (x == 1 && y == 0) { eE = e; wE = wet; }
            if (x == 0 && y == -1) { eS = e; wS = wet; }
            if (x == 0 && y == 1) { eN = e; wN = wet; }
        }
    }
    const bool wet = own.x > SURF_DRY;
    // Dry with no water beside it: under the sea level and under its ground (not its ground's height: a rock's inside
    // stood as a pillar of water where the mesh has a vertex in it)
    const float surface = weight > 0.0 ? sum / weight : min(ownGround, 0.0) - 2.0;
    float2 slope = 0.0;
    if (wet)
    {
        const float e = ownGround + own.x;
        slope = float2((wE ? eE : e) - (wW ? eW : e), (wN ? eN : e) - (wS ? eS : e)) / ((float2(wE && wW, wN && wS) + 1.0) * dx);
    }
    stateOut[cell] = float4(surface, slope, wet ? own.w : 0.0);
}

// A ship at sea (OceanVessel; pt_ocean.hlsl: the coast map of a ship, its z the distance to it): no shore, no surf. The
// grid holds the ship's wake instead, in the ship's frame, the sea streaming aft through it (swell.xy: the way the bow
// points, swell.z: the ship's speed, units a second; the cells' x: the foam):
// WakeCS: a step. The foam is carried with the water: aft at the ship's speed, turned along the hull where it would run
//   into it and pushed outwards round the bow, as the water a hull shoulders aside is. It is made where the hull meets
//   the water head on (the bow's wave breaks there and rolls out along the ship), along the plates (a thin torn band),
//   and behind the stern (the screw's wash, the broad trail a ship leaves); it dies over tune.x seconds. A cell new to
//   the grid starts as about what a ship long under way has there (WakeGuess).
// WakeResolveCS: the surface the tracing passes and the mesh read, as ResolveCS's: the wake's height over the sea
//   level, its slope, the foam. The height: the water piled up at the stem, and the waves a ship leaves standing behind
//   it (Kelvin's, from the bow and, the other way up, from the stern: KelvinAt). spare: the bow (xy) and the stern
//   (zw) on the ship's middle line, tune.z: half its beam, tune.y: how much wake (OceanWake).
// (2026-12-14, the user on the first wake, a dim band of foam 5 m wide along the hull: "this is not even a trail for a
// small paddle boat", with photos of ships under way: a white wave thrown out from the bow to a beam's width, churned
// white water along the whole hull, a white trail as wide as the ship astern)
#define WAKE_HUMP       260.0     // units off the stem over which the piled water falls away
#define WAKE_BOW_HIGH   150.0     // units it stands at full speed
#define WAKE_WAVES      70.0      // units the ship's waves stand half a beam behind their source
#define WAKE_FULL       300.0     // units a second (6 m/s): the speed its foam and bow wave are at their full
// 1: the waves a ship leaves standing behind it (Kelvin's trains, KelvinAt) are in the surface, and foam along their
// first crests. Off since 2026-12-14: on a storm's sea they were a fan of even ridges converging on the bow, ruled
// lines (the user: "this is the pattern i mean thats strange", and with the fan's short waves cut: "that strange
// pattern is still there"). In their place the bow's own wave, one ridge thrown out along the hull (WakeHump)
#define WAKE_KELVIN     0
#define WAKE_RIDGE      110.0     // units the bow's wave stands at the stem at full speed

// The distance to the ship at a world point (units; + outside it) and the way out of it (unit)
float WakeHull(float2 p, out float2 away)
{
    const float2 uv = (p - coast.xy) / (coast.z * 2048.0);
    away = float2(1.0, 0.0);
    if (any(uv < 0.0) || any(uv > 1.0))
        return 30000.0;
    const float2 t = float2(coast.z, 0.0) / (coast.z * 2048.0);
    const float d = coastMap.SampleLevel(clampSampler, uv, 0.0).z;
    const float2 g = float2(coastMap.SampleLevel(clampSampler, uv + t.xy, 0.0).z - coastMap.SampleLevel(clampSampler, uv - t.xy, 0.0).z,
                            coastMap.SampleLevel(clampSampler, uv + t.yx, 0.0).z - coastMap.SampleLevel(clampSampler, uv - t.yx, 0.0).z);
    away = g / max(length(g), 1e-4);
    return d;
}

float KelvinAt(float2 rel, float2 ahead, float k0, float reach);

// The foam a ship long under way has at a point: the band along its sides, the trail behind its stern
float WakeGuess(float2 p, float dist)
{
    const float2 ahead = swell.xy;
    const float share = saturate(swell.z / WAKE_FULL);
    const float2 rel = p - spare.zw;
    const float behind = -dot(rel, ahead);
    const float side = abs(dot(rel, float2(-ahead.y, ahead.x)));
    float foam = 0.35 * exp(-max(dist, 0.0) / max(0.3 * tune.z, 60.0));
    if (behind > 0.0)
    {
        const float width = 0.9 * tune.z + 0.12 * behind;
        foam = max(foam, 0.9 * exp(-behind / max(swell.z * tune.x, 1.0)) * saturate(1.0 - (side - width) / (0.25 * tune.z + 1.0)));
    }
    return foam * share;
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void WakeCS(uint3 id : SV_DispatchThreadID)
{
    const int2 cell = id.xy;
    if (any(cell >= SURF_CELLS))
        return;
    const float dx = domain.z, dt = domain.w;
    const float2 p = CellCentre(cell);
    float2 away;
    const float dist = WakeHull(p, away);
    const float2 ahead = swell.xy;
    const float2 port = float2(-ahead.y, ahead.x);
    const float speed = swell.z;
    const float share = saturate(speed / WAKE_FULL);
    const float facing = dot(away, ahead);                       // 1: the hull there looks ahead (the bow), -1 astern
    const float off = max(dist, 0.0);
    const float near = saturate(1.0 - off / 220.0);
    // Where the point lies by the ship: aft of the stem, aft of the stern, off the middle line; its length and beam
    const float beam = 2.0 * max(tune.z, 50.0);
    const float len = max(-dot(spare.zw - spare.xy, ahead), beam);
    const float aft = -dot(p - spare.xy, ahead);
    const float astern = aft - len;
    const float lat = dot(p - spare.xy, port);

    // The water's flow past the ship here
    float2 flow = -ahead * speed;
    const float into = dot(flow, away);
    if (into < 0.0)
        flow -= away * into * near;                              // along the hull, not into it
    // Shouldered aside by the bow: out from the hull at over half the ship's speed at the stem, less along its first
    // third and half a beam out. That carries the bow's foam a beam's width off the ship
    flow += away * speed * 0.55 * exp(-max(aft, 0.0) / (0.3 * len)) * exp(-off / (0.5 * beam)) * saturate(facing + 0.6);
    // ...and the churned water spreads as it goes aft: out from the hull alongside, out from the middle line astern
    flow += away * speed * 0.05 * exp(-off / beam) * step(astern, 0.0);
    if (astern > 0.0)
        flow += port * sign(lat) * speed * 0.07;

    const float2 back = float2(cell + shift.xy) + 0.5 - dt / dx * flow;
    float foam;
    if (shift.z != 0 || any(back < 0.5) || any(back > SURF_CELLS - 0.5))
        foam = WakeGuess(p - flow * dt, dist);
    else
        foam = stateIn.SampleLevel(clampSampler, back / SURF_CELLS, 0.0).x;
    // It dies over tune.x seconds; a closed sheet of it four times as fast, down to lace (a sheet does not last, the
    // streaks it leaves do: at one rate the hull's whole length was either a sheet or bare)
    // (four times: lit, the whole sea a beam out from the hull was one white sheet, "snow"; ten times, the sheet is the
    // bow's wave and the hull's edge, and what streams aft of them is lace)
    // Astern, in the screw's trail, it stays thick: that water is churned through and through and stays milky for the
    // ship's length and more, where the bow's foam lies on top and is lace within seconds (thinned as fast as that,
    // the trail was a net of thin lines a little way off the stern: the user's stern save of 2026-12-14)
    const float trail = astern > 0.0 ? saturate(1.0 - (abs(lat) - 0.45 * beam - 0.06 * astern) / (0.3 * beam)) : 0.0;
    foam *= exp(-dt * (1.0 + 9.0 * saturate((foam - 0.25 - 0.3 * trail) / 0.35)) / max(tune.x, 0.1));

    // Made: the water this cell holds now, where it was in the sea (the sea's own frame), churned unevenly
    const float2 sea = p + ahead * speed * swell.w;
    const float churn = 0.6 * ShoreNoise(sea / 230.0) + 0.4 * ShoreNoise(sea / 75.0 + 17.0);
    // The bow's wave: it breaks where the hull looks ahead and along its shoulders, over the ship's first quarter, a
    // fifth of a beam wide (the flow above carries it out and aft)
    float made = 9.0 * lerp(0.5, 1.0, saturate((facing + 0.1) / 0.5)) * exp(-off / (0.08 * beam)) * exp(-max(aft, 0.0) / (0.25 * len)) * (0.35 + 1.3 * churn);
    // Along the plates: the torn water of the hull's skin, a band that widens aft
    if (astern < 0.0)
        made += 0.45 * exp(-off / (120.0 + 0.05 * max(aft, 0.0))) * saturate(2.2 * churn - 0.6);
    // Behind the stern: the screw's wash, most of the beam wide, made over a beam and a half astern
    if (astern > -0.05 * len)
        made += 7.0 * saturate(1.0 - (abs(lat) - 0.35 * beam) / (0.2 * beam)) * exp(-max(astern, 0.0) / (1.5 * beam)) * (0.4 + 1.2 * churn);
    // ...and where the bow's own wave stands highest, along its first crests out from the stem: it breaks there
    if (WAKE_KELVIN && speed > 25.0)
    {
        const float crest = KelvinAt(p - spare.xy, ahead, SHORE_GRAVITY / (speed * speed), max(tune.z, 100.0));
        made += 4.0 * saturate((crest - 0.5) / 0.4) * exp(-max(aft, 0.0) / 3000.0) * (0.5 + churn);
    }
    // (none inside the ship: its cells are looked through, and their foam was a haze of spray along the hull)
    // It is made up to a fullness that varies through the water (a closed sheet here, torn open there, as it goes aft):
    // made full everywhere, the bow's wave was one even white, "snow"
    const float full = 0.4 + 0.6 * saturate(1.8 * ShoreNoise(sea / 150.0 + 41.0) - 0.3);
    foam = dist > 0.0 ? min(foam + dt * made * share, max(foam, full)) : 0.0;
    stateOut[cell] = float4(saturate(foam), 0.0, 0.0, 0.0);
}

// The waves a point moving over deep water leaves standing behind it (Kelvin's wake), at a point rel from it: two trains
// inside a wedge of 19.5 degrees each side of its track, one across the track (as long as a wave that keeps the ship's
// speed: 2 pi U^2 / g), one fanning out from it, and nothing ahead. k0: g / U^2; reach: the distance at which they
// stand WAKE_WAVES high
float KelvinAt(float2 rel, float2 ahead, float k0, float reach)
{
    const float x = -dot(rel, ahead);
    if (x <= 1.0)
        return 0.0;
    const float y = abs(dot(rel, float2(-ahead.y, ahead.x)));
    const float edge = 0.35355;                                  // the wedge's edge: tan 19.47 degrees
    const float t = y / x;
    const float tt = clamp(t, 1e-3, 0.999 * edge);
    const float root = sqrt(1.0 - 8.0 * tt * tt);
    const float across = (1.0 - root) / (4.0 * tt);              // tan of each train's crests' turn from the track's normal
    const float fan = (1.0 + root) / (4.0 * tt);
    const float phaseAcross = k0 * (x + y * across) * sqrt(1.0 + across * across);
    const float phaseFan = k0 * (x + y * fan) * sqrt(1.0 + fan * fan);
    // The fan's waves get short towards the track: none shorter than 5 m. Down to a few cells they were a field of
    // even ripples beside the hull, ruled lines on a storm's sea (the user, 2026-12-14: "this is the pattern i mean
    // thats strange")
    const float fanLength = 2.0 * SHORE_PI / (k0 * (1.0 + fan * fan));
    const float fanShare = saturate((fanLength - 250.0) / 350.0);
    const float r = sqrt(x * x + y * y);
    // Outside the wedge they die away; close behind the source they have not formed yet
    const float outside = exp(-1.5 * k0 * x * max(t - edge, 0.0));
    const float formed = saturate(x * k0 / 1.5);
    return sqrt(reach / max(r, reach)) * outside * formed * (0.55 * cos(phaseAcross + 0.785) + fanShare * cos(phaseFan - 0.785));
}

// The ship's own waves at a point: from its bow, and the other way up from its stern
float WakeWaves(float2 p)
{
    const float speed = swell.z;
    if (!WAKE_KELVIN || speed < 25.0)
        return 0.0;
    const float k0 = SHORE_GRAVITY / (speed * speed);
    const float reach = max(tune.z, 100.0);
    return tune.y * WAKE_WAVES * saturate(speed / WAKE_FULL) * (KelvinAt(p - spare.xy, swell.xy, k0, reach) - 0.7 * KelvinAt(p - spare.zw, swell.xy, k0, reach));
}

// The water piled up round the bow: highest at the stem, falling away ahead of it and off the hull over WAKE_HUMP and
// along the ship's first eighth. By where the point lies by the ship, not by which way the hull's plate there looks: the
// hull is flat plates, and by their directions the water stood in steps along it, one a plate, a row of teeth on the
// water's line (the user, 2026-12-14: "can we stop these steep triangles on the hull?")
float WakeHump(float2 p)
{
    const float2 ahead = swell.xy;
    const float beam = 2.0 * max(tune.z, 50.0);
    const float len = max(-dot(spare.zw - spare.xy, ahead), beam);
    const float aft = -dot(p - spare.xy, ahead);
    const float share = saturate(swell.z / WAKE_FULL);
    const float2 uv = (p - coast.xy) / (coast.z * 2048.0);
    const float dist = any(uv < 0.0) || any(uv > 1.0) ? 30000.0 : coastMap.SampleLevel(clampSampler, uv, 0.0).z;
    const float zone = aft > 0.0 ? exp(-aft / (0.12 * len)) : exp(aft / WAKE_HUMP);
    const float hump = WAKE_BOW_HIGH * zone * exp(-max(dist, 0.0) / WAKE_HUMP);
    // The bow's wave: the water the stem throws aside, a ridge that leaves the hull at the stem and stands further off
    // it and lower the further aft, along the ship's first third; uneven along its length, as the sea it is thrown
    // into is (in the sea's frame: its lumps go aft with the water)
    const float off = max(dist, 0.0);
    const float back = max(aft, 0.0);
    const float2 sea = p + ahead * swell.z * swell.w;
    const float uneven = 0.55 + 0.9 * ShoreNoise(sea / 420.0 + 7.0);
    const float away = (off - (60.0 + 0.35 * back)) / (90.0 + 0.1 * back);
    const float ridge = dist > 0.0 && aft > -WAKE_HUMP ? WAKE_RIDGE * uneven * exp(-away * away) * exp(-back / (0.2 * len)) * saturate(1.0 + aft / WAKE_HUMP) : 0.0;
    return tune.y * share * share * (hump + ridge);
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void WakeResolveCS(uint3 id : SV_DispatchThreadID)
{
    const int2 cell = id.xy;
    if (any(cell >= SURF_CELLS))
        return;
    const float dx = domain.z;
    const float2 p = CellCentre(cell);
    float2 away;
    const float dist = WakeHull(p, away);
    // Over what the level has under the water the ship's waves flatten as the sea's do (pt_ocean_shore.hlsli
    // OceanOpenWaves): they do not come down through it
    const float shoal = saturate(CoastAt(p).x / 200.0);
    const float h = WakeWaves(p) + WakeHump(p);
    const float2 slope = float2(WakeWaves(p + float2(dx, 0.0)) + WakeHump(p + float2(dx, 0.0)) - h,
                                WakeWaves(p + float2(0.0, dx)) + WakeHump(p + float2(0.0, dx)) - h) / dx;
    stateOut[cell] = float4(h * shoal, slope * shoal, dist > 0.0 ? saturate(stateIn[cell].x * tune.y) : 0.0);
}

// A cell's feature point of the pattern's tiling grid of n cells a side
float2 PatternPoint(int2 cell, int n, float seed)
{
    const int2 c = ((cell % n) + n) % n;
    const float2 h = frac(sin(float2(dot(float2(c), float2(127.1, 311.7)) + seed, dot(float2(c), float2(269.5, 183.3)) + seed)) * 43758.5453);
    return float2(cell) + 0.15 + 0.7 * h;
}

// The two nearest feature points' distances at p (in cells of a tiling grid of n)
float2 PatternNearest(float2 p, int n, float seed)
{
    const int2 base = int2(floor(p));
    float f1 = 8.0, f2 = 8.0;
    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            const float d = length(PatternPoint(base + int2(x, y), n, seed) - p);
            if (d < f1) { f2 = f1; f1 = d; }
            else if (d < f2) f2 = d;
        }
    }
    return float2(f1, f2);
}

// Tiling value noise of n cells a side, 0..1
float PatternValue(float2 p, int n, float seed)
{
    const int2 i = int2(floor(p));
    const float2 f = frac(p);
    const float2 s = f * f * (3.0 - 2.0 * f);
    float4 h;
    [unroll]
    for (int k = 0; k < 4; ++k)
    {
        const int2 c = (((i + int2(k & 1, k >> 1)) % n) + n) % n;
        h[k] = frac(sin(dot(float2(c), float2(127.1, 311.7)) + seed) * 43758.5453);
    }
    return lerp(lerp(h.x, h.y, s.x), lerp(h.z, h.w, s.x), s.y);
}

// The lines between the cells of a tiling grid of n: 1 on a line, 0 a width (in cells) off it
float PatternLace(float2 uv, int n, float seed, float width)
{
    const float2 f = PatternNearest(uv * n, n, seed);
    return 1.0 - pow(saturate((f.y - f.x) / width), 0.7);
}

[RootSignature(OCEAN_SURF_RS)]
[numthreads(8, 8, 1)]
void PatternCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= SURF_PATTERN))
        return;
    const float2 uv = (float2(id.xy) + 0.5) / SURF_PATTERN;
    // Foam seen from above is lace: white lines between dark cells, big cells of small ones, the lines bent. r is the
    // amount of foam a point needs to be white: least on the lines between the big cells (they are what is left of old
    // foam), most inside the smallest ones (white only in a broken wave's front). The cells' grids are bent by a slow
    // noise, else they are a net of straight lines: cracked mud (2026-12-14)
    const float2 warp = float2(PatternValue(uv * 4.0, 4, 11.0) - 0.5 + 0.5 * (PatternValue(uv * 9.0, 9, 13.0) - 0.5),
                               PatternValue(uv * 4.0, 4, 17.0) - 0.5 + 0.5 * (PatternValue(uv * 9.0, 9, 19.0) - 0.5));
    const float2 bent = uv + 0.16 * warp;
    const float keep = max(max(PatternLace(bent, 4, 1.0, 0.44), 0.80 * PatternLace(bent, 9, 5.0, 0.50)),
                           max(0.60 * PatternLace(bent, 19, 9.0, 0.58), 0.42 * PatternLace(bent, 41, 2.0, 0.70)));
    // g: slow patches (how much of the foam a place keeps); b: the body of thick foam, soft clumps
    const float patches = 0.6 * PatternValue(uv * 3.0, 3, 23.0) + 0.3 * PatternValue(uv * 7.0, 7, 29.0) + 0.1 * PatternValue(uv * 15.0, 15, 31.0);
    const float body = clamp(0.75 + 0.25 * (1.2 - 2.0 * PatternNearest(bent * 19.0, 19, 9.0).x), 0.6, 1.0);
    stateOut[id.xy] = float4(1.0 - keep, patches, body, 1.0);
}

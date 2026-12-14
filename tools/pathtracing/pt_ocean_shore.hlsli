// The ocean at the shore (docs/PathTracing_Ocean_Plan.md step 3): the storm's swell as trains of waves that feel the
// bottom, from the coast map (pt_ocean.hlsl: the water's depth, the land's height, how open the water is, the signed
// distance to the shore). Used by the ocean's mesh (pt_ocean_grid.hlsl VerticesCS) and by the tracing passes
// (pt_water.hlsli OceanWavesAt), so the surface met and its slopes are the same waves.
//
// The waves run along the distance to the shore, s: their crests lie along its lines, so they turn to face the shore
// whatever way the coast runs. A crest's travel time to a point (tau) is that of shallow water over a bottom falling
// evenly from the shore, 2 s / sqrt(g h), out to the depth where shallow water would outrun the deep-water swell; past it
// the swell's own speed. So they slow, shorten and crowd together as the water shallows. Their height grows as the
// depth's fourth root falls (Green's law) until it is 0.39 of the depth (a wave breaks at 0.78 of it): past that a
// broken wave, a bore, with a steep face towards the shore and the foam behind it. At the shore each bore runs up the
// sand (the swash) as a sheet of water at one height that climbs and falls back; it shows where it lies over the land.
// Along the shore the waves are set off by slow noise, so the crests are not lines of a ruler; in sets, as a storm's
// swell comes.

#ifndef PT_OCEAN_SHORE_HLSLI
#define PT_OCEAN_SHORE_HLSLI

#define SHORE_PI         3.14159265
#define SHORE_GRAVITY    490.0      // units/s^2 (9.81 m/s^2 at 50 units a metre: pt_ocean.hpp UnitsPerMetre)
#define SHORE_BREAK      0.39       // a wave's height (crest over the still level) breaks at this share of the depth
#define SHORE_BLEND      120.0      // units of water off the shore over which the bores become the swash
#define SHORE_RUN        900.0      // units inland the swash may run at most
// 1: a broken wave is a step in the surface (a sawtooth, its face towards the shore). Off since 2026-12-14: a wall of
// water, not surf (the user: "an alien material"). Near the camera the shore is simulated (pt_ocean_surf.hlsl); this
// file's waves are what that simulation is fed at its edge and what is shown past it: a smooth swell that grows and
// sharpens as the water shallows, its foam where it would break
#define SHORE_BORE       0

// The surf's grid (pt_ocean_surf.hlsl; pt_backend_ocean.cpp SurfCells): its cells a side, the cells in from its edge over
// which it is held to this file's waves (and shown as them at the edge itself: SURF_RIM)
#define SURF_CELLS       1024
// A ship at sea (OceanVessel; pt_ocean.hlsl): the coast map's y inside it
#define VESSEL_LAND      30000.0
#define SURF_RING        64.0
#define SURF_RIM         8.0

// The bed the shore's waves feel: it falls evenly from the shore, SURF_SHELF units down a unit out, to SURF_DEEP (and is
// the level's own ground where that is shallower). Not the seabed that is drawn (OceanShelfSlope: it drops fast, so the
// level's edge is under deep water): over a bed that steep a swell does not break, it strikes the shore whole and is
// thrown back, and the simulated water was one slopping mass, foam all over it (2026-12-14). Over this one it slows and
// steepens some 60 m out and comes in as two or three lines of broken water, as a storm's surf does
// At the shore itself it falls as a beach does (SURF_BEACH) to SURF_FLOOR, and is that deep at the least from there out.
// A broken wave is no higher than about half the water under it: over a bed 6 units deep off the shore, as this was at
// first, and over the level's own ground where that is shallower (27 to 80 units for 25 m off the lighthouse's beach),
// every wave came to the sand a hand high whatever its size, and its swash rose 10 to 30 units over the sea level
// (the user, 2026-12-14: "a huge wave still just creates a small shoreline. it should reach higher based on that").
// So the bed is by the distance to the shore alone: a wave keeps its size up to the beach, breaks on it and runs up
// it by its size (tools/pathtracing/dev/ocean_surf_proto.py --floor, --beach, --probe)
#define SURF_SHELF       0.035
#define SURF_DEEP        300.0
#define SURF_FLOOR       150.0
#define SURF_BEACH       0.35
float ShoreDepth(float4 coast)
{
    return min(max(coast.w, 0.0) * SURF_BEACH, clamp(coast.w * SURF_SHELF, SURF_FLOOR, SURF_DEEP));
}

// How much of the open sea's waves (pt_ocean_fft.hlsl) is left at a point of the coast map: none over shallow water, and
// growing only slowly with the way out to sea (SHORE_FADE units), whatever the depth. By the depth alone, where the
// seabed falls away steeply a storm's crest stood at full height a few metres from water without any: a wall of water
// along the shore, the waves' detail drawn out down its face (2026-12-14). The swell that does reach the shore is the
// surf's (pt_ocean_surf.hlsl) and this file's
// The user (2026-12-14): "the transition between ocean and shore waves is to hard": faded to nothing over 2400 units on
// an S curve, the storm's sea ended in a line some 30 m off the shore, grey and rough outside it, dark and smooth inside.
// Now over 5000 units, evenly, and down to SHORE_KEEP of them, not to nothing: that much of the long waves comes in
// through the surf (they die over the last SHORE_LAST units to the shore, where the depth's share is small too)
#define SHORE_FADE       5000.0
#define SHORE_KEEP       0.3
#define SHORE_LAST       250.0
float OceanOpenWaves(float4 coast, float shoalDepth)
{
    if (coast.y >= 0.0)
        return 0.0;
    const float sea = lerp(SHORE_KEEP, 1.0, saturate((coast.w - SHORE_LAST) / SHORE_FADE)) * saturate((coast.w - 40.0) / (SHORE_LAST - 40.0));
    return min(saturate(coast.x / max(shoalDepth, 1.0)), sea);
}

// ...and of its shorter waves (the cascades after the first: the wind's chop, a few metres long and less): the wind blows
// on the surf too, so most of it stays up to the shore. Without it the water between the lines of foam lay as flat as
// glass next to a storm's sea (2026-12-14)
float OceanChop(float4 coast, float open)
{
    if (coast.y >= 0.0)
        return 0.0;
    return max(open, lerp(0.7, 1.0, saturate(coast.w / SHORE_FADE)) * saturate((coast.w - 20.0) / 250.0));
}

// The ground under the surf's water at a point of the coast map, over the sea level: the land's height, or the level's
// own bed under the sea (not the simulation's bed, ShoreDepth: what is drawn there is the level's)
float SurfGround(float4 coast)
{
    return coast.y >= 0.0 ? coast.y : -coast.x;
}

// The depth of water (units) over which the surf's sheet comes to its full look: thinner, it fades into the ground it
// lies on (pt_water.hlsli OceanWavesAt), so the water's edge is no line
#define SURF_FILM        6.0

// How much of the surf's simulation shows at a world point (0 at its grid's edge and outside it, 1 inside its ring).
// surf: its first cell's corner (xy), a cell's side (0: none)
float SurfWeight(float2 p, float3 surf)
{
    if (!(surf.z > 0.0))
        return 0.0;
    const float2 c = (p - surf.xy) / surf.z;
    const float e = min(min(c.x, c.y), min(SURF_CELLS - c.x, SURF_CELLS - c.y));
    return smoothstep(0.0, 1.0, saturate((e - SURF_RIM) / (SURF_RING - SURF_RIM)));
}

struct OceanShoreWave
{
    float  height;   // over the sea level (units)
    float2 slope;    // dh/dx, dh/dy
    float  foam;     // 0..1: breaking crests, the surf behind the bores, the swash's edge
};

float ShoreHash(float2 p)
{
    return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453);
}

// Smooth value noise, 0..1
float ShoreNoise(float2 p)
{
    const float2 i = floor(p);
    const float2 f = frac(p);
    const float2 u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(ShoreHash(i), ShoreHash(i + float2(1, 0)), u.x),
                lerp(ShoreHash(i + float2(0, 1)), ShoreHash(i + float2(1, 1)), u.x), u.y);
}

// How the waves are set off along the shore at a point (radians), and the sets' share of their height now
float ShoreOffset(float2 p)
{
    return 2.0 * SHORE_PI * 0.45 * ShoreNoise(p / 1700.0 + 3.1) + 2.0 * SHORE_PI * 0.08 * ShoreNoise(p / 700.0);
}
float ShoreSets(float2 p, float omega, float seconds)
{
    return 0.65 + 0.35 * sin(omega * seconds / 6.3 + 2.0 * SHORE_PI * ShoreNoise(p / 3000.0));
}

// coast: the coast map there; away: the way the distance to the shore grows (out to sea), unit; p: the point (world xy);
// seconds: the level's time; swell: x the deep water's wave height (units, crest over the still level), y the period
// (seconds), z the swash's reach over the sea level (units); blur: the shortest a breaking wave's face is drawn (units:
// two of the grid's cells, two pixels' footprint), else the grid catches it at a different point of it at each vertex
// and the crest's top is a staircase
OceanShoreWave OceanShore(float4 coast, float2 away, float2 p, float seconds, float3 swell, float blur)
{
    OceanShoreWave r;
    r.height = 0.0;
    r.slope = 0.0;
    r.foam = 0.0;
    if (!(swell.x > 0.0) || !(swell.y > 0.0))
        return r;
    const float omega = 2.0 * SHORE_PI / swell.y;
    const float c0 = SHORE_GRAVITY / omega;                       // the deep-water swell's speed
    const float h0 = c0 * c0 / SHORE_GRAVITY;                     // the depth where shallow water would outrun it
    const float s = coast.w;                                      // + water, - land
    const bool land = coast.y >= 0.0;
    const float h = land ? 0.0 : max(ShoreDepth(coast), 1.0);
    const float open = land ? 1.0 : saturate(coast.z * 1.5);

    // Set off along the shore and over time: the crests bend, the sets come and go
    const float offset = ShoreOffset(p);
    const float sets = ShoreSets(p, omega, seconds);

    // The crests' travel time to here, and how fast they cross here
    const float sw = max(s, 0.0);
    float tau, speed;
    if (h < h0)
    {
        tau = 2.0 * sw / sqrt(SHORE_GRAVITY * h);
        speed = sqrt(SHORE_GRAVITY * h);
    }
    else
    {
        const float s0 = sw * h0 / h;
        tau = 2.0 * s0 / c0 + (sw - s0) / c0;
        speed = c0;
    }
    const float phase = omega * (seconds + tau) + offset;
    const float x = frac(phase / (2.0 * SHORE_PI));                // 0 as a crest's face passes, on to the next one
    const float k = omega / max(speed, 1.0);                       // the phase's change a unit out to sea

    // Height: grown by the shallowing, broken at the depth's share; faded in from the deep (the open sea's own waves
    // carry the swell there) and in sheltered water
    const float fadeIn = saturate(1.6 - h / h0) * open * sets;
    const float grown = swell.x * pow(h0 / max(h, 8.0), 0.25) * fadeIn;
    const float limit = SHORE_BREAK * h;
    const float breaking = land ? 1.0 : saturate((grown / max(limit, 1e-3) - 1.0) * 1.5);
    const float a = land ? swell.x * fadeIn : min(grown, limit);

    // The profile over a cycle: a swell's sharpened crest, a bore's sawtooth (its face over the first eighth); dprofile
    // its rate of change in x
    const float c = cos(phase);                                    // the crest at x = 0
    const float sharp = 1.0 + 2.5 * saturate(grown / max(limit, 1e-3));
    const float lump = pow(0.5 + 0.5 * c, sharp);
    const float smooth = 2.0 * lump - 1.0;
    const float dSmooth = -sharp * pow(max(0.5 + 0.5 * c, 1e-4), sharp - 1.0) * sin(phase) * 2.0 * SHORE_PI;
    const float face = clamp(blur * k / (2.0 * SHORE_PI), 0.12, 0.5);
    const float bore = x < face ? lerp(-0.4, 1.0, x / face) : lerp(1.0, -0.4, (x - face) / (1.0 - face));
    const float dBore = x < face ? 1.4 / face : -1.4 / (1.0 - face);
#if SHORE_BORE
    const float profile = lerp(smooth, bore, breaking);
    const float dProfile = lerp(dSmooth, dBore, breaking);         // per unit of x
#else
    // The smooth swell about its own mean (a sharpened crest is narrow and high, its trough wide and shallow)
    const float mean = 2.0 / sqrt(SHORE_PI * (sharp + 0.25)) - 1.0;
    const float profile = smooth - mean + 0.0 * bore;
    const float dProfile = dSmooth + 0.0 * dBore;
#endif
    float height = a * profile;
    // d height / d s: x grows with phase, phase with s (k a unit), as 1 / (2 pi) of a cycle
    float dhds = a * dProfile * k / (2.0 * SHORE_PI);

    // The swash: at the shore each bore climbs the sand to the reach and runs back; the sheet's height over the cycle
    const float xs = frac((omega * seconds + offset) / (2.0 * SHORE_PI));
    const float reach = swell.z * sets * open;
    const float up = 0.35;
    const float level = xs < up ? reach * sin(0.5 * SHORE_PI * xs / up)
                                : reach * (1.0 - smoothstep(up, 1.0, xs)) - 0.15 * reach * smoothstep(0.8, 1.0, xs);
    const float toSwash = land ? 1.0 : saturate(1.0 - s / SHORE_BLEND);
    // Inland past the swash's run (a hollow behind the dunes): no sea, the sheet under the sand
    const float inland = land ? saturate((-s - SHORE_RUN) / SHORE_BLEND) : 0.0;
    height = lerp(lerp(height, level, toSwash), -2.0 * swell.z, inland);
    dhds *= 1.0 - toSwash;

    r.height = height;
    r.slope = dhds * away;    // s grows out to sea
    // Foam: the crest of a breaking wave, the surf behind a bore dying away over the cycle, the swash's edge where it
    // thins over the sand, and the sand it left as it runs back
    const float crest = breaking * smoothstep(0.75, 1.0, lump) * (land ? 0.0 : 1.0);
    const float surf = breaking * exp(-4.0 * x) * (land ? 0.0 : 1.0) * saturate(fadeIn * 2.0);
    const float edge = land ? saturate(1.0 - abs(level - coast.y) / max(0.12 * reach, 1.0)) * step(coast.y, reach) : 0.0;
    r.foam = saturate(max(max(crest, surf * 0.8), edge * 0.9 * (1.0 - inland)));
    return r;
}

// Spray (docs/PathTracing_Ocean_Plan.md step 5): where the waves strike steep ground (rock, a wall: land high close to
// deep water) each one throws up a burst of mist that rises over the cycle and thins out (spray.x: how much; yz kept
// for a drift with the wind). Its extinction (per unit) at a point above the water, for the volumetric fog
// (pt_fog.hlsl InjectCS). coast: the coast map there; landHeight: the land's height a little way in from the shore
float OceanSprayAt(float3 p, float4 coast, float landHeight, float seaLevel, float seconds, float3 swell, float3 spray)
{
    if (!(swell.x > 0.0) || !(spray.x > 0.0) || abs(coast.w) > 300.0)
        return 0.0;
    const float above = p.z - seaLevel;
    const float omega = 2.0 * SHORE_PI / swell.y;
    const float x = frac((omega * seconds + ShoreOffset(p.xy)) / (2.0 * SHORE_PI));   // since the strike, of a cycle
    const float strength = swell.x / 40.0 * ShoreSets(p.xy, omega, seconds);
    const float plume = (120.0 + 650.0 * sqrt(x)) * strength;                         // how high it has risen
    // Steep: the land stands high just in from the shore; and deep water before it (no beach to break the waves first)
    const float steep = saturate((landHeight - 50.0) / 200.0) * saturate((coast.y >= 0.0 ? 150.0 : coast.x) / 150.0);
    const float near = exp(-max(abs(coast.w) - 40.0, 0.0) / 110.0);
    const float rising = smoothstep(-40.0, 30.0, above) * (1.0 - smoothstep(0.55 * plume, plume, above));
    return spray.x * 0.012 * steep * near * rising * exp(-3.5 * x) * strength;
}

#endif

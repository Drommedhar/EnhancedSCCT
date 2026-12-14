// The tracer's own water (PathTracing.TracedWater): deep water's surface is not the game's scrolling normal map but
// waves and ripples over its flat plane, traced where the ray meets them (parallax). Included by pt_shared.hlsli.
//
// The waves: WATER_WAVES travelling sine waves about the level's wind (waterWave), wavelengths falling geometrically from
// the longest, each as fast as deep water carries it (WATER_GRAVITY), their amplitudes summing to the level's height.
// The ripples: a grid of heights that follows the camera on the nearest deep water's plane (pt_water.hlsl), where things
// moving through the water and the game's splashes start rings that bounce off what stands in it. Its surface texture
// (waterInfo.y) holds per cell the height and the slope; a cell's texel wraps around (cell index modulo the grid), so
// the grid moves with the camera without being copied.

#define WATER_OWN        1u     // waterInfo.x: PathTracing.TracedWater
#define WATER_CAUSTICS   2u     // ...PathTracing.WaterCaustics
#define WATER_RIPPLES    4u     // ...the ripples' grid ran this frame: its surface is waterInfo.y
#define WATER_WAVES      8
#define WATER_MARCH      12     // steps through the surface's height range, then WATER_REFINE secant steps
#define WATER_REFINE     4
#define WATER_GRAVITY    490.0  // units / s^2 (an Unreal unit about 2 cm)
#define WATER_PLANE_BAND 6.0    // units: water this near the grid's plane has its ripples
// pickOut: the nearest deep water the camera met last frame (pt_primary.hlsl WaterSeen), the grid's plane and its state
#define WATER_KEY        32u    // InterlockedMin of: view distance / 32 (12 bits), world z * 4 + 2^19 (20 bits)
#define WATER_PLANE      36u    // world z (pt_water.hlsl PlaneCS)
#define WATER_VALID      40u    // 0: no plane yet, 1: the plane, 2: a new plane this frame (the grid starts over)

bool RipplesOn()
{
    return (waterInfo.x & WATER_RIPPLES) != 0u && pickOut.Load(WATER_VALID) != 0u;
}

float WaterGridPlane()
{
    return asfloat(pickOut.Load(WATER_PLANE));
}

// The ocean (docs/PathTracing_Ocean_Plan.md): its mesh (pt_ocean_grid.hlsl) is the sea's surface, displaced by the
// waves of pt_ocean_fft.hlsl; with it on, own water's waves are the ocean's (WaveFieldAt, WaveCurvature, WaterShell), so
// all that reads them (caustics, the light reflected onto what stands over the water, the motion of what is seen
// through it) reads the ocean's
#include "pt_ocean_shore.hlsli"

#define OCEAN_NONE      0xFFFFFFFFu
#define OCEAN_CASCADES  3

bool OceanOn()
{
    return oceanInfo.x != OCEAN_NONE;
}

bool IsOcean(uint record)
{
    return record == oceanInfo.x;
}

// Whether a level's own water planes have the ocean's waves too (the lighthouse: its sea's meshes). Not on a ship
// (oceanDrift.z): its own water is what stands in its holds, and it took the storm's waves, metres high, in a room (the
// cargo ship's hold, 2026-12-14)
bool OceanWavesOwnWater()
{
    return OceanOn() && oceanDrift.z < 0.5;
}

// The coast map at a world point (pt_ocean.hlsl): depth, land height, openness, shore distance; open sea outside it
// (pt_ocean_grid.hlsl CoastAt: the same)
float4 OceanCoastAt(float2 p)
{
    const float2 uv = (p - oceanCoast.xy) / (oceanCoast.z * 2048.0);
    if (oceanCoast.w < 0.5 || any(uv < 0.0) || any(uv > 1.0))
        return float4(1e4, -1.0, 1.0, 1e5);
    return textures[oceanInfo.z].SampleLevel(linearWrap, uv, 0.0);
}

// How much of the waves the water's depth leaves them (pt_ocean_grid.hlsl VerticesCS: the same)
float OceanShoal(float2 p)
{
    return OceanOpenWaves(OceanCoastAt(p), oceanLongest.w);
}

// The swell at the shore at a world point (pt_ocean_shore.hlsli; pt_ocean_grid.hlsl VerticesCS: the same; blur as OceanShore's)
OceanShoreWave OceanShoreAt(float2 p, float4 here, float blur)
{
    OceanShoreWave r = (OceanShoreWave)0;
    if (oceanCoast.w < 0.5)
        return r;
    const float2 grad = float2(OceanCoastAt(p + float2(oceanCoast.z, 0.0)).w, OceanCoastAt(p + float2(0.0, oceanCoast.z)).w) - here.w;
    return OceanShore(here, grad / max(length(grad), 1e-4), p, asfloat(oceanInfo.w), oceanShape.yzw, blur);
}

// Land the swash has not come over at a world point: the ocean's sheet is there all the same, a little over the land near
// the water's line (pt_ocean_grid.hlsl VerticesCS), and pt_primary.hlsl looks through it, so the water's edge follows
// this line and not the grid's triangles
bool OceanDryAt(float2 p)
{
    // A ship seen from outside it (oceanDrift.z 2): the sea is whole. Its hull is what ends it, where it has one; under
    // the bow's flare and between its blocks the outline is wider than the plates, and looked through there the sea had
    // holes down to the seabed along the hull (2026-12-14)
    if (oceanDrift.z > 1.5)
        return false;
    const float4 here = OceanCoastAt(p);
    // The surf near the camera: dry where its surface is not over the ground. (Left to the mesh, "the surf's surface lies
    // under the land where it is dry", the water's edge was the grid's triangles after all: a sawtooth along the sand,
    // and flat plates of water on it where a vertex stood in a cell next to water. The user, 2026-12-14: "the shore
    // line [...] looked like having breakup".) The level's bed under the sea level too, which a wave's draw-back lays
    // bare: there the sheet went under the bed along its triangles, a dark toothed gap between sand and sea
    if (SurfWeight(p, oceanSpray.yzw) > 0.5)
        return textures[oceanInfo.z - 1u].SampleLevel(linearWrap, (p - oceanSpray.yz) / (oceanSpray.w * SURF_CELLS), 0.0).x < SurfGround(here) + 0.3;
    if (here.y < 0.0)
        return false;
    return OceanShoreAt(p, here, 0.0).height < here.y + 0.5;
}

// How much of the surf's haze a ship's wake has over its foam
#define WAKE_HAZE 0.25
// ...and the spray over its broken water (the bow's wave, the screw's wash: where the foam is a closed sheet): its
// extinction per unit, and how high it stands (units) in a lull and in a burst
#define WAKE_SPRAY      0.005
#define WAKE_SPRAY_LOW  110.0
#define WAKE_SPRAY_HIGH 600.0
// The spray's extinction at a point (pt_ocean_shore.hlsli OceanSprayAt), for the volumetric fog
float OceanSpray(float3 p)
{
    if (!OceanOn() || !(oceanSpray.x > 0.0) || oceanCoast.w < 0.5)
        return 0.0;
    const float above = p.z - oceanLengths.w;
    if (above < -200.0 || above > 1200.0)
        return 0.0;
    // Over the surf: a haze low over its foam (the spindrift of broken water)
    float haze = 0.0;
    const float show = SurfWeight(p.xy, oceanSpray.yzw);
    if (show > 0.0)
    {
        const float4 s = textures[oceanInfo.z - 1u].SampleLevel(linearWrap, (p.xy - oceanSpray.yz) / (oceanSpray.w * SURF_CELLS), 0.0);
        const float over = above - s.x;
        haze = oceanSpray.x * 0.0012 * show * s.w * saturate(1.0 - over / 180.0) * step(-10.0, over);
        // A ship's wake (oceanDrift.z): its foam is churned water streaming aft, not surf breaking; at the surf's
        // strength it was a lit band of mist along the whole hull, brighter than anything else on the sea (2026-12-14)
        // Where it is broken white, the spray it throws up: in bursts, as rough patches of the sea meet the hull, which
        // go aft with the sea (the user, 2026-12-14: "no foam and splash and wave displacement on and from the ship")
        if (oceanDrift.z > 0.5)
        {
            // (broken: where the water stands piled at the bow, the wake's own height, and a little where its foam is
            // a closed sheet. By the foam alone the spray stood wherever the wake was white, a wall of mist along the
            // hull, or nowhere once the foam was lace)
            const float broken = saturate(saturate((s.x - 55.0) / 70.0) + 0.25 * saturate((s.w - 0.7) / 0.3));
            // A burst: a rough patch of the sea at the hull, torn by smaller ones; it thins out upwards, highest where the
            // water is piled most (cut off level at one height along the whole bow it was a curtain with a ruled top)
            const float burst = smoothstep(0.4, 0.7, textures[oceanInfo.y - 1u].SampleLevel(linearWrap, (p.xy + oceanDrift.xy) / 2600.0, 0.0).g) *
                saturate(0.3 + 1.4 * textures[oceanInfo.y - 1u].SampleLevel(linearWrap, (p.yx + oceanDrift.yx) / 700.0, 0.0).g);
            haze = haze * WAKE_HAZE + oceanSpray.x * WAKE_SPRAY * show * broken * (0.05 + burst * burst) * step(-10.0, over) *
                exp(-3.0 * max(over, 0.0) / lerp(WAKE_SPRAY_LOW, WAKE_SPRAY_HIGH, burst * broken));
        }
    }
    const float4 here = OceanCoastAt(p.xy);
    if (abs(here.w) > 300.0)
        return haze;
    // The land's height a little way in from the shore: down the distance's slope
    const float2 grad = float2(OceanCoastAt(p.xy + float2(oceanCoast.z, 0.0)).w, OceanCoastAt(p.xy + float2(0.0, oceanCoast.z)).w) - here.w;
    const float2 away = grad / max(length(grad), 1e-4);
    const float landHeight = OceanCoastAt(p.xy - away * (max(here.w, 0.0) + 100.0)).y;
    return haze + OceanSprayAt(p, here, landHeight, oceanLengths.w, asfloat(oceanInfo.w), oceanShape.yzw, float3(oceanSpray.x, 0.0, 0.0));
}

// The foam of the last OceanWavesAt (0..1): whitecaps where the open sea's surface folds (its area shrunk under
// oceanFoam.y of itself), the shore's breaking crests, surf and swash edge (pt_ocean_shore.hlsli), times OceanFoam
static float oceanFoamLast = 0.0;
// ...and how much of the water's look its depth gives it there (0..1): the surf's thin sheet over sand fades into it
// (SURF_FILM)
static float oceanFilmLast = 1.0;

// The waves at a point of the sea where it lies undisplaced (the mesh's uv): the displacement (xy sideways, z height) and
// the displaced surface's slope (dh/dx, dh/dy). A cascade whose waves are too fine for footprint (units: what a pixel
// covers there) fades out
void OceanWavesAt(float2 u, float footprint, out float3 displacement, out float2 slope)
{
    const float4 here = OceanCoastAt(u);
    const float amp = OceanOpenWaves(here, oceanLongest.w);
    const float chop = OceanChop(here, amp);
    float3 d = 0.0;
    float sx = 0.0, sy = 0.0, dxx = 0.0, dyy = 0.0, dxy = 0.0;
    [unroll]
    for (uint c = 0u; c < OCEAN_CASCADES; ++c)
    {
        const float fine = saturate(1.5 - 8.0 * footprint / oceanLongest[c]);
        const float w = fine * (c > 0u ? chop : amp);
        const float ws = w;
        if (ws <= 0.0)
            continue;
        const float2 uv = u / oceanLengths[c];
        const float4 disp = textures[oceanInfo.y + c].SampleLevel(linearWrap, uv, 0.0);
        const float4 der = textures[oceanInfo.y + OCEAN_CASCADES + c].SampleLevel(linearWrap, uv, 0.0);
        d += w * disp.xyz;
        dxy += w * disp.w;
        sx += ws * der.x;
        sy += ws * der.y;
        dxx += w * der.z;
        dyy += w * der.w;
    }
    // The shore: the surf's simulated surface near the camera (pt_ocean_surf.hlsl ResolveCS: height, slope, foam), the
    // shore's waves past it
    const float show = SurfWeight(u, oceanSpray.yzw);
    OceanShoreWave shore = (OceanShoreWave)0;
    if (show < 1.0)
        shore = OceanShoreAt(u, here, 2.0 * footprint);
    if (show > 0.0)
    {
        const float4 s = textures[oceanInfo.z - 1u].SampleLevel(linearWrap, (u - oceanSpray.yz) / (oceanSpray.w * SURF_CELLS), 0.0);
        shore.height = lerp(shore.height, s.x, show);
        shore.slope = lerp(shore.slope, s.yz, show);
        shore.foam = lerp(shore.foam, s.w, show);
        // (a hair under 1 while the water is shallower than three times that: pt_primary.hlsl then asks the scene for
        // the ground really under it, FILM_PROBE)
        const float sheet = (s.x - SurfGround(here)) / SURF_FILM;
        oceanFilmLast = lerp(1.0, sheet < 3.0 ? min(saturate(sheet), 0.999) : 1.0, saturate(2.0 * show));
    }
    else
        oceanFilmLast = 1.0;
    displacement = d + float3(0.0, 0.0, shore.height);
    const float jacobian = (1.0 + dxx) * (1.0 + dyy) - dxy * dxy;
    oceanFoamLast = saturate(max(saturate((oceanFoam.y - jacobian) * 3.0), shore.foam) * oceanFoam.x);
    const float3 n = cross(float3(1.0 + dxx, dxy, sx), float3(dxy, 1.0 + dyy, sy));
    slope = -n.xy / max(n.z, 0.05) + shore.slope;
}

// How much of a point of the ocean its foam covers: amount (oceanFoamLast) through the foam's pattern (pt_ocean_surf.hlsl
// PatternCS, at two sizes): a little foam is lace, the bright lines between its bubbles' cells; much of it closes to a
// white sheet. Too far to see the pattern (footprint: units a pixel covers) it is an even share
float OceanFoamCover(float amount, float2 u, float footprint)
{
    if (amount <= 0.002)
        return 0.0;
    // (the pattern lies in the sea: past a ship under way it streams aft with the water)
    u += oceanDrift.xy;
    const float3 a = textures[oceanInfo.y - 1u].SampleLevel(linearWrap, u / 640.0, 0.0).rgb;
    const float fine = textures[oceanInfo.y - 1u].SampleLevel(linearWrap, (u.yx + float2(91.0, 37.0)) / 173.0, 0.0).r;
    const float patches = textures[oceanInfo.y - 1u].SampleLevel(linearWrap, u / 2300.0, 0.0).g;
    // Ragged: a front's edge and a trail's end are not the simulation's smooth lines
    const float ragged = textures[oceanInfo.y - 1u].SampleLevel(linearWrap, (u.yx + float2(13.0, 57.0)) / 410.0, 0.0).g;
    const float here = saturate(amount * (0.55 + 0.9 * patches) * (0.75 + 0.5 * ragged));
    const float near = saturate((here - 0.82 * min(a.r, fine + 0.12)) / 0.18);
    // Too far for the lace: the share of it that is white at this amount
    const float cover = lerp(near, smoothstep(0.1, 0.8, here), saturate(footprint / 30.0));
    // Thin foam (old lace, a whitecap's edge) is a film of bubbles the water shows through; a front's is a white sheet
    return cover * (0.8 + 0.2 * a.b) * lerp(0.55, 1.0, saturate(2.0 * here - 0.6));
}

// The ocean at a world point (displaced: where it lies undisplaced found by one step back along the displacement): its
// height over the sea level, slope
float3 OceanField(float2 p)
{
    float3 d;
    float2 slope;
    OceanWavesAt(p, 1.0, d, slope);
    OceanWavesAt(p - d.xy, 1.0, d, slope);
    return float3(d.z, slope);
}

// The waves at a world point at a time (seconds, as waterWave.w): height over the flat plane (units), slope (dh/dx,
// dh/dy). The ocean's at the time now, whatever the time asked
float3 WaveFieldAt(float2 p, float seconds)
{
    if (OceanWavesOwnWater())
        return OceanField(p);
    float3 r = 0.0;
    const float longest = max(waterWave.y, 1.0);
    [unroll]
    for (uint i = 0u; i < WATER_WAVES; ++i)
    {
        const float fi = float(i);
        const float share = pow(0.63, fi);           // of the longest wavelength and of the first amplitude
        const float spread = frac(sin(fi * 12.9898 + 1.0) * 43758.5453) * 2.0 - 1.0;
        const float phase = frac(sin(fi * 78.233 + 2.0) * 12543.53) * 2.0 * PI;
        const float k = 2.0 * PI / (longest * share);
        float2 dir;
        sincos(waterWave.z + spread * 0.8, dir.y, dir.x);
        const float amp = waterWave.x * share * (1.0 / 2.636);   // 2.636: the sum of the shares
        float s, c;
        sincos(dot(dir, p) * k + sqrt(WATER_GRAVITY * k) * seconds + phase, s, c);
        r += amp * float3(s, c * k * dir);
    }
    return r;
}

// The waves now
float3 WaveField(float2 p)
{
    return WaveFieldAt(p, waterWave.w);
}

// The waves' curvature at a world point (d2h/dx2, d2h/dy2, d2h/dxdy): where they focus light (the caustics)
float3 WaveCurvature(float2 p)
{
    if (OceanWavesOwnWater())
    {
        // From the slope a little way off each way
        const float step = 4.0;
        const float2 s0 = OceanField(p).yz;
        const float2 sx = OceanField(p + float2(step, 0.0)).yz;
        const float2 sy = OceanField(p + float2(0.0, step)).yz;
        return float3(sx.x - s0.x, sy.y - s0.y, 0.5 * ((sx.y - s0.y) + (sy.x - s0.x))) / step;
    }
    float3 r = 0.0;
    const float longest = max(waterWave.y, 1.0);
    [unroll]
    for (uint i = 0u; i < WATER_WAVES; ++i)
    {
        const float fi = float(i);
        const float share = pow(0.63, fi);
        const float spread = frac(sin(fi * 12.9898 + 1.0) * 43758.5453) * 2.0 - 1.0;
        const float phase = frac(sin(fi * 78.233 + 2.0) * 12543.53) * 2.0 * PI;
        const float k = 2.0 * PI / (longest * share);
        float2 dir;
        sincos(waterWave.z + spread * 0.8, dir.y, dir.x);
        const float amp = waterWave.x * share * (1.0 / 2.636);
        const float s = sin(dot(dir, p) * k + sqrt(WATER_GRAVITY * k) * waterWave.w + phase);
        r -= amp * s * k * k * float3(dir.x * dir.x, dir.y * dir.y, dir.x * dir.y);
    }
    return r;
}

// The ripples at a world point on the grid's plane: height, slope (dh/dx, dh/dy); faded out towards the grid's edge
float3 RippleField(float2 p)
{
    const float2 cell = p / waterGrid.x;
    const float2 rel = cell - float2(waterOrigin.xy);
    const float across = waterGrid.y;
    const float edge = min(min(rel.x, rel.y), min(across - rel.x, across - rel.y));
    if (edge <= 1.0)
        return 0.0;
    return textures[waterInfo.y].SampleLevel(linearWrap, cell / across, 0.0).xyz * saturate((edge - 1.0) / 24.0);
}

// The water's flow at a world point on the grid's plane (pt_water.hlsl FlowCS): its velocity (units a second), how far it
// has moved (units); faded out towards the grid's edge. Its texture is the slot before the ripples'.
float4 WaterFlowField(float2 p)
{
    const float2 cell = p / waterGrid.x;
    const float2 rel = cell - float2(waterOrigin.xy);
    const float across = waterGrid.y;
    const float edge = min(min(rel.x, rel.y), min(across - rel.x, across - rel.y));
    if (edge <= 1.0)
        return 0.0;
    return textures[waterInfo.y - 1u].SampleLevel(linearWrap, cell / across, 0.0) * saturate((edge - 1.0) / 24.0);
}

// The ripples' slope last frame (pt_water.hlsl SurfaceCS keeps it, the slot two before the ripples'); faded out towards
// the grid's edge. Without a last frame (waterPrev.y), the slope now.
float2 RippleSlopePrev(float2 p)
{
    if (waterPrev.y < 0.5)
        return RippleField(p).yz;
    const float2 cell = p / waterGrid.x;
    const float2 rel = cell - float2(waterOrigin.xy);
    const float across = waterGrid.y;
    const float edge = min(min(rel.x, rel.y), min(across - rel.x, across - rel.y));
    if (edge <= 1.0)
        return 0.0;
    return textures[waterInfo.y - 2u].SampleLevel(linearWrap, cell / across, 0.0).xy * saturate((edge - 1.0) / 24.0);
}

// The surface's slope last frame (waterPrev.x: the seconds since)
float2 WaterSlopePrev(float2 p, bool ripples)
{
    float2 slope = WaveFieldAt(p, waterWave.w - waterPrev.x).yz;
    if (ripples)
        slope += RippleSlopePrev(p);
    return slope;
}

// The ripples' curvature (d2h/dx2, d2h/dy2, d2h/dxdy), from the slope a cell away
float3 RippleCurvature(float2 p)
{
    const float step = waterGrid.x;
    const float2 s0 = RippleField(p).yz;
    const float2 sx = RippleField(p + float2(step, 0.0)).yz;
    const float2 sy = RippleField(p + float2(0.0, step)).yz;
    return float3(sx.x - s0.x, sy.y - s0.y, 0.5 * ((sx.y - s0.y) + (sy.x - s0.x))) / step;
}

// The water's surface over its flat plane at a world point: height, slope
float3 WaterSurface(float2 p, bool ripples)
{
    float3 r = WaveField(p);
    if (ripples)
        r += RippleField(p);
    return r;
}

// Light through own water's surface at p onto a point depth units below it: how much the surface's curvature gathers it
// there (caustics; > 1 brighter, < 1 darker). Through a slope the light bends uphill by (1 - 1/IOR) per unit of depth,
// so a surface point x lands at x + a * slope(x), a = depth * (1 - 1/IOR): the light spreads over det(I + a * H), the
// curvature H, a crest gathers it as a lens does. Its peak where it focuses is WATER_CAUSTIC_PEAK (a lamp is no point);
// the level's caustics (waterSim.w) scales how far it leaves 1.
#define WATER_CAUSTIC_PEAK 6.0
float WaterCaustic(float2 p, float depth, bool ripples)
{
    float3 h = WaveCurvature(p);
    if (ripples)
        h += RippleCurvature(p);
    const float a = depth * (1.0 - 1.0 / 1.333);
    const float det = (1.0 + a * h.x) * (1.0 + a * h.y) - a * a * h.z * h.z;
    const float gather = 1.0 / max(abs(det), 1.0 / WATER_CAUSTIC_PEAK);
    return max(1.0 + (gather - 1.0) * waterSim.w, 0.0);
}

// Light own water's surface at p reflects: how much its curvature gathers it at a point reach units away (the caustics
// over the water: on walls, under ledges). A slope turns the reflected light downhill by twice its angle, so from a point
// light seen at the surface from source units away the light lands at x - a * slope(x), a = 2 * reach * source / (reach
// + source) (the light leaves the surface spreading): it spreads over det(I - a * H), a crest spreads it as a convex
// mirror does, a trough gathers it.
float WaterReflectCaustic(float2 p, float reach, float source, bool ripples)
{
    float3 h = WaveCurvature(p);
    if (ripples)
        h += RippleCurvature(p);
    const float a = 2.0 * reach * source / max(reach + source, 1e-3);
    const float det = (1.0 - a * h.x) * (1.0 - a * h.y) - a * a * h.z * h.z;
    const float gather = 1.0 / max(abs(det), 1.0 / WATER_CAUSTIC_PEAK);
    return max(1.0 + (gather - 1.0) * waterSim.w, 0.0);
}

// The heights the surface can reach above and below its flat plane
float WaterShell(bool ripples)
{
    return (OceanWavesOwnWater() ? oceanShape.x : waterWave.x) + (ripples ? waterSim.z : 0.0) + 0.05;
}

// A ray from above that met the flat plane of own water (world z planeZ) at tFlat: where it meets the surface over that
// plane (parallax), and the surface there (height, slope)
float WaterMarch(float3 origin, float3 dir, float tFlat, float planeZ, bool ripples, out float3 surface)
{
    const float down = -dir.z;
    const float shell = WaterShell(ripples);
    const float tTop = max(tFlat - shell / max(down, 1e-3), 0.0);
    const float tBottom = tFlat + shell / max(down, 1e-3);
    const float span = tBottom - tTop;
    float tAbove = tTop;
    float fAbove = origin.z + dir.z * tTop - planeZ - WaterSurface((origin + dir * tTop).xy, ripples).x;
    float tBelow = tBottom;
    float fBelow = -1.0;
    if (down < 1e-3 || fAbove <= 0.0)
    {
        surface = WaterSurface((origin + dir * tFlat).xy, ripples);
        return tFlat;
    }
    [loop]
    for (uint i = 1u; i <= WATER_MARCH; ++i)
    {
        const float t = tTop + span * (float(i) / float(WATER_MARCH));
        const float f = origin.z + dir.z * t - planeZ - WaterSurface((origin + dir * t).xy, ripples).x;
        if (f <= 0.0)
        {
            tBelow = t;
            fBelow = f;
            break;
        }
        tAbove = t;
        fAbove = f;
    }
    [loop]
    for (uint j = 0u; j < WATER_REFINE; ++j)
    {
        const float t = lerp(tAbove, tBelow, saturate(fAbove / max(fAbove - fBelow, 1e-6)));
        const float f = origin.z + dir.z * t - planeZ - WaterSurface((origin + dir * t).xy, ripples).x;
        if (f > 0.0)
        {
            tAbove = t;
            fAbove = f;
        }
        else
        {
            tBelow = t;
            fBelow = f;
        }
    }
    const float t = lerp(tAbove, tBelow, saturate(fAbove / max(fAbove - fBelow, 1e-6)));
    surface = WaterSurface((origin + dir * t).xy, ripples);
    return t;
}

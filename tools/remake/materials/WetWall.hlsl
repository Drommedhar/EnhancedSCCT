// Walls, wood and metal in the rain (Lighthouse remake): water darkens them and makes them glossy, more where it
// runs down in streaks from ledges, less under overhangs (surfaces that look down stay drier).
// params[0]: x how much water darkens, y wet roughness
void Material(in PtMaterialInput i, inout PtMaterialOutput o)
{
    const float3 p = i.worldPosition;
    const float downward = saturate(-i.shadingNormal.z);
    // Streaks: long vertically, narrow horizontally
    const float streak = saturate(PtFbm(float3(p.xy * 0.02, p.z * 0.002)) * 1.6 - 0.35);
    const float wet = saturate(i.rain * (0.45 + 0.55 * streak) * (1.0 - downward * 0.8));
    o.albedo *= lerp(1.0, 1.0 - i.params[0].x * (1.0 - o.metallic * 0.7), wet);
    o.roughness = lerp(o.roughness, min(o.roughness, i.params[0].y), wet);
}

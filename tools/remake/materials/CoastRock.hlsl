// Coastal sandstone (Lighthouse remake): the spray zone over the sea dark, wet and glossy with a black-green algae
// band at the water; rain wetting the face in streaks that run down it and pooling in the hollows of the height
// map; lichen and dust on the faces that look up, high above the sea.
// params[0]: x sea level (game units), y height of the spray zone over it, z how much water darkens, w wet roughness
void Material(in PtMaterialInput i, inout PtMaterialOutput o)
{
    const float sea = i.params[0].x;
    const float spray = max(i.params[0].y, 1.0);
    const float up = saturate(i.shadingNormal.z);
    const float z = i.worldPosition.z - sea;
    const float3 p = i.worldPosition;
    // Spray zone: wettest at the water, ragged top edge
    const float edge = spray * (0.75 + 0.5 * PtFbm(float3(p.xy * 0.004, 3.1)));
    const float sprayWet = saturate(1.0 - z / edge);
    // Algae: the first metre or so over the water, patchy
    const float algae = saturate(1.0 - z / 110.0) * saturate(PtFbm(p * 0.01) * 1.6 - 0.2);
    // Rain: streaks down steep faces, pooling in hollows on flat ones
    const float streak = saturate(PtFbm(float3(p.xy * 0.012, p.z * 0.0015)) * 1.4 - 0.25);
    const float hollow = saturate((0.55 - o.height) * 3.0) * up;
    const float rainWet = saturate(i.rain * lerp(0.55 + 0.45 * streak, 1.0, hollow));
    const float wet = max(sprayWet, rainWet);
    // Lichen and dust where it looks up, high over the sea
    const float lichen = up * up * saturate((z - spray * 1.5) / 400.0) * saturate(PtFbm(p * 0.006 + 7.0) * 2.0 - 0.7);
    o.albedo = lerp(o.albedo, o.albedo * float3(0.95, 0.93, 0.78) + float3(0.06, 0.06, 0.03), lichen * 0.6);
    o.albedo = lerp(o.albedo, float3(0.035, 0.05, 0.035), algae * 0.85);
    o.albedo *= lerp(1.0, 1.0 - i.params[0].z, wet);
    o.roughness = lerp(o.roughness, i.params[0].w, wet * (1.0 - algae * 0.4));
    // Standing water in the hollows is smooth
    o.roughness = lerp(o.roughness, 0.03, hollow * i.rain * 0.8);
}

// Ground in the rain (Lighthouse remake): wet and dark, puddles of smooth water in the hollows of the height map on
// flat ground; with a sea level given, the shore below the band over it stays soaked.
// params[0]: x how much water darkens, y wet roughness, z sea level (0: none), w height of the soaked shore band
void Material(in PtMaterialInput i, inout PtMaterialOutput o)
{
    const float3 p = i.worldPosition;
    const float up = saturate(i.shadingNormal.z);
    const float shore = i.params[0].z != 0.0 ? saturate(1.0 - (p.z - i.params[0].z) / max(i.params[0].w, 1.0)) : 0.0;
    const float patches = saturate(PtFbm(p * 0.004) * 1.5 - 0.2);
    const float wet = saturate(max(i.rain * (0.6 + 0.4 * patches), shore));
    const float puddle = saturate((0.45 - o.height) * 4.0) * up * up * saturate(i.rain * 1.5 - 0.3) * patches;
    o.albedo *= lerp(1.0, 1.0 - i.params[0].x, wet);
    o.roughness = lerp(o.roughness, i.params[0].y, wet);
    o.roughness = lerp(o.roughness, 0.02, puddle);
    o.albedo = lerp(o.albedo, o.albedo * 0.6, puddle);
}

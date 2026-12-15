static const float3 STORM_MOON_DIR = float3(0.173, -0.646, 0.743);
static const float3 STORM_MOON_LIGHT = float3(0.012, 0.015, 0.019);
static const float STORM_CLOUD_SIGMA = 1.0 / 5200.0;

bool StormSkyOn()
{
    return (skyMode & 8u) != 0u;
}

float StormDensity(float3 p, float weather)
{
    const float calmBase = 76000.0;
    const float stormBase = 14000.0;
    const float calmTop = 142000.0;
    const float stormTop = 56000.0;
    const float base = lerp(calmBase, stormBase, weather);
    const float top = lerp(calmTop, stormTop, weather);
    const float h = (p.z - cameraPos.z) / max(top, 1.0);
    if (h < base / max(top, 1.0) || h > 1.0)
        return 0.0;

    const float2 wind = float2(310.0, -185.0) * skyTime;
    const float3 q = float3((p.xy + wind) * (1.0 / 24000.0), p.z * (1.0 / 42000.0));
    const float broad = SkyNoise(q) * 0.52 + SkyNoise(q * 2.03 + 11.7) * 0.31 + SkyNoise(q * 4.13 - 6.4) * 0.17;
    const float baseHeight = base / max(top, 1.0);
    const float profile = saturate((h - baseHeight) * 10.0) * saturate((1.0 - h) * 3.2);
    const float threshold = lerp(0.70, 0.56, weather);
    float density = saturate((broad - threshold + profile * 0.12) * 10.0);

    const float scudHeight = (p.z - cameraPos.z - lerp(18000.0, 5000.0, weather)) / 13000.0;
    if (scudHeight > 0.0 && scudHeight < 1.0)
    {
        const float3 scud = float3((p.xy + wind * 1.35) * (1.0 / 12500.0), scudHeight * 1.7);
        const float ragged = SkyNoise(scud) * 0.58 + SkyNoise(scud * 2.1 + 8.3) * 0.42;
        density = max(density, saturate((ragged - lerp(0.78, 0.64, weather)) * 6.0) * weather * 0.82);
    }
    return density;
}

float StormCloudShadow(float3 pos, float weather)
{
    const float2 wind = float2(310.0, -185.0) * skyTime;
    const float3 p = float3((pos.xy + wind + STORM_MOON_DIR.xy * 64000.0) * (1.0 / 42000.0), 0.63);
    const float cover = SkyNoise(p);
    const float threshold = lerp(0.72, 0.46, weather);
    return exp(-saturate((cover - threshold) * 4.0) * weather * 2.8);
}

float3 StormSkyRadiance(float3 direction, uint steps, float footprint)
{
    const float3 dir = normalize(direction);
    const float weather = saturate(skyWeather);
    const float elevation = dir.z;
    const float horizon = exp(-abs(elevation) * 28.0);
    const float3 night = float3(0.0015, 0.0022, 0.0032);
    const float3 haze = float3(0.0025, 0.0035, 0.0050) * horizon * (0.25 + 0.75 * weather);
    if (elevation <= -0.025)
        return night * saturate(1.0 + elevation * 12.0);

    const float cosMoon = dot(dir, STORM_MOON_DIR);
    const float moonAngle = acos(saturate(cosMoon));
    const float moonRadius = max(0.0105, footprint * 0.75);
    const float moonDisc = 1.0 - smoothstep(moonRadius * 0.82, moonRadius, moonAngle);
    const float3 moonRight = normalize(cross(STORM_MOON_DIR, float3(0.0, 0.0, 1.0)));
    const float moonPhase = smoothstep(-0.20, 0.20, dot(dir, moonRight) / max(moonRadius, 1e-4));
    const float3 moon = STORM_MOON_LIGHT * moonDisc * moonPhase * 3.5;
    const float3 clearSky = float3(0.0038, 0.0058, 0.0090) * (0.5 + 0.5 * saturate(elevation * 3.0));

    const float start = lerp(18000.0, 5000.0, weather) / max(elevation, 0.008);
    const float end = min(lerp(142000.0, 76000.0, weather) / max(elevation, 0.008), start + 220000.0);
    if (start > 1800000.0)
        return clearSky + haze + moon;

    const uint count = clamp(steps, 4u, 16u);
    const float stepLength = (end - start) / float(count);
    float transmittance = 1.0;
    float3 cloudLight = 0.0;
    [loop]
    for (uint i = 0; i < count; ++i)
    {
        const float3 p = cameraPos + dir * (start + stepLength * (float(i) + 0.5));
        const float density = StormDensity(p, weather);
        if (density <= 0.001)
            continue;

        float above = 0.0;
        [unroll]
        for (uint k = 1; k <= 3u; ++k)
            above += StormDensity(p + STORM_MOON_DIR * (9000.0 * float(k)), weather);
        const float moonThrough = exp(-above * 9000.0 * STORM_CLOUD_SIGMA);
        const float extinction = density * STORM_CLOUD_SIGMA;
        const float absorbed = 1.0 - exp(-extinction * stepLength);
        const float underside = saturate(0.45 + dir.z * 1.8);
        const float3 ambient = float3(0.012, 0.016, 0.022) * (0.3 + 0.7 * underside);
        const float moonPhaseLight = pow(saturate(dot(-dir, STORM_MOON_DIR)), 3.0);
        const float3 source = ambient * (1.0 + density * 0.75) +
            STORM_MOON_LIGHT * moonThrough * (0.08 + 0.92 * moonPhaseLight) * (1.0 + density * 1.8);
        cloudLight += transmittance * absorbed * source;
        transmittance *= 1.0 - absorbed;
        if (transmittance < 0.015)
            break;
    }

    const float rainNoise = SkyNoise(float3(dir.xy * float2(190.0, 13.0), skyTime * 0.035));
    const float rainCurtain = smoothstep(0.48, 0.76, rainNoise) * horizon * weather;
    const float3 rainHaze = float3(0.002, 0.003, 0.004) * rainCurtain;
    float3 flashLight = 0.0;
    if (stormFlash > 0.001 && weather > 0.001)
    {
        const float3 flashDir = normalize(stormFlashPosition - cameraPos);
        const float flashAngle = acos(saturate(dot(dir, flashDir)));
        const float flashLobe = exp(-flashAngle * flashAngle * 180.0) * stormFlash * weather;
        flashLight = float3(0.38, 0.47, 0.58) * flashLobe * (1.0 - transmittance);
    }
    const float skyExposure = lerp(1.0, 0.08, weather);
    return (clearSky * transmittance + cloudLight + haze + rainHaze) * skyExposure +
        moon * transmittance + flashLight;
}

float3 StormMoonLight(float3 pos, out float3 toMoon)
{
    toMoon = STORM_MOON_DIR;
    return STORM_MOON_LIGHT * StormCloudShadow(pos, saturate(skyWeather));
}

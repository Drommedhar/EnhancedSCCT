// The ocean's waves (docs/PathTracing_Ocean_Plan.md step 2): a storm's wave spectrum (JONSWAP, from the wind's speed and
// fetch, with a swell from its own direction) in OCEAN_CASCADES sizes of OCEAN_FFT x OCEAN_FFT waves, each a square of
// the sea (fft.lengths, metres) the waves repeat over, turned each frame into heights, sideways displacement (choppy
// crests) and slopes by inverse FFTs. Animated by the game's time (a timedemo plays it the same every time).
// InitCS: the spectrum's amplitudes at time 0 (h0), once for the level's values: a cascade holds the waves of its band of
//   wavenumbers, so no wave is in two of them.
// SpectrumCS: each frame, the spectrum at the time: four complex fields per cascade, each two real fields packed (the
//   heights and the x displacement, the y displacement and the x slope, the y slope and dDx/dx, dDy/dy and dDx/dy).
// FftCS: an inverse FFT of OCEAN_FFT points along each row (fft.pass 0) or column (1) of all four, in group shared memory.
// ResolveCS: the fields out of the FFT's order and sign into the textures the tracer samples (pt_water.hlsli OceanField):
//   displacement (x, y, height in units; w dDx/dy) and derivatives (slope x, y; dDx/dx, dDy/dy).

#define OCEAN_FFT_RS "RootFlags(0), " \
    "DescriptorTable(UAV(u0, space=8, numDescriptors=15, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE)), " \
    "RootConstants(num32BitConstants=24, b0)"

#define OCEAN_FFT       256          // pt_backend_render.cpp OceanFftSize
#define OCEAN_FFT_LOG2  8
#define OCEAN_CASCADES  3
#define PI              3.14159265358979

RWTexture2D<float4> spectrum0[OCEAN_CASCADES] : register(u0, space8);    // h0(k), conj(h0(-k))
RWTexture2D<float4> fieldA[OCEAN_CASCADES]    : register(u3, space8);    // Dz + i Dx, Dy + i Sx
RWTexture2D<float4> fieldB[OCEAN_CASCADES]    : register(u6, space8);    // Sy + i Dxx, Dyy + i Dxy
RWTexture2D<float4> displace[OCEAN_CASCADES]  : register(u9, space8);    // RGBA16F: Dx, Dy, Dz (units), Dxy
RWTexture2D<float4> derive[OCEAN_CASCADES]    : register(u12, space8);   // RGBA16F: Sx, Sy, Dxx, Dyy

cbuffer OceanFft : register(b0)
{
    float4 lengths;   // the cascades' squares (metres); w: the game's seconds
    float4 wind;      // speed (m/s), direction (radians, where the waves run to), fetch (m), the heights' scale
    float4 swell;     // its share of the heights (0 none), direction (radians), its wind's speed (m/s), the spreading's
                      // exponent of the wind's waves (cos^2s: lower is a wider, more confused sea)
    float4 misc;      // choppiness, units a metre, gravity (m/s^2), fft.pass (FftCS: 0 rows, 1 columns) as a float
    float4 driftA;    // how far the sea has moved past the level (metres; a ship under way: OceanVessel), wrapped to each
    float4 driftB;    // cascade's square: the first's xy, the second's zw; the third's xy
};

// The wavenumber of a texel (centred: the middle texel is k = 0), radians a metre
float2 WaveNumber(int2 texel, float length)
{
    return (float2(texel) - OCEAN_FFT / 2) * (2.0 * PI / length);
}

// A cascade's band: from the shortest wave the cascade before holds, up to the shortest the next one holds
bool InBand(float k, uint cascade)
{
    const float lo = cascade == 0u ? 0.0 : 2.0 * PI / lengths[cascade] * 6.0;
    const float hi = cascade + 1u >= OCEAN_CASCADES ? 1e9 : 2.0 * PI / lengths[cascade + 1u] * 6.0;
    return k >= lo && k < hi;
}

// JONSWAP: the energy of waves of angular frequency w from a wind of speed u over a fetch (m)
float Jonswap(float w, float u, float fetch, float g)
{
    const float alpha = 0.076 * pow(u * u / (fetch * g), 0.22);
    const float peak = 22.0 * pow(g * g / (u * fetch), 1.0 / 3.0);
    const float sigma = w <= peak ? 0.07 : 0.09;
    const float r = exp(-(w - peak) * (w - peak) / (2.0 * sigma * sigma * peak * peak));
    return alpha * g * g / pow(w, 5.0) * exp(-1.25 * pow(peak / w, 4.0)) * pow(3.3, r);
}

// Spreading about a direction, cos^2s of half the angle, normalised (Gamma(s + 1) / (2 sqrt(pi) Gamma(s + 1/2)), from
// Stirling's series: fine for s >= 1)
float Spread(float angle, float s)
{
    const float c = abs(cos(0.5 * angle));
    const float norm = sqrt(s) / (2.0 * sqrt(PI)) * (1.0 + 1.0 / (8.0 * s));
    return norm * pow(c, 2.0 * s);
}

// A texel's energy (m^2 per (rad/m)^2) in its cascade
float Energy(float2 k, uint cascade)
{
    const float len = length(k);
    if (len < 1e-6 || !InBand(len, cascade))
        return 0.0;
    const float g = misc.z;
    const float w = sqrt(g * len);
    const float dwdk = g / (2.0 * w);
    const float theta = atan2(k.y, k.x);
    float e = Jonswap(w, max(wind.x, 0.5), max(wind.z, 1000.0), g) * Spread(theta - wind.y, max(swell.w, 1.0));
    if (swell.x > 0.0)
        e += swell.x * Jonswap(w, max(swell.z, 0.5), 1e6, g) * Spread(theta - swell.y, 24.0);
    // The shortest waves damped (no capillary waves to speak of at this scale)
    e *= exp(-len * len * 0.0004);
    return wind.w * e * dwdk / len;
}

// Two normal random numbers for a texel (Box-Muller over a hash: the same sea every time)
float2 Gauss(uint2 texel, uint cascade)
{
    uint h = texel.x * 1973u + texel.y * 9277u + cascade * 26699u + 1u;
    h = (h ^ 61u) ^ (h >> 16); h *= 9u; h ^= h >> 4; h *= 0x27d4eb2du; h ^= h >> 15;
    uint h2 = h * 747796405u + 2891336453u;
    h2 = ((h2 >> ((h2 >> 28u) + 4u)) ^ h2) * 277803737u; h2 ^= h2 >> 22u;
    const float u1 = max(float(h & 0xFFFFFFu) / 16777216.0, 1e-7);
    const float u2 = float(h2 & 0xFFFFFFu) / 16777216.0;
    const float r = sqrt(-2.0 * log(u1));
    return r * float2(cos(2.0 * PI * u2), sin(2.0 * PI * u2));
}

float2 H0(int2 texel, uint cascade)
{
    const float length = lengths[cascade];
    const float2 k = WaveNumber(texel, length);
    const float dk = 2.0 * PI / length;
    return Gauss(uint2((texel + OCEAN_FFT) % OCEAN_FFT), cascade) * sqrt(0.5 * Energy(k, cascade) * dk * dk);
}

float2 Mul(float2 a, float2 b)
{
    return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

// a + i b, both complex
float2 PackI(float2 a, float2 b)
{
    return float2(a.x - b.y, a.y + b.x);
}

[RootSignature(OCEAN_FFT_RS)]
[numthreads(8, 8, 1)]
void InitCS(uint3 id : SV_DispatchThreadID)
{
    const uint cascade = id.z;
    const int2 texel = int2(id.xy);
    const float2 h = H0(texel, cascade);
    const float2 minus = H0((OCEAN_FFT - texel) % OCEAN_FFT, cascade);
    spectrum0[cascade][texel] = float4(h, minus.x, -minus.y);
}

[RootSignature(OCEAN_FFT_RS)]
[numthreads(8, 8, 1)]
void SpectrumCS(uint3 id : SV_DispatchThreadID)
{
    const uint cascade = id.z;
    const int2 texel = int2(id.xy);
    const float4 h0 = spectrum0[cascade][texel];
    const float2 k = WaveNumber(texel, lengths[cascade]);
    const float len = max(length(k), 1e-6);
    const float w = sqrt(misc.z * len) * lengths.w;
    float2 e;
    sincos(w, e.y, e.x);
    float2 h = Mul(h0.xy, e) + Mul(h0.zw, float2(e.x, -e.y));          // Hermitian: the heights are real
    // The whole sea moved by the drift: each wave turned by its phase over that way
    const float2 drift = cascade == 0u ? driftA.xy : cascade == 1u ? driftA.zw : driftB.xy;
    float2 moved;
    sincos(-dot(k, drift), moved.y, moved.x);
    h = Mul(h, moved);
    const float2 ih = float2(-h.y, h.x);                               // i h
    const float2 dx = -ih * (k.x / len);
    const float2 dy = -ih * (k.y / len);
    const float2 sx = ih * k.x;
    const float2 sy = ih * k.y;
    const float2 dxx = h * (k.x * k.x / len);
    const float2 dyy = h * (k.y * k.y / len);
    const float2 dxy = h * (k.x * k.y / len);
    fieldA[cascade][texel] = float4(PackI(h, dx), PackI(dy, sx));
    fieldB[cascade][texel] = float4(PackI(sy, dxx), PackI(dyy, dxy));
}

groupshared float4 fftA[2][OCEAN_FFT];
groupshared float4 fftB[2][OCEAN_FFT];

uint Reverse(uint i)
{
    return reversebits(i) >> (32u - OCEAN_FFT_LOG2);
}

// One row (pass 0) or column (1) of a cascade (the group's y): an inverse FFT of the four packed fields
[RootSignature(OCEAN_FFT_RS)]
[numthreads(OCEAN_FFT, 1, 1)]
void FftCS(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID)
{
    const uint cascade = group.y;
    const uint row = group.x;
    const uint i = thread.x;
    const bool columns = misc.w > 0.5;
    const uint2 from = columns ? uint2(row, Reverse(i)) : uint2(Reverse(i), row);
    fftA[0][i] = fieldA[cascade][from];
    fftB[0][i] = fieldB[cascade][from];
    GroupMemoryBarrierWithGroupSync();
    uint read = 0u;
    [unroll]
    for (uint stage = 0u; stage < OCEAN_FFT_LOG2; ++stage)
    {
        const uint span = 1u << stage;
        const uint start = i & ~(2u * span - 1u);
        const uint j = i & (span - 1u);
        const bool top = (i & span) == 0u;
        float2 w;
        sincos(PI * float(j) / float(span), w.y, w.x);   // e^(+i 2 pi j / (2 span)): inverse
        const float4 a0 = fftA[read][start + j], a1 = fftA[read][start + j + span];
        const float4 b0 = fftB[read][start + j], b1 = fftB[read][start + j + span];
        const float4 wa = float4(Mul(w, a1.xy), Mul(w, a1.zw));
        const float4 wb = float4(Mul(w, b1.xy), Mul(w, b1.zw));
        fftA[read ^ 1u][i] = top ? a0 + wa : a0 - wa;
        fftB[read ^ 1u][i] = top ? b0 + wb : b0 - wb;
        GroupMemoryBarrierWithGroupSync();
        read ^= 1u;
    }
    const uint2 to = columns ? uint2(row, i) : uint2(i, row);
    fieldA[cascade][to] = fftA[read][i];
    fieldB[cascade][to] = fftB[read][i];
}

[RootSignature(OCEAN_FFT_RS)]
[numthreads(8, 8, 1)]
void ResolveCS(uint3 id : SV_DispatchThreadID)
{
    const uint cascade = id.z;
    const uint2 texel = id.xy;
    // The spectrum was centred: every other texel's sign flips
    const float sign = ((texel.x + texel.y) & 1u) != 0u ? -1.0 : 1.0;
    const float4 a = fieldA[cascade][texel] * sign;
    const float4 b = fieldB[cascade][texel] * sign;
    const float chop = misc.x, units = misc.y;
    // a: Dz + i Dx, Dy + i Sx; b: Sy + i Dxx, Dyy + i Dxy
    displace[cascade][texel] = float4(a.y * chop * units, a.z * chop * units, a.x * units, b.w * chop);
    derive[cascade][texel] = float4(a.w, b.x, b.y * chop, b.z * chop);
}

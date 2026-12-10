// HDR10 output (pt_hdr_output.cpp), D3D9 shader model 3 (fxc): the frame as the game shows it, its highlights carried past
// paper white from the traced scene, in BT.2020 and PQ for the swap chain of the HDR window.
//
// The game's frame (its glow, vision filters, fades, HUD and menus) is mapped to paper white as Windows maps SDR. Where
// the scene the tracer composited held more than the game's white and the game's frame shows that white, the rest of
// it is added. Pixels the HUD or a menu drew on (the frame differs from the picture taken as they started) keep the
// game's frame. The sum rolls off towards the peak.

sampler2D shownFrame : register(s0);   // the back buffer at Present (sRGB, 8 bit)
sampler2D beforeUi   : register(s1);   // the back buffer as the page stack (HUD, menus) started on it
sampler2D scene      : register(s2);   // the scene colour target at the end of the main view (composite.hlsl LinearToScctHdr)

float4 nits    : register(c0);   // x paper white, y peak, z where the roll-off starts, w 1: highlights from the scene
float4 options : register(c1);   // x 1: beforeUi was taken this frame; y 1: gamma 2.2 for the game's frame, 0: sRGB;
                                 // z 1: debug view (red: drawn by the HUD or a menu, green: a highlight added)

struct VsOut
{
    float4 position : POSITION;
    float2 uv       : TEXCOORD0;
};

VsOut VSMain(float4 position : POSITION, float2 uv : TEXCOORD0)
{
    VsOut o;
    o.position = position;
    o.uv = uv;
    return o;
}

float3 SrgbToLinear(float3 c)
{
    c = saturate(c);
    const float3 low = c / 12.92;
    const float3 high = pow((c + 0.055) / 1.055, 2.4);
    return lerp(low, high, step(0.04045, c));
}

// composite.hlsl ScctHdrToLinearExact: the inverse of its LinearToScctHdr
float3 ScctHdrToLinear(float3 g)
{
    g = max(g, 0.0);
    const float3 s = lerp(g / 12.92, pow((g + 0.055) / 1.055, 2.4), step(0.04045, g));
    const float3 y = min(s - 1.0, 2.8);
    return lerp(s, 1.0 + y / max(1.6 - 0.55 * y, 1e-3), step(1.0, s));
}

float3 Pq(float3 nitsRgb)
{
    const float m1 = 0.1593017578125;
    const float m2 = 78.84375;
    const float c1 = 0.8359375;
    const float c2 = 18.8515625;
    const float c3 = 18.6875;
    const float3 y = pow(max(nitsRgb / 10000.0, 1e-10), m1);
    return pow((c1 + c2 * y) / (1.0 + c3 * y), m2);
}

float4 PSMain(float2 uv : TEXCOORD0) : COLOR
{
    const float3 shown = tex2D(shownFrame, uv).rgb;
    const float3 shownLinear = options.y > 0.5 ? pow(saturate(shown), 2.2) : SrgbToLinear(shown);

    float3 added = 0.0;
    float drawnOver = 0.0;
    if (nits.w > 0.5)
    {
        if (options.x > 0.5)
        {
            const float3 d = abs(shown - tex2D(beforeUi, uv).rgb);
            drawnOver = step(1.5 / 255.0, max(d.r, max(d.g, d.b)));
        }
        const float3 traced = ScctHdrToLinear(tex2D(scene, uv).rgb);
        // Only where the game's frame stands at its white: a fade or a darkened view keeps what the game made of it
        const float3 atWhite = saturate((shown - 0.94) / 0.05);
        added = max(traced - 1.0, 0.0) * atWhite * (1.0 - drawnOver);
    }

    const float3 linear709 = shownLinear + added;
    // BT.709 to BT.2020, in nits
    float3 c = float3(dot(float3(0.6274040, 0.3292820, 0.0433136), linear709),
                      dot(float3(0.0690970, 0.9195400, 0.0113612), linear709),
                      dot(float3(0.0163916, 0.0880132, 0.8955950), linear709)) * nits.x;
    c = max(c, 0.0);

    // Roll off each channel above the knee towards the peak: the brightest highlights go to white, as the game's clip
    // makes them
    const float span = max(nits.y - nits.z, 1.0);
    const float3 rolled = nits.z + span * (1.0 - exp(-max(c - nits.z, 0.0) / span));
    c = lerp(c, rolled, step(nits.z, c));

    float3 signal = Pq(c);
    if (options.z > 0.5)
        signal = float3(drawnOver * 0.5, saturate(max(added.r, max(added.g, added.b))) * 0.5, dot(signal, 1.0 / 3.0) * 0.5);
    return float4(signal, 1.0);
}

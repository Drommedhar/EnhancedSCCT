// The game's own frame as the 64-bit reconstructor's input (PathTracingDev.RasterThroughSidecar): no tracing; the game draws
// its lit image, and this pass hands that image, its depth and the camera's motion to the sidecar, whose upscaler (FSR at
// native resolution: anti-aliasing only) runs on it as on the traced image; the composite writes the result back.
// The colour goes in the emissive input (the compose step adds it to nothing: albedo and light are left 0), linear (the
// exact inverse of the composite's LinearToScctHdr). Motion vectors from the camera alone: the depth's point, where last
// frame's camera saw it (objects that move themselves have none; the game's projection is not jittered).
#define RS "RootConstants(num32BitConstants=32, b0), " \
    "DescriptorTable(SRV(t0, numDescriptors=2, flags=DESCRIPTORS_VOLATILE)), " \
    "DescriptorTable(UAV(u0, numDescriptors=14, flags=DESCRIPTORS_VOLATILE | DATA_VOLATILE))"

cbuffer Params : register(b0)
{
    row_major float4x4 viewToPrevClip;  // 0..15: a point of this frame's view space to last frame's clip space
    float4 proj0;                       // 16..19: the projection's p00, p11, p20, p21
    float4 proj1;                       // 20..23: p30, p31, p23, p33
    float4 depthProjection;             // 24..27: device depth = (z * x + y) / (z * z' + w), z the view depth
    uint2  size;                        // 28..29: the render size (the target's: native)
    uint   flags;                       // 30: 1 = clear the inputs this pass leaves alone; 2 = history valid
    uint   pad;
};

Texture2D<float4> sceneColor : register(t0);   // the game's scene colour target, its gamma-space HDR
Texture2D<float>  sceneDepth : register(t1);   // the game's depth, device [0, 1]

// pt::ipc::SharedTexture 0..13 (S_OutputHdr, display size, is the sidecar's output and left alone)
RWTexture2D<float>  linearDepth   : register(u0);
RWTexture2D<float>  deviceDepth   : register(u1);
RWTexture2D<float4> motionVectors : register(u2);
RWTexture2D<float4> normalsOct    : register(u3);
RWTexture2D<float4> worldNormals  : register(u4);
RWTexture2D<float4> diffuseAlbedo : register(u5);
RWTexture2D<float4> specAlbedo    : register(u6);
RWTexture2D<float4> emissive      : register(u7);
RWTexture2D<float4> directDiff    : register(u8);
RWTexture2D<float4> directSpec    : register(u9);
RWTexture2D<float4> indirectDiff  : register(u10);
RWTexture2D<float4> indirectSpec  : register(u11);
RWTexture2D<float4> fogScreen     : register(u13);

// composite.hlsl ScctHdrToLinearExact
float3 ScctHdrToLinear(float3 g)
{
    g = max(g, 0.0);
    const float3 s = select(g <= 0.04045, g / 12.92, pow((g + 0.055) / 1.055, 2.4));
    const float3 y = min(s - 1.0, 2.8);
    return select(s <= 1.0, s, 1.0 + y / max(1.6 - 0.55 * y, 1e-3));
}

[RootSignature(RS)]
[numthreads(8, 8, 1)]
void InputCS(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= size))
        return;

    const float d = sceneDepth.Load(int3(id.xy, 0));
    const bool surface = d < 1.0;
    // The view depth the device depth stands for
    const float den = d * depthProjection.z - depthProjection.x;   // negative for the game's projection: d < its far plane's
    const float z = surface && abs(den) > 1e-9 ? (depthProjection.y - d * depthProjection.w) / den : 0.0;

    float4 motion = 0.0;
    if (surface && (flags & 2u) != 0u && z > 1e-4)
    {
        const float2 ndc = float2((id.x + 0.5) / size.x * 2.0 - 1.0, 1.0 - (id.y + 0.5) / size.y * 2.0);
        const float w = z * proj1.z + proj1.w;
        const float3 view = float3((ndc.x * w - z * proj0.z - proj1.x) / proj0.x,
                                   (ndc.y * w - z * proj0.w - proj1.y) / proj0.y, z);
        const float4 prevClip = mul(float4(view, 1.0), viewToPrevClip);
        if (prevClip.w > 1e-5)
        {
            const float2 curUV = (float2(id.xy) + 0.5) / float2(size);
            const float2 prevUV = float2(prevClip.x / prevClip.w * 0.5 + 0.5, 0.5 - prevClip.y / prevClip.w * 0.5);
            motion = float4(prevUV - curUV, prevClip.w - z, 0.0);
        }
    }

    linearDepth[id.xy] = z;
    deviceDepth[id.xy] = surface ? d : 1.0;
    motionVectors[id.xy] = motion;
    // a: the hit mask, where the composite lays the result over the game's own image (not the sky the game draws later)
    diffuseAlbedo[id.xy] = float4(0, 0, 0, surface ? 1.0 : 0.0);
    emissive[id.xy] = float4(ScctHdrToLinear(sceneColor.Load(int3(id.xy, 0)).rgb), 0.0);

    if ((flags & 1u) != 0u)
    {
        normalsOct[id.xy] = 0.0;
        worldNormals[id.xy] = 0.0;
        specAlbedo[id.xy] = 0.0;
        directDiff[id.xy] = 0.0;
        directSpec[id.xy] = 0.0;
        indirectDiff[id.xy] = 0.0;
        indirectSpec[id.xy] = 0.0;
        fogScreen[id.xy] = float4(0, 0, 0, 1);
    }
}

// The displaced meshes (displace.hlsl) in the game's own vertex layout, for the raster layers to draw them with the game's
// shaders (pt_backend_scene.cpp ReliefCopy, pt_raster.cpp). Each vertex of the displaced mesh is a point of its patch's
// lattice, so a weight of its triangle of the mesh's three corners: every element the game's vertex declaration reads is
// those corners' value weighted so, decoded and encoded again in its own type, the position the displaced one itself.
// Bytes no element covers come from the nearest corner. Each stream is written in its own layout, the vertices one after
// another from the chunk's first.

#define RS "RootConstants(num32BitConstants=44, b0), UAV(u0), UAV(u1), SRV(t0), SRV(t1), SRV(t2), SRV(t3), SRV(t4), UAV(u2)"

#define MAX_ELEMENTS 16
#define MAX_STREAMS 4

cbuffer Copy : register(b0)
{
    uint  outVertex;      // vertex arena: the displaced mesh's vertex 0
    uint  baseVertex;     // its mesh's vertex 0
    uint  baseIndex;      // its mesh's first index (relative to baseVertex)
    uint  patches;
    uint  first;          // the chunk's first vertex of the displaced mesh
    uint  count;          // its vertices
    uint  gameFirst;      // the game's vertex of the mesh's vertex 0
    uint  elementCount;
    uint  stamp;          // written at stampOffset once the chunk is done: the CPU's check that it ran
    uint  stampOffset;
    uint  pad0, pad1;
    uint4 elements[MAX_ELEMENTS / 4];   // per element: its offset (bits 0..11), stream (12..13), type (16..23), position (31)
    uint4 srcOffset;      // per stream: the byte of the game's vertex 0 in its copy
    uint4 stride;
    uint4 srcLimit;       // bytes in the copy
    uint4 outOffset;      // per stream: the output's byte of the chunk's first vertex
};

RWByteAddressBuffer arenaVertices : register(u0);
RWByteAddressBuffer arenaIndices  : register(u1);
ByteAddressBuffer   records       : register(t0);   // per patch as displace.hlsl reads them, no header
ByteAddressBuffer   stream0       : register(t1);
ByteAddressBuffer   stream1       : register(t2);
ByteAddressBuffer   stream2       : register(t3);
ByteAddressBuffer   stream3       : register(t4);
RWByteAddressBuffer output        : register(u2);

#define VERTEX_STRIDE 32
#define PATCH_BYTES 64u

uint Element(uint i)
{
    return elements[i / 4][i % 4];
}

uint StreamWord(uint s, uint address)
{
    if (address + 4u > srcLimit[s])
        return 0u;
    return s == 0u ? stream0.Load(address) : s == 1u ? stream1.Load(address) : s == 2u ? stream2.Load(address) : stream3.Load(address);
}

uint GameWord(uint s, uint vertex, uint byteInVertex)
{
    return StreamWord(s, srcOffset[s] + vertex * stride[s] + byteInVertex);
}

// ---- The lattice, as displace.hlsl has it

uint RowStart(uint a, uint level)
{
    return a * (level + 1u) - (a * (a - 1u)) / 2u;
}

uint VertexRow(uint q, uint level)
{
    const float b = 2.0 * float(level) + 3.0;
    uint a = uint(max(floor((b - sqrt(max(b * b - 8.0 * float(q), 0.0))) * 0.5), 0.0));
    a = min(a, level);
    while (a > 0u && RowStart(a, level) > q)
        --a;
    while (a < level && RowStart(a + 1u, level) <= q)
        ++a;
    return a;
}

uint FindPatch(uint k)
{
    uint lo = 0, hi = patches - 1u;
    while (lo < hi)
    {
        const uint mid = (lo + hi + 1u) >> 1;
        if (records.Load(mid * PATCH_BYTES) <= k)
            lo = mid;
        else
            hi = mid - 1u;
    }
    return lo;
}

// ---- Words of the game's types, weighted: lanes decoded, weighted, rounded back

uint MixBytes(uint3 w, float3 b, bool isSigned)
{
    uint result = 0u;
    for (uint lane = 0; lane < 4u; ++lane)
    {
        const uint shift = lane * 8u;
        float3 v = float3((w >> shift) & 255u);
        if (isSigned)
            v = select(v >= 128.0, v - 256.0, v);
        const int r = int(round(dot(v, b)));
        result |= (uint(isSigned ? clamp(r, -128, 127) : clamp(r, 0, 255)) & 255u) << shift;
    }
    return result;
}

uint MixShorts(uint3 w, float3 b, bool isSigned)
{
    uint result = 0u;
    for (uint lane = 0; lane < 2u; ++lane)
    {
        const uint shift = lane * 16u;
        float3 v = float3((w >> shift) & 0xFFFFu);
        if (isSigned)
            v = select(v >= 32768.0, v - 65536.0, v);
        const int r = int(round(dot(v, b)));
        result |= (uint(isSigned ? clamp(r, -32768, 32767) : clamp(r, 0, 65535)) & 0xFFFFu) << shift;
    }
    return result;
}

uint MixHalves(uint3 w, float3 b)
{
    const float3 lo = f16tof32(w), hi = f16tof32(w >> 16);
    return f32tof16(dot(lo, b)) | (f32tof16(dot(hi, b)) << 16);
}

uint MixTens(uint3 w, float3 b, bool isSigned, uint nearest)
{
    uint result = nearest & 0xC0000000u;
    for (uint lane = 0; lane < 3u; ++lane)
    {
        const uint shift = lane * 10u;
        float3 v = float3((w >> shift) & 1023u);
        if (isSigned)
            v = select(v >= 512.0, v - 1024.0, v);
        const int r = int(round(dot(v, b)));
        result |= (uint(isSigned ? clamp(r, -511, 511) : clamp(r, 0, 1023)) & 1023u) << shift;
    }
    return result;
}

// D3DDECLTYPE: 0..3 FLOAT1..4, 4 D3DCOLOR, 5 UBYTE4, 6 SHORT2, 7 SHORT4, 8 UBYTE4N, 9 SHORT2N, 10 SHORT4N, 11 USHORT2N,
// 12 USHORT4N, 13 UDEC3, 14 DEC3N, 15 FLOAT16_2, 16 FLOAT16_4
uint TypeWords(uint type)
{
    if (type <= 3u)
        return type + 1u;
    return type == 7u || type == 10u || type == 12u || type == 16u ? 2u : 1u;
}

uint MixWord(uint type, uint3 w, float3 b, uint nearest)
{
    switch (type)
    {
    case 0u: case 1u: case 2u: case 3u:
        return asuint(dot(asfloat(w), b));
    case 4u: case 8u:
        return MixBytes(w, b, false);
    case 6u: case 7u: case 9u: case 10u:
        return MixShorts(w, b, true);
    case 11u: case 12u:
        return MixShorts(w, b, false);
    case 13u:
        return MixTens(w, b, false, nearest);
    case 14u:
        return MixTens(w, b, true, nearest);
    case 15u: case 16u:
        return MixHalves(w, b);
    default:   // UBYTE4: indices, never between
        return nearest;
    }
}

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    if (id.x == 0u)
        output.Store(stampOffset, stamp);
    if (id.x >= count)
        return;
    const uint k = first + id.x;

    // Its patch, its point of the patch's lattice, and so its weights of the mesh triangle's corners
    const uint at = FindPatch(k) * PATCH_BYTES;
    const uint4 h = records.Load4(at);
    const float3 w0 = asfloat(records.Load3(at + 16u)), w1 = asfloat(records.Load3(at + 32u)), w2 = asfloat(records.Load3(at + 48u));
    const uint level = 1u << (h.z & 31u);
    const uint q = k - h.x;
    const uint a = VertexRow(q, level);
    const uint bb = q - RowStart(a, level);
    const float3 lattice = float3(level - a - bb, a, bb) / float(level);
    float3 b = w0 * lattice.x + w1 * lattice.y + w2 * lattice.z;
    b /= max(b.x + b.y + b.z, 1e-6);
    const uint3 corners = arenaIndices.Load3((baseIndex + h.w * 3u) * 4u) + gameFirst;
    const uint nearestCorner = b.x >= b.y && b.x >= b.z ? corners.x : b.y >= b.z ? corners.y : corners.z;
    const float3 position = asfloat(arenaVertices.Load3((outVertex + k) * VERTEX_STRIDE));

    // The nearest corner's bytes, then each element over them
    for (uint s = 0; s < MAX_STREAMS; ++s)
    {
        const uint dst = outOffset[s] + id.x * stride[s];
        for (uint byte = 0; byte < stride[s]; byte += 4u)
            output.Store(dst + byte, GameWord(s, nearestCorner, byte));
    }
    for (uint e = 0; e < elementCount; ++e)
    {
        const uint desc = Element(e);
        const uint offset = desc & 0xFFFu, s = (desc >> 12) & 3u, type = (desc >> 16) & 0xFFu;
        const uint dst = outOffset[s] + id.x * stride[s] + offset;
        if ((desc & 0x80000000u) != 0u)
        {
            output.Store3(dst, asuint(position));   // FLOAT3, or FLOAT4 keeping the corner's w
            continue;
        }
        const uint words = TypeWords(type);
        for (uint i = 0; i < words; ++i)
        {
            const uint byte = offset + i * 4u;
            const uint3 w = uint3(GameWord(s, corners.x, byte), GameWord(s, corners.y, byte), GameWord(s, corners.z, byte));
            output.Store(dst + i * 4u, MixWord(type, w, b, GameWord(s, nearestCorner, byte)));
        }
    }
}

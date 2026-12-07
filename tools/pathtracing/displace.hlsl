// Real relief for the game's parallax surfaces (Graphics.PathTracingDisplacement, pt_backend_scene.cpp Displaced): a
// static mesh whose material has a height map is gathered again as geometry, each triangle split into a lattice and every
// vertex moved along its normal by the height the game's parallax gives it. The game's lit world shaders shift the texture
// coordinates by (h * c4.x - c4.y) * normalize(view * c4.zzw).xy, h the height map's green channel. Seen near along the
// normal that shift is (h * c4.x - c4.y) * (c4.z / c4.w) * view.xy / view.z, the parallax of a point that many texture
// units off the surface (c4.z / c4.w is 2: the relief is twice the shift's factor). That depth, in object units and times
// pt_backend_scene.cpp ReliefDepthFactor, is the height here: h * scale - bias, half the relief above the mesh and half below it, as the game centres it. Rays then meet
// the relief itself: its silhouettes, its shadows, its reflections.
// The detail follows the camera (pt_backend_scene.cpp EvaluateRelief): the mesh's triangles are split into patches by
// halving longest edges, so that patches meet edge to edge, small near the camera and as large as the triangles far from
// it. Each patch has its own level, a power of two, as fine as a step every few pixels where it is nearest the camera and
// never finer than a few texels of the height map (ReliefTexelsPerStep); each edge has one level the patches on it share, never finer than theirs.
// A patch finer than an edge places the points it has there on the straight line between the edge's own points, so both
// sides of an edge meet. A patch's corners are weights of its triangle's corners, summed so that a point two triangles
// share comes out the same from both (Weighted). The height map is read
// at the mip a vertex's distance gives its steps, which depends on its position only, so a point both sides compute
// comes out the same. Where triangles do not share an edge smoothly (a seam of the texture or of the normals, an open
// border, a hard corner) the relief fades to the surface over two steps: the passes below find those edges by their
// positions.
//   ClearCS:     the edge and corner tables
//   InsertCS:    each triangle edge into the edge table, by its two end positions
//   ClassifyCS:  an edge no other triangle shares with the same normals and texture coordinates at its ends is a seam:
//                its triangle's bit, its ends into the corner table
//   CornersCS:   a triangle's corners that stand on a seam
//   DisplaceCS:  the vertices and triangles of the patches the CPU uploaded

#define RS "RootConstants(num32BitConstants=28, b0), UAV(u0), UAV(u1), UAV(u2), " \
    "DescriptorTable(SRV(t0, space=2, numDescriptors=unbounded, flags=DESCRIPTORS_VOLATILE)), " \
    "SRV(t0, space=3), " \
    "StaticSampler(s0, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_WRAP, addressV=TEXTURE_ADDRESS_WRAP, addressW=TEXTURE_ADDRESS_WRAP)"

cbuffer Displace : register(b0)
{
    uint   baseVertex;      // the mesh's vertex 0 in the vertex arena
    uint   baseIndex;       // its first index in the index arena (indices are relative to baseVertex)
    uint   triangles;
    uint   cameraCount;     // positions in the records' header, object space
    uint   outVertex;       // the displaced mesh's vertex 0
    uint   outIndex;        // its first index
    uint   heightTexture;   // bindless slot
    float  lodScale;        // texels of the height map per step, per unit of distance from the camera
    float  scale;           // object units per unit of height (c4.x * c4.z / c4.w of the game's parallax, in object units)
    uint   edgeMask;        // edge table entries - 1 (a power of two)
    uint   cornerMask;      // corner table entries - 1
    uint   cornerOffset;    // bytes into the scratch buffer: the corner table
    uint   flagsOffset;     // per triangle: bits 0..2 its edges that are seams, 3..5 its corners that stand on one
    uint   totalVertices;   // of the displaced mesh
    uint   totalTriangles;
    uint   patches;         // records after the header
    float4 rowU;            // the height map's texture coordinates from the vertex's (InstanceRecord::normalUvRowU/V)
    float4 rowV;
    uint   packedNormal;    // the mesh carries a vertex colour: its normal packed, the colour beside it (gather.hlsl)
    float  bias;            // object units the relief is moved down by (c4.y * c4.z / c4.w)
    uint   threadBase;      // the first thread of this dispatch: big meshes take several (DisplaceDispatch)
    uint   pad1;
};

RWByteAddressBuffer arenaVertices : register(u0);
RWByteAddressBuffer arenaIndices  : register(u1);
RWByteAddressBuffer scratch       : register(u2);   // edge table from 0, then the corner table, flags
Texture2D<float4> textures[] : register(t0, space2);
// The cameras (RECORDS_HEADER bytes: four float4 of position and detail, 1 or the coarser out of view one, then four of
// view direction and the cosine of the cone at full detail), then per patch (Patch, 64 bytes): its first vertex and first triangle
// in the displaced mesh, its levels as log2 (bits 0..4 its own, 5..9, 10..14, 15..19 its edges e0, e1, e2), its triangle
// of the mesh, and its corners' weights of that triangle's corners
ByteAddressBuffer records : register(t0, space3);
SamplerState linearWrap : register(s0);

#define VERTEX_STRIDE 32
#define PROBES 64
#define FADE_STEPS 2.0
#define RECORDS_HEADER 128u
#define OFF_VIEW_DETAIL 0.125   // 1 / ReliefOffViewPixels (pt_backend_scene.cpp)

struct Corner
{
    float3 position;
    float3 normal;
    float2 uv;
    float4 colour;   // with packedNormal
};

uint Hash(uint x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

uint HashPosition(float3 p)
{
    const uint3 b = asuint(p);
    return Hash(b.x ^ Hash(b.y ^ Hash(b.z)));
}

uint3 TriangleCorners(uint t)
{
    return arenaIndices.Load3((baseIndex + t * 3u) * 4u) + baseVertex;
}

// As gather.hlsl PackNormal and pt_shared.hlsli UnpackNormal have it
float3 UnpackNormal(uint p)
{
    if (p == 0x80008000u)
        return 0;
    const float2 e = float2(int(p << 16) >> 16, int(p) >> 16) / 32767.0;
    float3 n = float3(e, 1.0 - abs(e.x) - abs(e.y));
    if (n.z < 0.0)
        n.xy = (1.0 - abs(n.yx)) * select(n.xy >= 0.0, 1.0, -1.0);
    return normalize(n);
}

uint PackNormal(float3 n)
{
    if (dot(n, n) < 1e-8)
        return 0x80008000u;
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    float2 e = n.xy;
    if (n.z < 0.0)
        e = (1.0 - abs(n.yx)) * select(n.xy >= 0.0, 1.0, -1.0);
    const int2 q = int2(round(clamp(e, -1.0, 1.0) * 32767.0));
    return (uint(q.x) & 0xFFFFu) | (uint(q.y) << 16);
}

Corner LoadCorner(uint vertex)
{
    Corner c;
    const uint at = vertex * VERTEX_STRIDE;
    c.position = asfloat(arenaVertices.Load3(at));
    if (packedNormal != 0u)
    {
        const uint2 words = arenaVertices.Load2(at + 12u);
        c.normal = UnpackNormal(words.x);
        c.colour = float4(words.y & 0xFF, (words.y >> 8) & 0xFF, (words.y >> 16) & 0xFF, words.y >> 24);
    }
    else
    {
        c.normal = asfloat(arenaVertices.Load3(at + 12u));
        c.colour = 0.0;
    }
    c.uv = asfloat(arenaVertices.Load2(at + 24u));
    return c;
}

float2 HeightUv(float2 uv)
{
    return float2(dot(float4(uv, 0.0, 1.0), rowU), dot(float4(uv, 0.0, 1.0), rowV));
}

// The ends of a triangle's edge e: e0 v0-v1, e1 v1-v2, e2 v2-v0
void EdgeEnds(uint3 corners, uint e, out uint a, out uint b)
{
    a = e == 0u ? corners.x : e == 1u ? corners.y : corners.z;
    b = e == 0u ? corners.y : e == 1u ? corners.z : corners.x;
}

// ---- ClearCS: one thread per word of the tables and the flags

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void ClearCS(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.x + threadBase;
    const uint words = (edgeMask + 1u) + (cornerMask + 1u) + triangles;
    if (i < words)
        scratch.Store(i * 4u, 0u);
}

// ---- InsertCS: one thread per triangle edge

uint EdgeSlot(float3 a, float3 b)
{
    return HashPosition(a) + HashPosition(b);   // the same either way round
}

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void InsertCS(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.x + threadBase;
    if (i >= triangles * 3u)
        return;
    const uint t = i / 3u, e = i % 3u;
    uint a, b;
    EdgeEnds(TriangleCorners(t), e, a, b);
    const uint start = EdgeSlot(asfloat(arenaVertices.Load3(a * VERTEX_STRIDE)), asfloat(arenaVertices.Load3(b * VERTEX_STRIDE)));
    for (uint p = 0; p < PROBES; ++p)
    {
        uint previous;
        scratch.InterlockedCompareExchange(((start + p) & edgeMask) * 4u, 0u, i + 1u, previous);
        if (previous == 0u)
            return;
    }
}

// ---- ClassifyCS: one thread per triangle edge

bool SameCorner(Corner x, Corner y)
{
    return all(abs(x.normal - y.normal) < 1e-4) && all(abs(x.uv - y.uv) < 1e-6);
}

void PinCorner(float3 position)
{
    const uint key = HashPosition(position) | 1u;
    const uint start = key;
    for (uint i = 0; i < PROBES; ++i)
    {
        uint previous;
        scratch.InterlockedCompareExchange(cornerOffset + ((start + i) & cornerMask) * 4u, 0u, key, previous);
        if (previous == 0u || previous == key)
            return;
    }
}

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void ClassifyCS(uint3 id : SV_DispatchThreadID)
{
    const uint self = id.x + threadBase;
    if (self >= triangles * 3u)
        return;
    const uint t = self / 3u, e = self % 3u;
    uint a, b;
    EdgeEnds(TriangleCorners(t), e, a, b);
    const Corner ca = LoadCorner(a), cb = LoadCorner(b);
    const uint start = EdgeSlot(ca.position, cb.position);
    bool smooth = false;
    for (uint i = 0; i < PROBES && !smooth; ++i)
    {
        const uint stored = scratch.Load(((start + i) & edgeMask) * 4u);
        if (stored == 0u)
            break;
        const uint other = stored - 1u;
        if (other == self)
            continue;
        uint oa, ob;
        EdgeEnds(TriangleCorners(other / 3u), other % 3u, oa, ob);
        const Corner coa = LoadCorner(oa), cob = LoadCorner(ob);
        if (all(coa.position == ca.position) && all(cob.position == cb.position))
            smooth = SameCorner(coa, ca) && SameCorner(cob, cb);
        else if (all(coa.position == cb.position) && all(cob.position == ca.position))
            smooth = SameCorner(coa, cb) && SameCorner(cob, ca);
    }
    if (smooth)
        return;
    scratch.InterlockedOr(flagsOffset + t * 4u, 1u << e);
    PinCorner(ca.position);
    PinCorner(cb.position);
}

// ---- CornersCS: one thread per triangle

bool Pinned(float3 position)
{
    const uint key = HashPosition(position) | 1u;
    for (uint i = 0; i < PROBES; ++i)
    {
        const uint stored = scratch.Load(cornerOffset + ((key + i) & cornerMask) * 4u);
        if (stored == key)
            return true;
        if (stored == 0u)
            return false;
    }
    return false;
}

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void CornersCS(uint3 id : SV_DispatchThreadID)
{
    const uint t = id.x + threadBase;
    if (t >= triangles)
        return;
    const uint3 v = TriangleCorners(t);
    uint bits = scratch.Load(flagsOffset + t * 4u);
    bits |= Pinned(asfloat(arenaVertices.Load3(v.x * VERTEX_STRIDE))) ? 8u : 0u;
    bits |= Pinned(asfloat(arenaVertices.Load3(v.y * VERTEX_STRIDE))) ? 16u : 0u;
    bits |= Pinned(asfloat(arenaVertices.Load3(v.z * VERTEX_STRIDE))) ? 32u : 0u;
    scratch.Store(flagsOffset + t * 4u, bits);
}

// ---- DisplaceCS: one thread per output vertex and per output triangle

struct Patch
{
    uint   firstVertex, firstTriangle, levels, base;
    float3 w0, w1, w2;
};

Patch LoadPatch(uint p)
{
    const uint at = RECORDS_HEADER + p * 64u;
    const uint4 h = records.Load4(at);
    Patch r;
    r.firstVertex = h.x;
    r.firstTriangle = h.y;
    r.levels = h.z;
    r.base = h.w;
    r.w0 = asfloat(records.Load3(at + 16u));
    r.w1 = asfloat(records.Load3(at + 32u));
    r.w2 = asfloat(records.Load3(at + 48u));
    return r;
}

// The patch whose output holds item k: field 0 its vertices, 1 its triangles (both ascend with the patch)
uint FindPatch(uint k, uint field)
{
    uint lo = 0, hi = patches - 1u;
    while (lo < hi)
    {
        const uint mid = (lo + hi + 1u) >> 1;
        if (records.Load(RECORDS_HEADER + mid * 64u + field * 4u) <= k)
            lo = mid;
        else
            hi = mid - 1u;
    }
    return lo;
}

uint RowStart(uint a, uint level)
{
    return a * (level + 1u) - (a * (a - 1u)) / 2u;   // lattice points before row a (rows shrink by one)
}

// The row of lattice point q: the last a with RowStart(a) <= q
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

// Row a holds 2 (L - a) - 1 small triangles, a (2L - a) before it: the row of small triangle j
uint TriangleRow(uint j, uint level)
{
    const float l = float(level);
    uint a = uint(max(floor(l - sqrt(max(l * l - float(j), 0.0))), 0.0));
    a = min(a, level - 1u);
    while (a > 0u && a * (2u * level - a) > j)
        --a;
    while (a + 1u < level && (a + 1u) * (2u * level - a - 1u) <= j)
        ++a;
    return a;
}

bool Before(float3 x, float3 y)
{
    const uint3 a = asuint(x), b = asuint(y);
    return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z;
}

Corner Lerp(Corner p, Corner q, float s)
{
    Corner c;
    c.position = p.position + (q.position - p.position) * s;
    c.normal = p.normal + (q.normal - p.normal) * s;
    c.uv = p.uv + (q.uv - p.uv) * s;
    c.colour = p.colour + (q.colour - p.colour) * s;
    return c;
}

// A patch corner from its triangle's corners. On an edge of the triangle one weight is zero and adds nothing exactly, and
// the other two add the same either way round: a point two triangles share has the same position from both. precise
// keeps the sums as written.
Corner Weighted(Corner b0, Corner b1, Corner b2, float3 w)
{
    Corner c;
    precise float3 position = b0.position * w.x + b1.position * w.y + b2.position * w.z;
    precise float2 uv = b0.uv * w.x + b1.uv * w.y + b2.uv * w.z;
    c.position = position;
    c.uv = uv;
    c.normal = b0.normal * w.x + b1.normal * w.y + b2.normal * w.z;
    c.colour = b0.colour * w.x + b1.colour * w.y + b2.colour * w.z;
    return c;
}

// A patch corner on a seam of its triangle, or on a corner of it that stands on one, fades as such a corner does
bool PatchPinned(float3 w, uint bits)
{
    return (w.x == 1.0 && (bits & 8u) != 0u) || (w.y == 1.0 && (bits & 16u) != 0u) || (w.z == 1.0 && (bits & 32u) != 0u) ||
           (w.z == 0.0 && (bits & 1u) != 0u) || (w.x == 0.0 && (bits & 2u) != 0u) || (w.y == 0.0 && (bits & 4u) != 0u);
}

// A patch edge along a seam of its triangle: e0 v0-v1 has w.z zero at both ends, e1 v1-v2 w.x, e2 v2-v0 w.y
bool PatchSeam(float3 a, float3 b, uint bits)
{
    return (a.z == 0.0 && b.z == 0.0 && (bits & 1u) != 0u) || (a.x == 0.0 && b.x == 0.0 && (bits & 2u) != 0u) ||
           (a.y == 0.0 && b.y == 0.0 && (bits & 4u) != 0u);
}

// The mip whose texels match the steps at this distance from the camera asking the most detail, out of view (an instance
// the game did not draw, outside the view's cone) as coarse as the steps there: a function of the position alone
float HeightLod(float3 p)
{
    float best = 3.0e38;
    for (uint i = 0; i < cameraCount; ++i)
    {
        const float4 c = asfloat(records.Load4(i * 16u));
        const float4 view = asfloat(records.Load4(64u + i * 16u));
        const float d = length(p - c.xyz);
        const bool outside = d > 0.0 && dot(p - c.xyz, view.xyz) < view.w * d;
        best = min(best, d / (outside ? min(c.w, OFF_VIEW_DETAIL) : c.w));
    }
    return log2(max(best * lodScale, 1.0));
}

// Moved along its normal by the height map, faded towards the surface by fade
Corner Displaced(Corner c, float fade)
{
    const float lengthSq = dot(c.normal, c.normal);
    const float3 n = lengthSq > 1e-12 ? c.normal * rsqrt(lengthSq) : 0.0;
    // The game's shaders read the green channel (texld r0.w, s10.y)
    const float h = saturate(textures[NonUniformResourceIndex(heightTexture)].SampleLevel(linearWrap, HeightUv(c.uv),
        HeightLod(c.position)).g);
    c.position += n * ((h * scale - bias) * fade);
    return c;
}

// Point m of an edge in steps of its own level le, displaced: the same from both triangles that share it, whichever
// end each starts from
Corner EdgeVertex(Corner p, Corner q, bool pinP, bool pinQ, bool seam, uint m, uint le)
{
    if (Before(q.position, p.position))
    {
        const Corner swap = p;
        p = q;
        q = swap;
        const bool pin = pinP;
        pinP = pinQ;
        pinQ = pin;
        m = le - m;
    }
    Corner c = p;
    if (m == le)
        c = q;
    else if (m != 0u)
        c = Lerp(p, q, float(m) / float(le));
    // Down to the surface along a seam and towards a corner on one, over FADE_STEPS of the edge's steps
    float fade = seam ? 0.0 : 1.0;
    if (pinP)
        fade = min(fade, saturate(float(m) / FADE_STEPS));
    if (pinQ)
        fade = min(fade, saturate(float(le - m) / FADE_STEPS));
    return Displaced(c, fade);
}

// Point n of L along a triangle's edge from p to q: the edge's own point, or on the line between the two it lies between
Corner OnEdge(Corner p, Corner q, bool pinP, bool pinQ, bool seam, uint n, uint level, uint edgeLevel)
{
    const uint le = 1u << min(edgeLevel, firstbithigh(level));
    const uint ratio = level / le;
    const uint m = n / ratio, rest = n % ratio;
    const Corner x = EdgeVertex(p, q, pinP, pinQ, seam, m, le);
    if (rest == 0u)
        return x;
    return Lerp(x, EdgeVertex(p, q, pinP, pinQ, seam, m + 1u, le), float(rest) / float(ratio));
}

void DisplaceVertex(uint k)
{
    const Patch r = LoadPatch(FindPatch(k, 0u));
    const uint level = 1u << (r.levels & 31u);
    const uint q = k - r.firstVertex;
    const uint a = VertexRow(q, level);
    const uint b = q - RowStart(a, level);
    // Lattice counts: towards v1 (a), towards v2 (b), and what is left of v0
    const uint c0 = level - a - b, c1 = a, c2 = b;

    const uint3 v = TriangleCorners(r.base);
    const Corner b0 = LoadCorner(v.x), b1 = LoadCorner(v.y), b2 = LoadCorner(v.z);
    const Corner v0 = Weighted(b0, b1, b2, r.w0), v1 = Weighted(b0, b1, b2, r.w1), v2 = Weighted(b0, b1, b2, r.w2);
    const uint bits = scratch.Load(flagsOffset + r.base * 4u);
    const bool pin0 = PatchPinned(r.w0, bits), pin1 = PatchPinned(r.w1, bits), pin2 = PatchPinned(r.w2, bits);
    const bool seam0 = PatchSeam(r.w0, r.w1, bits), seam1 = PatchSeam(r.w1, r.w2, bits), seam2 = PatchSeam(r.w2, r.w0, bits);
    Corner c;
    if (c2 == 0u)
        c = OnEdge(v0, v1, pin0, pin1, seam0, c1, level, (r.levels >> 5) & 31u);    // e0 v0-v1
    else if (c0 == 0u)
        c = OnEdge(v1, v2, pin1, pin2, seam1, c2, level, (r.levels >> 10) & 31u);   // e1 v1-v2
    else if (c1 == 0u)
        c = OnEdge(v2, v0, pin2, pin0, seam2, c0, level, (r.levels >> 15) & 31u);   // e2 v2-v0
    else
    {
        // Inside: only this patch has the point; it fades over FADE_STEPS of its own steps
        const float w1 = float(c1) / float(level), w2 = float(c2) / float(level), w0 = 1.0 - w1 - w2;
        Corner inner;
        inner.position = v0.position * w0 + v1.position * w1 + v2.position * w2;
        inner.normal = v0.normal * w0 + v1.normal * w1 + v2.normal * w2;
        inner.uv = v0.uv * w0 + v1.uv * w1 + v2.uv * w2;
        inner.colour = v0.colour * w0 + v1.colour * w1 + v2.colour * w2;
        float fade = 1.0;
        if (seam0) fade = min(fade, saturate(float(c2) / FADE_STEPS));
        if (seam1) fade = min(fade, saturate(float(c0) / FADE_STEPS));
        if (seam2) fade = min(fade, saturate(float(c1) / FADE_STEPS));
        if (pin0) fade = min(fade, saturate(float(level - c0) / FADE_STEPS));
        if (pin1) fade = min(fade, saturate(float(level - c1) / FADE_STEPS));
        if (pin2) fade = min(fade, saturate(float(level - c2) / FADE_STEPS));
        c = Displaced(inner, fade);
    }

    const uint at = (outVertex + k) * VERTEX_STRIDE;
    arenaVertices.Store3(at, asuint(c.position));
    if (packedNormal != 0u)
    {
        const uint4 b8 = uint4(round(clamp(c.colour, 0.0, 255.0)));
        const float lengthSq = dot(c.normal, c.normal);
        const float3 n = lengthSq > 1e-12 ? c.normal * rsqrt(lengthSq) : 0.0;
        arenaVertices.Store3(at + 12u, uint3(PackNormal(n), b8.r | (b8.g << 8) | (b8.b << 16) | (b8.a << 24), 0u));
    }
    else
        arenaVertices.Store3(at + 12u, asuint(c.normal));
    arenaVertices.Store2(at + 24u, asuint(c.uv));
}

void DisplaceTriangle(uint k)
{
    const Patch r = LoadPatch(FindPatch(k, 1u));
    const uint level = 1u << (r.levels & 31u);
    const uint j = k - r.firstTriangle;
    // Up triangles (a, u) (a+1, u) (a, u+1), down ones (a+1, u) (a+1, u+1) (a, u+1)
    const uint a = TriangleRow(j, level);
    const uint inRow = j - a * (2u * level - a);
    const uint u = inRow / 2u;
    uint3 tri;
    if ((inRow & 1u) == 0u)
        tri = uint3(RowStart(a, level) + u, RowStart(a + 1u, level) + u, RowStart(a, level) + u + 1u);
    else
        tri = uint3(RowStart(a + 1u, level) + u, RowStart(a + 1u, level) + u + 1u, RowStart(a, level) + u + 1u);
    arenaIndices.Store3((outIndex + k * 3u) * 4u, tri + r.firstVertex);
}

[RootSignature(RS)]
[numthreads(64, 1, 1)]
void DisplaceCS(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.x + threadBase;
    if (i < totalVertices)
        DisplaceVertex(i);
    if (i < totalTriangles)
        DisplaceTriangle(i);
}

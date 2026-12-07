#include "stdafx.h"
#include "pt_backend_internal.hpp"
#include "pt_timing.hpp"

#include <list>
#include <condition_variable>
#include <deque>
#include <map>
#include <set>
#include <mutex>
#include <thread>
#include <unordered_set>

// Scene side of the backend: geometry gather into the unified vertex/index arenas, BLAS cache, persistent static
// instances, the per-frame TLAS, texture copies and light records.
//
// Arena layout (vertex and index alike): [static region | dynamic region per frame slot]. Static geometry is
// gathered once per (geometryKey, revision) and lives until the level changes; dynamic draws are gathered when they
// are issued, into the slot of the frame that will trace them.

namespace
{
    using namespace pt;
    using namespace pt::bk;

    constexpr uint32_t VertexStride     = 32;
    constexpr uint32_t StaticVertices   = 1536 * 1024;   // 48 MB
    constexpr uint32_t DynamicVertices  = 512 * 1024;    // per slot: about 4x the busiest level's frames (92K on 06_Hokkaido)
    constexpr uint32_t StaticIndices    = 6 * 1024 * 1024;
    constexpr uint32_t DynamicIndices   = 2 * 1024 * 1024;   // per slot: about 4x the busiest level's frames (542K on 06_Hokkaido)
    constexpr uint32_t MaxDrawVertices  = 1 << 20;
    constexpr uint32_t MaxDrawTriangles = 1 << 20;
    constexpr uint64_t BlasChunkSize    = 32ull << 20;
    constexpr size_t   MaxBlasChunks    = 16;
    constexpr uint64_t DynamicBlasSize  = 32ull << 20;   // per slot to begin with; ReserveDynamicBlas grows it to the frame's need
    constexpr uint64_t ScratchSize      = 32ull << 20;   // BLAS build scratch to begin with; GrowScratch makes it more
    constexpr uint32_t MaxStatics       = MaxInstances - MaxDynamic;
    constexpr uint32_t MaxTextureCopies = 512;           // per frame, the rest wait a frame

    struct GeoKey
    {
        uint64_t key;
        uint32_t revision;
        bool operator==(const GeoKey&) const = default;
    };

    struct GeoKeyHash
    {
        size_t operator()(const GeoKey& k) const
        {
            return std::hash<uint64_t>()(k.key ^ (static_cast<uint64_t>(k.revision) * 0x9E3779B97F4A7C15ull));
        }
    };

    struct Geometry
    {
        uint32_t vertexBase = 0, vertexCount = 0, indexBase = 0, indexCount = 0;
        D3D12_GPU_VIRTUAL_ADDRESS blas = 0;   // 0: the gather failed, never traced
    };

    struct Instance
    {
        uint64_t               instanceKey = 0;
        uint64_t               lastSeenFrame = 0;   // the game drew it; 0 when only surveyed
        uint64_t               surveyFrame = 0;     // the last survey of the level had it
        uint64_t               materialHash = 0;
        std::string            materialName;
        Float3                 worldAnchor{};
        bool                   inWorldSpace = false;
        Geometry               geometry;
        Float4x4               localToWorld{};
        Float4x4               prevLocalToWorld{};
        IDirect3DBaseTexture9* albedo = nullptr;
        IDirect3DBaseTexture9* normalMap = nullptr;
        IDirect3DBaseTexture9* specularMap = nullptr;
        IDirect3DBaseTexture9* emissiveMap = nullptr;
        IDirect3DBaseTexture9* heightMap = nullptr;
        float                  heightScale = 0.0f;
        Float4                 parallax{};       // the game's parallax constants (DrawPacket::parallax)
        Float4                 tint{};
        Float4                 uvRowU{ 1, 0, 0, 0 };
        Float4                 uvRowV{ 0, 1, 0, 0 };
        Float4                 normalUvRowU{ 1, 0, 0, 0 };
        Float4                 normalUvRowV{ 0, 1, 0, 0 };
        bool                   normalUvFromPosition = false;   // DrawPacket::normalUvFromPosition
        uint8_t                environmentPasses = 0;          // DrawPacket::environmentPasses
        Float3                 emissive{};
        float                  emissiveMaskScale = 0;
        bool                   unlit = false;    // drawn with the game's unlit shader: texture * unlitColour is its light
        Float3                 unlitColour{};
        // The actor that places it (DrawPacket::actor), its pose and this mesh's transform when the game last drew it:
        // while the game does not draw it, it moves with the actor (FollowActors)
        const void*            actor = nullptr;
        Float4x4               actorPose{};
        Float4x4               placedLocalToWorld{};
        float                  specularStrength = 0, specularExponent = 1;
        Float3                 specularColor{ 1, 1, 1 };
        Float4                 envFresnel{ 0, 1, 0, 0 };
        float                  specularMaskScale = 0, specularExponentScale = 0;
        float                  envReflectivity = 0;
        float                  wetness = 0;
        uint32_t               specularChannel = 2;
        uint32_t               materialType = 0;
        uint32_t               receiverMask = WorldReceiver;
        bool                   masked = false;
        bool                   translucent = false;
        bool                   decal = false;
        bool                   mirror = false;
        bool                   sky = false;      // the sky zone: only rays that leave the world see it
        bool                   skyDome = false;  // its dome: the physical sky replaces it (pt_capture.cpp SkyDome)
        bool                   skyGlow = false;  // of its dome, a painted moon glow (pt_capture.cpp SkyGlow)
        bool                   skyFog = false;   // the game fogs it (SkyCamera::fog)
        bool                   facade = false;   // a building's outside wall, rooms behind its window panes (IsFacade)
        bool                   vertexColour = false;   // glass gathered with its vertex colour (RecordGather)
        float                  alphaRef = 0.5f;
        uint64_t               layerGroup = 0;   // glass layered over the same surface (LinkGlassLayers)
        uint32_t               layerOrder = 0;
        GlassLighting          glassLighting = GlassLighting::Unknown;
        Float3                 glassAmbient{};
        GlassVertexLights      glassLights{};
    };

    struct DynamicEntry
    {
        uint32_t drawIndex;
        Geometry geometry;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO prebuild{};   // ReserveDynamicBlas
    };

    struct Counts
    {
        uint32_t vertices = 0, triangles = 0, firstVertex = 0;
    };

    struct PendingBuild
    {
        D3D12_RAYTRACING_GEOMETRY_DESC geometry;
        bool                           dynamic;
        D3D12_GPU_VIRTUAL_ADDRESS      dest;
        uint64_t                       scratchSize;
    };

    // Root constants of gather.hlsl
    struct GatherConstants
    {
        uint32_t posOffset, posStride, posType, posLimit;
        uint32_t nrmOffset, nrmStride, nrmType, nrmLimit;
        uint32_t uvOffset, uvStride, uvType, uvLimit;
        uint32_t indexMode, indexLimit, primitive, primCount;
        uint32_t startIndex, firstVertex, minIndex, numVertices;
        uint32_t outVertexBase, outIndexBase, skinRowCount, surfaceOffsetBits;
        uint32_t boneIndexOffset, boneIndexStride, boneIndexType, boneIndexLimit;
        uint32_t weightOffset, weightStride, weightType, weightLimit;
    };
    static_assert(sizeof(GatherConstants) == 32 * 4);

    struct Source
    {
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        uint32_t offset = 0, stride = 0, type = D3DDECLTYPE_UNUSED, limit = 0;
    };

    struct Logged
    {
        bool arena, blas, dynamics, lights, scratch, unwrappedBuffer, copiedBuffer, lostBuffer, cookies;
        size_t unmatchedReceiverLights;
    } logged{};

    Buffer vertexArena, indexArena;
    uint32_t staticVertexUsed = 0, staticIndexUsed = 0;
    uint32_t dynamicVertexUsed = 0, dynamicIndexUsed = 0;
    uint64_t dynamicFrame = UINT64_MAX;
    constexpr uint32_t PalettePageRows = 4096; // one 64 KiB upload page
    std::vector<Buffer> palettePages[FramesInFlight];
    uint32_t paletteCursor = 0;
    std::vector<DynamicEntry> dynamics;

    std::vector<Buffer> blasChunks;
    uint64_t blasChunkUsed = 0;
    Buffer dynamicBlas[FramesInFlight];
    uint64_t dynamicBlasUsed = 0;
    Buffer scratch;
    Buffer tlas, tlasScratch;
    Buffer instanceDescs[FramesInFlight], records[FramesInFlight], lightBuffers[FramesInFlight];
    constexpr uint32_t GridSide = 12;
    constexpr uint32_t GridCells = GridSide * GridSide * GridSide;
    constexpr uint32_t MaxGridLightEntries = 393216;
    constexpr uint32_t MaxGridWords = GridCells * 2 + MaxGridLightEntries;
    // After the grid, in the same buffer (pt_shared.hlsli RECEIVER_*): per receiver id its first entry's word and
    // entry count, then the entries: light index, diffuse colour and bias, specular colour and bias, falloff plane
    constexpr uint32_t ReceiverBase = MaxGridWords;
    constexpr uint32_t ReceiverEntryWords = 13;
    constexpr uint32_t MaxReceiverEntries = 16384;
    constexpr uint32_t ReceiverWords = 2 * Raster::MaxReceivers + ReceiverEntryWords * MaxReceiverEntries;
    constexpr uint32_t UnknownReceiver = 0xFFFFFFFF;   // entry count of a receiver left to the grid
    // The game binds a light of this colour or less where an object has no light in a slot
    constexpr float UnlitColour = 0.01f;
    static_assert(ReceiverBase == 396672, "RECEIVER_BASE in pt_shared.hlsli");
    Buffer lightGrids[FramesInFlight];
    std::array<std::vector<uint32_t>, GridCells> cellLights;

    std::unordered_map<GeoKey, Geometry, GeoKeyHash> geometries;
    std::list<Instance> worldInstances;
    std::unordered_map<uint64_t, std::list<Instance>::iterator> worldByKey;
    std::unordered_set<uint64_t> skyKeys;   // the sky zone's draws: kept out of the world when the survey draws them too
    uint32_t lastSurvey = 0;           // Frame::survey of the latest survey seen
    uint64_t lastSurveyFrame = 0;      // and its frame
    std::vector<PendingBuild> pending;
    std::vector<Instance> frameInstances;
    std::vector<const Instance*> submittedInstances;
    uint32_t buildsSinceClear = 0;
    std::string roomNames;             // the rooms' materials last logged

    struct PrevPose
    {
        D3D12_GPU_VIRTUAL_ADDRESS blas = 0;
        uint64_t                  materialHash = 0;
        uint32_t                  vertexCount = 0;
        Float3                    anchor{};
        Float4x4                  localToWorld{};
        bool                      dynamic = false;
        bool                      matched = false;
    };
    std::vector<PrevPose> prevFramePoses;
    std::vector<PrevPose> curFramePoses;

    Float4x4 FindPrevTransform(const Instance& inst, bool isDynamic)
    {
        if (inst.inWorldSpace)
            return inst.localToWorld;
        constexpr float maxDistSq = 220.0f * 220.0f;
        float bestDistSq = maxDistSq;
        PrevPose* best = nullptr;
        for (auto& p : prevFramePoses)
        {
            if (p.matched || p.dynamic != isDynamic)
                continue;
            if (!isDynamic && p.blas != inst.geometry.blas)
                continue;
            if (isDynamic && (p.materialHash != inst.materialHash || p.vertexCount != inst.geometry.vertexCount))
                continue;
            const float dx = p.anchor.x - inst.worldAnchor.x;
            const float dy = p.anchor.y - inst.worldAnchor.y;
            const float dz = p.anchor.z - inst.worldAnchor.z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < bestDistSq)
            {
                bestDistSq = d2;
                best = &p;
            }
        }
        if (best)
        {
            best->matched = true;
            return best->localToWorld;
        }
        return inst.localToWorld;
    }

    uint64_t Align(uint64_t value, uint64_t alignment)
    {
        return (value + alignment - 1) & ~(alignment - 1);
    }

    bool Traced(const DrawPacket& draw)
    {
        return draw.blend == Blend::Opaque || draw.blend == Blend::Masked || draw.blend == Blend::Translucent ||
               draw.blend == Blend::Decal;
    }

    bool CountDraw(const DrawPacket& draw, Counts& c)
    {
        const auto& position = draw.position;
        if (draw.primitiveCount == 0 || draw.primitiveCount > MaxDrawTriangles || position.type == D3DDECLTYPE_UNUSED ||
            position.stream >= MaxStreams || !draw.streams[position.stream].buffer || draw.streams[position.stream].stride == 0)
            return false;

        c.triangles = draw.primitiveCount;
        switch (draw.primitive)
        {
        case D3DPT_TRIANGLELIST:  c.vertices = draw.primitiveCount * 3; break;
        case D3DPT_TRIANGLESTRIP:
        case D3DPT_TRIANGLEFAN:   c.vertices = draw.primitiveCount + 2; break;
        default:                  return false;
        }

        if (draw.indexBuffer)
        {
            c.vertices = draw.numVertices;
            c.firstVertex = static_cast<uint32_t>(draw.baseVertex + static_cast<int32_t>(draw.minIndex));
        }
        else
        {
            c.firstVertex = draw.startIndex;
        }
        return c.vertices > 0 && c.vertices <= MaxDrawVertices;
    }

    struct BufferData
    {
        IDirect3DResource9*       resource = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        uint32_t                  size = 0;    // from va
        uint32_t                  base = 0;    // the byte of the game's buffer at va
        bool                      rewritten = false;   // a dynamic buffer: its copy serves only the draw it was made for
    };
    // Bytes of a game buffer one draw reads; length 0: all of it
    struct BufferRange
    {
        uint32_t begin = 0, length = 0;
    };
    std::vector<BufferData> uploads;   // the frame slot's copies of the game's buffers

    void LogFirstBuffer(IDirect3DResource9* resource, bool unwrapped, uint64_t size)
    {
        bool& done = unwrapped ? logged.unwrappedBuffer : logged.copiedBuffer;
        if (done || resource->GetType() != D3DRTYPE_VERTEXBUFFER)
            return;
        done = true;
        const char* path = unwrapped ? "unwrapped" : "copied through D3D9 Lock";
        D3DVERTEXBUFFER_DESC desc{};
        static_cast<IDirect3DVertexBuffer9*>(resource)->GetDesc(&desc);
        spdlog::info("PathTracing: first vertex buffer {}, D3D9 size {} usage {:#x} pool {}, D3D12 size {}",
            path, desc.Size, desc.Usage, static_cast<int>(desc.Pool), size);
    }

    // Copies of the game's buffers for the frame slot's submissions: pages of one upload ring per slot, rewound when
    // the slot comes round again (a committed resource per copy cost more than the rest of the frame)
    constexpr uint64_t UploadPageBytes = 4ull << 20;
    std::vector<Buffer> uploadPages[FramesInFlight];
    size_t uploadPage = 0;
    uint64_t uploadUsed = 0;

    uint8_t* UploadSpace(uint64_t size, D3D12_GPU_VIRTUAL_ADDRESS& va)
    {
        size = (size + 255) & ~255ull;
        auto& pages = uploadPages[Slot()];
        while (uploadPage < pages.size() && uploadUsed + size > pages[uploadPage].size)
        {
            ++uploadPage;
            uploadUsed = 0;
        }
        if (uploadPage == pages.size())
        {
            Buffer page;
            if (!CreateBuffer(page, std::max(size, UploadPageBytes), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE,
                    "D3D9 geometry uploads"))
                return nullptr;
            pages.push_back(page);
        }
        const Buffer& page = pages[uploadPage];
        va = page.Va() + uploadUsed;
        uint8_t* space = page.mapped + uploadUsed;
        uploadUsed += size;
        return space;
    }

    // D3D9On12 can refuse to unwrap both managed and default-pool geometry. Lock snapshots before the next discard: a
    // dynamic buffer only the part `range` covers, which is all one draw reads of it, a managed one whole for every draw
    bool UploadLocked(IDirect3DResource9* resource, const BufferRange& range, BufferData& out)
    {
        const Timing::Span span(Timing::Cpu_Copy);
        UINT size = 0;
        DWORD usage = 0;
        D3DPOOL pool = D3DPOOL_DEFAULT;
        const bool vertices = resource->GetType() == D3DRTYPE_VERTEXBUFFER;
        if (vertices)
        {
            D3DVERTEXBUFFER_DESC desc{};
            if (FAILED(static_cast<IDirect3DVertexBuffer9*>(resource)->GetDesc(&desc)))
                return false;
            size = desc.Size; usage = desc.Usage; pool = desc.Pool;
        }
        else if (resource->GetType() == D3DRTYPE_INDEXBUFFER)
        {
            D3DINDEXBUFFER_DESC desc{};
            if (FAILED(static_cast<IDirect3DIndexBuffer9*>(resource)->GetDesc(&desc)))
                return false;
            size = desc.Size; usage = desc.Usage; pool = desc.Pool;
        }
        if (size == 0 || (pool == D3DPOOL_DEFAULT && (usage & D3DUSAGE_WRITEONLY)))
            return false;

        const bool rewritten = (usage & D3DUSAGE_DYNAMIC) != 0;
        uint32_t begin = 0, length = size;
        if (rewritten && range.length > 0)
        {
            begin = std::min(range.begin & ~3u, size);
            length = std::min(range.begin + range.length - begin, size - begin);
        }
        if (length == 0)
            return false;

        // The game has written what the draw reads: no need to wait for the GPU to finish with the buffer
        const DWORD flags = D3DLOCK_READONLY | (rewritten ? D3DLOCK_NOOVERWRITE : 0);
        void* data = nullptr;
        const HRESULT hr = vertices ? static_cast<IDirect3DVertexBuffer9*>(resource)->Lock(begin, length, &data, flags)
                                    : static_cast<IDirect3DIndexBuffer9*>(resource)->Lock(begin, length, &data, flags);
        if (FAILED(hr) || !data)
            return false;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        uint8_t* copy = UploadSpace(length, va);
        if (copy)
            memcpy(copy, data, length);
        if (vertices)
            static_cast<IDirect3DVertexBuffer9*>(resource)->Unlock();
        else
            static_cast<IDirect3DIndexBuffer9*>(resource)->Unlock();
        if (!copy)
            return false;

        out = { resource, va, length, begin, rewritten };
        return true;
    }

    bool GetBuffer(List* list, Unwrapper& unwrapper, IDirect3DResource9* resource, const BufferRange& range, BufferData& out)
    {
        for (const auto& u : uploads)
        {
            const bool covers = !u.rewritten || (range.length > 0 ? range.begin >= u.base && range.begin + range.length <= u.base + u.size
                                                                  : u.base == 0);
            if (u.resource == resource && covers)
            {
                out = u;
                return true;
            }
        }

        ID3D12Resource* r = nullptr;
        {
            const Timing::Span span(Timing::Cpu_Unwrap);
            r = unwrapper.Get(list, resource, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        }
        if (r)
        {
            out = { resource, r->GetGPUVirtualAddress(), static_cast<uint32_t>(std::min<uint64_t>(r->GetDesc().Width, UINT32_MAX)) };
            LogFirstBuffer(resource, true, out.size);
            return true;
        }
        if (!UploadLocked(resource, range, out))
        {
            if (!logged.lostBuffer)
                spdlog::warn("PathTracing: a buffer of type {} can be neither unwrapped nor read, its draws are not traced",
                    static_cast<int>(resource->GetType()));
            logged.lostBuffer = true;
            return false;
        }
        LogFirstBuffer(resource, false, out.size);
        uploads.push_back(out);
        return true;
    }

    bool Attribute(List* list, Unwrapper& unwrapper, const DrawPacket& draw, const Counts& counts, const pt::Attribute& attribute,
        Source& out)
    {
        out = {};
        if (attribute.type == D3DDECLTYPE_UNUSED || attribute.stream >= MaxStreams)
            return false;
        const Stream& stream = draw.streams[attribute.stream];
        BufferData data;
        const BufferRange range{ stream.offset + counts.firstVertex * stream.stride, counts.vertices * stream.stride };
        if (!stream.buffer || stream.stride == 0 || !GetBuffer(list, unwrapper, stream.buffer, range, data))
            return false;

        out.va = data.va;
        // A partial copy starts at data.base: the gather's offset + vertex * stride wraps round to the copy's byte
        out.offset = stream.offset + attribute.offset - data.base;
        out.stride = stream.stride;
        out.type = attribute.type;
        out.limit = data.size;
        return true;
    }

    D3D12_GPU_VIRTUAL_ADDRESS UploadPalette(const SkinPalette& palette)
    {
        const auto count = static_cast<uint32_t>(palette.size());
        if (!count || count > MaxPaletteRows)
            return 0;
        uint32_t offset = paletteCursor % PalettePageRows;
        if (offset + count > PalettePageRows)
        {
            paletteCursor += PalettePageRows - offset;
            offset = 0;
        }
        if (paletteCursor >= MaxDynamic * (MaxPaletteRows + 1u) + PalettePageRows)
            return 0;
        auto& pages = palettePages[Slot()];
        if (paletteCursor / PalettePageRows == pages.size())
        {
            Buffer page;
            if (!CreateBuffer(page, PalettePageRows * sizeof(Float4), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "bone palettes"))
                return 0;
            pages.push_back(page);
        }
        auto& page = pages[paletteCursor / PalettePageRows];
        const size_t bytes = offset * sizeof(Float4);
        memcpy(page.mapped + bytes, palette.data(), count * sizeof(Float4));
        paletteCursor += count;
        return page.Va() + bytes;
    }

    bool RecordGather(List* list, Unwrapper& unwrapper, const DrawPacket& draw, const Counts& counts, const Geometry& g)
    {
        Source pos, nrm, uv;
        if (!Attribute(list, unwrapper, draw, counts, draw.position, pos))
            return false;
        if (!Attribute(list, unwrapper, draw, counts, draw.normal, nrm))
            nrm = { pos.va, 0, 0, D3DDECLTYPE_UNUSED, 0 };
        if (!Attribute(list, unwrapper, draw, counts, draw.texcoord, uv))
            uv = { pos.va, 0, 0, D3DDECLTYPE_UNUSED, 0 };

        GatherConstants c{};
        Source bones = pos, weights = pos;
        D3D12_GPU_VIRTUAL_ADDRESS palette = pos.va;
        if (draw.palette)
        {
            if (!Attribute(list, unwrapper, draw, counts, draw.blendIndices, bones) || !Attribute(list, unwrapper, draw, counts, draw.blendWeights, weights))
                return false;
            palette = UploadPalette(*draw.palette);
            if (!palette)
                return false;
            c.skinRowCount = static_cast<uint32_t>(draw.palette->size());
            c.boneIndexOffset = bones.offset; c.boneIndexStride = bones.stride; c.boneIndexType = bones.type; c.boneIndexLimit = bones.limit;
            c.weightOffset = weights.offset; c.weightStride = weights.stride; c.weightType = weights.type; c.weightLimit = weights.limit;
        }
        D3D12_GPU_VIRTUAL_ADDRESS indexVa = pos.va;
        uint32_t startIndex = draw.startIndex;
        if (draw.indexBuffer)
        {
            c.indexMode = draw.indexFormat == D3DFMT_INDEX32 ? 4 : 2;
            const uint32_t indices = draw.primitive == D3DPT_TRIANGLELIST ? counts.triangles * 3 : counts.triangles + 2;
            BufferData ib;
            if (!GetBuffer(list, unwrapper, draw.indexBuffer, { draw.startIndex * c.indexMode, indices * c.indexMode }, ib))
                return false;
            indexVa = ib.va;
            c.indexLimit = ib.size;
            startIndex -= ib.base / c.indexMode;   // a partial copy starts at ib.base
        }

        c.posOffset = pos.offset; c.posStride = pos.stride; c.posType = pos.type; c.posLimit = pos.limit;
        c.nrmOffset = nrm.offset; c.nrmStride = nrm.stride; c.nrmType = nrm.type; c.nrmLimit = nrm.limit;
        // The sky zone's draws carry their vertex colour in the normal slot (pt_capture.cpp CaptureSkyDraw)
        if (draw.sky)
            c.nrmType |= 0x100u;
        // Glass that the game colours per vertex: the colour comes in the bone index slot, which unskinned draws leave free,
        // and is stored with the normal packed (gather.hlsl NRM_WITH_COLOUR)
        else if (draw.color.type != D3DDECLTYPE_UNUSED && !draw.palette)
        {
            Source colour;
            if (Attribute(list, unwrapper, draw, counts, draw.color, colour))
            {
                bones = colour;
                c.boneIndexOffset = colour.offset; c.boneIndexStride = colour.stride; c.boneIndexType = colour.type; c.boneIndexLimit = colour.limit;
            }
            else
                c.boneIndexType = D3DDECLTYPE_UNUSED;
            c.nrmType |= 0x200u;
        }
        c.uvOffset  = uv.offset;  c.uvStride  = uv.stride;  c.uvType  = uv.type;  c.uvLimit  = uv.limit;
        c.primitive = static_cast<uint32_t>(draw.primitive);
        c.primCount = counts.triangles;
        c.startIndex = startIndex;
        c.firstVertex = counts.firstVertex;
        c.minIndex = draw.minIndex;
        c.numVertices = counts.vertices;
        c.outVertexBase = g.vertexBase;
        c.outIndexBase = g.indexBase;
        std::memcpy(&c.surfaceOffsetBits, &draw.surfaceOffset, sizeof(float));

        Transition(list, vertexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        Transition(list, indexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        list->SetComputeRootSignature(GatherRootSignature());
        list->SetPipelineState(GatherPipeline());
        list->SetComputeRoot32BitConstants(0, sizeof(c) / 4, &c, 0);
        list->SetComputeRootShaderResourceView(1, pos.va);
        list->SetComputeRootShaderResourceView(2, nrm.va);
        list->SetComputeRootShaderResourceView(3, uv.va);
        list->SetComputeRootShaderResourceView(4, indexVa);
        list->SetComputeRootUnorderedAccessView(5, vertexArena.Va());
        list->SetComputeRootUnorderedAccessView(6, indexArena.Va());
        list->SetComputeRootShaderResourceView(7, bones.va);
        list->SetComputeRootShaderResourceView(8, weights.va);
        list->SetComputeRootShaderResourceView(9, palette);
        list->Dispatch((std::max(counts.vertices, counts.triangles) + 63) / 64, 1, 1);
        return true;
    }

    D3D12_RAYTRACING_GEOMETRY_DESC TriangleDesc(const Geometry& g)
    {
        D3D12_RAYTRACING_GEOMETRY_DESC desc{};
        desc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
        desc.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;   // opacity comes from the instance flags
        desc.Triangles.VertexBuffer.StartAddress = vertexArena.Va() + static_cast<uint64_t>(g.vertexBase) * VertexStride;
        desc.Triangles.VertexBuffer.StrideInBytes = VertexStride;
        desc.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;
        desc.Triangles.VertexCount = g.vertexCount;
        desc.Triangles.IndexBuffer = indexArena.Va() + static_cast<uint64_t>(g.indexBase) * 4;
        desc.Triangles.IndexFormat = DXGI_FORMAT_R32_UINT;
        desc.Triangles.IndexCount = g.indexCount;
        return desc;
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS BlasInputs(const D3D12_RAYTRACING_GEOMETRY_DESC* geometry, bool dynamic)
    {
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs{};
        inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
        inputs.Flags = dynamic ? D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_BUILD
                               : D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        inputs.NumDescs = 1;
        inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        inputs.pGeometryDescs = geometry;
        return inputs;
    }

    D3D12_GPU_VIRTUAL_ADDRESS AllocateStaticBlas(uint64_t size)
    {
        if (blasChunks.empty() || blasChunkUsed + size > blasChunks.back().size)
        {
            if (blasChunks.size() >= MaxBlasChunks)
                return 0;
            Buffer chunk;
            if (!CreateBuffer(chunk, std::max(BlasChunkSize, size), D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                    "BLAS", D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE))
                return 0;
            blasChunks.push_back(chunk);
            blasChunkUsed = 0;
        }
        const D3D12_GPU_VIRTUAL_ADDRESS va = blasChunks.back().Va() + blasChunkUsed;
        blasChunkUsed += size;
        return va;
    }

    // A finely refined mesh needs more build scratch than the rest: the buffer is replaced by one that holds it. Builds
    // still queued read the new one (FlushBuilds), those already recorded the old one, released once they ran.
    bool GrowScratch(uint64_t need)
    {
        const uint64_t size = Align(need + need / 4, 1ull << 20);
        Release(scratch);
        if (!CreateBuffer(scratch, size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, "BLAS scratch",
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            return false;
        spdlog::info("PathTracing: acceleration structure build scratch grown to {} MB", size >> 20);
        return true;
    }

    // Reserves the BLAS memory and queues the build; sets g.blas
    D3D12_GPU_VIRTUAL_ADDRESS AllocateDisplaceBlas(uint64_t size);

    bool QueueBlas(Geometry& g, bool dynamic, bool displaced = false,
        const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO* known = nullptr)
    {
        PendingBuild build{ TriangleDesc(g), dynamic, 0, 0 };
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
        if (known && known->ResultDataMaxSizeInBytes > 0)
        {
            info = *known;
        }
        else
        {
            const auto inputs = BlasInputs(&build.geometry, dynamic);
            Dev()->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
        }

        const uint64_t size = Align(info.ResultDataMaxSizeInBytes, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
        build.scratchSize = Align(info.ScratchDataSizeInBytes, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
        if (size == 0 || (build.scratchSize > scratch.size && !GrowScratch(build.scratchSize)))
        {
            if (!logged.scratch)
                spdlog::warn("PathTracing: a mesh of {} triangles needs {} bytes of build scratch, skipped", g.indexCount / 3, build.scratchSize);
            logged.scratch = true;
            return false;
        }

        if (dynamic)
        {
            Buffer& arena = dynamicBlas[Slot()];
            if (dynamicBlasUsed + size <= arena.size)
            {
                build.dest = arena.Va() + dynamicBlasUsed;
                dynamicBlasUsed += size;
            }
        }
        else
        {
            build.dest = displaced ? AllocateDisplaceBlas(size) : AllocateStaticBlas(size);
        }

        if (!build.dest && displaced)
            return false;
        if (!build.dest)
        {
            if (!logged.blas)
                spdlog::warn("PathTracing: {} acceleration structure memory full, further meshes are not traced", dynamic ? "dynamic" : "static");
            logged.blas = true;
            return false;
        }

        g.blas = build.dest;
        pending.push_back(build);
        return true;
    }

    void FlushBuilds(List* list)
    {
        Transition(list, vertexArena, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        Transition(list, indexArena, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

        uint64_t scratchUsed = 0;
        for (auto& build : pending)
        {
            // Builds sharing scratch memory must not overlap
            if (scratchUsed + build.scratchSize > scratch.size)
            {
                UavBarrier(list);
                scratchUsed = 0;
            }
            D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc{};
            desc.DestAccelerationStructureData = build.dest;
            desc.Inputs = BlasInputs(&build.geometry, build.dynamic);
            desc.ScratchAccelerationStructureData = scratch.Va() + scratchUsed;
            list->BuildRaytracingAccelerationStructure(&desc, 0, nullptr);
            scratchUsed += build.scratchSize;
        }
        if (!pending.empty())
            UavBarrier(list);
        pending.clear();
    }

    bool GatherStatic(List* list, Unwrapper& unwrapper, const DrawPacket& draw, Geometry& g)
    {
        Counts counts;
        if (!CountDraw(draw, counts))
            return false;

        if (staticVertexUsed + counts.vertices > StaticVertices || staticIndexUsed + counts.triangles * 3 > StaticIndices)
        {
            if (!logged.arena)
                spdlog::warn("PathTracing: static geometry arena full ({} vertices, {} indices), further meshes are not traced",
                    staticVertexUsed, staticIndexUsed);
            logged.arena = true;
            return false;
        }

        g = { staticVertexUsed, counts.vertices, staticIndexUsed, counts.triangles * 3, 0 };
        if (!RecordGather(list, unwrapper, draw, counts, g) || !QueueBlas(g, false))
        {
            g.blas = 0;
            return false;
        }
        staticVertexUsed += counts.vertices;
        staticIndexUsed += counts.triangles * 3;
        return true;
    }

    // ---- Real relief for the game's parallax surfaces (Graphics.PathTracingDisplacement, displace.hlsl)
    // A static opaque mesh whose material has a height map is read back once (its vertices and indices, when its frame slot
    // comes round again: SceneBeginSlot), then refined per triangle and moved along its normal by its height map, into a
    // range of the arenas after the dynamic ones. Its instances trace that mesh (INST_FLAG_DISPLACED), and pt_primary.hlsl
    // leaves out the parallax the relief now shows.
    // The detail follows the camera (EvaluateRelief): the mesh's triangles are split into patches, small near the camera and
    // as large as the triangles far from it, and each patch takes a step every PathTracingDisplacementPixels pixels of the
    // traced image where it is nearest the camera, its edges as long as they look from there (foreshortened, down to
    // ReliefGrazingFloor), never finer than ReliefTexelsPerStep texels of its height map; each edge one level the patches on it share. What
    // is outside the view, or on an instance the game has not drawn lately (behind walls, in another zone), takes steps
    // ReliefOffViewPixels times coarser. A mesh the camera has moved or turned against, or whose instances the game now
    // draws or no longer does, is worked out again on the relief threads (ReliefWorkers) and built into new ranges, the
    // nearest first; its old ranges are given up once the frames in flight are done with them. Only when the memory runs
    // out are the steps made coarser everywhere (displacePressure), and finer again once there is room.
    constexpr uint32_t DisplacedVertices       = 14 * 1024 * 1024;   // 448 MB: about half a vertex per triangle
    constexpr uint32_t DisplacedIndices        = 72 * 1024 * 1024;   // 288 MB: 24M triangles
    constexpr uint32_t DisplaceVertexBase      = StaticVertices + DynamicVertices * FramesInFlight;
    constexpr uint32_t DisplaceIndexBase       = StaticIndices + DynamicIndices * FramesInFlight;
    constexpr uint64_t MaxDisplaceBlasBytes    = 4ull << 30;         // acceleration structures for the relief
    constexpr uint64_t DisplaceBlasChunkBytes  = 512ull << 20;       // they are placed in buffers of this size, made as needed
    constexpr uint64_t DisplaceBlasUnit        = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT;
    constexpr uint32_t MaxDisplaceBase         = 65536;              // triangles of a mesh to displace
    constexpr uint32_t MaxDisplaceGroups       = 65535;              // thread groups of one dispatch (DisplaceDispatch)
    constexpr uint32_t DisplaceTableEntries    = 1u << 19;           // the edge and corner tables at most: 2 x 3 x MaxDisplaceBase, a power of two
    constexpr uint32_t DisplaceScratchBytes    = (2 * DisplaceTableEntries + MaxDisplaceBase) * 4;   // the tables, the flags
    constexpr uint64_t DisplaceReadbackBytes   = 8ull << 20;         // per slot: meshes read back, the largest one fits
    constexpr uint64_t DisplaceUploadBytes     = 5ull << 20;         // per slot: the records of a frame's builds
    constexpr uint32_t DisplaceRecordsHeader   = 128;                // displace.hlsl RECORDS_HEADER: the cameras, their views
    constexpr uint32_t DisplaceRecordWords     = 16;                 // displace.hlsl Patch: 64 bytes
    constexpr uint32_t MaxReliefCameras        = 4;                  // instances of a mesh its levels follow, the nearest
    constexpr int      MaxPatchLevel           = 5;                  // log2: 32 steps along a patch's edge, past it is split
    constexpr uint32_t MaxReliefPatches        = 65536;              // per mesh: its records fit DisplaceUploadBytes
    constexpr double   MinReliefDistance       = 1.0;                // object units: the camera on the surface
    constexpr float    ReliefMoveFraction      = 0.2f;               // of the distance: the camera moved past it, worked out again
    constexpr float    ReliefMoveFloor         = 32.0f;              // object units, the least of that distance
    constexpr uint32_t ReliefThreads           = 2;                  // work out the patches away from the frame
    constexpr uint32_t MaxReliefJobs           = 6;                  // asked for and not yet taken back: the rest wait their turn
    constexpr double   ReliefViewMargin        = 0.1745;             // radians past the view's corners still at full detail
    constexpr double   ReliefOffViewPixels     = 8.0;                // out of view (shadows, reflections): steps this much coarser
    constexpr float    ReliefTurnCos           = 0.9848f;            // the view turned past 10 degrees, worked out again
    constexpr uint64_t ReliefDrawnFrames       = 30;                 // an instance the game drew this recently is in view
    constexpr double   ReliefGrazingFloor      = 0.25;              // an edge along the line of sight: no fewer steps than this share
    constexpr double   ReliefTexelsPerStep     = 3.0;               // the finest step: this many texels of the height map
    constexpr double   ReliefDepthFactor       = 0.25;              // of the depth the game's parallax gives the relief
    constexpr uint64_t ReliefPressureFrames    = 30;                 // between raises of the pressure: the meshes are worked out again
    constexpr uint64_t ReliefBuildTriangles    = 8ull << 20;         // triangles built per frame, past it only one mesh
    constexpr uint32_t MaxDisplaceBuilds       = 4;                  // per frame
    constexpr float    MaxReliefPressure       = 64.0f;
    constexpr uint64_t ReliefRelaxFrames       = 300;                // between steps of the pressure

    // Root constants of displace.hlsl
    struct DisplaceConstants
    {
        uint32_t baseVertex, baseIndex, triangles, cameraCount, outVertex, outIndex, heightTexture;
        float    lodScale, scale;
        uint32_t edgeMask, cornerMask, cornerOffset, flagsOffset, totalVertices, totalTriangles, patches;
        float    rowU[4], rowV[4];
        uint32_t packedNormal;
        float    bias;
        uint32_t threadBase, pad1;
    };
    static_assert(sizeof(DisplaceConstants) == 28 * 4);

    // First fit over the displaced region of an arena: a range per displaced mesh
    struct RangeAllocator
    {
        std::map<uint32_t, uint32_t> free;   // first -> count
        uint32_t used = 0;

        void Reset(uint32_t size)
        {
            free.clear();
            used = 0;
            if (size)
                free[0] = size;
        }
        bool Allocate(uint32_t count, uint32_t& first)
        {
            for (auto it = free.begin(); it != free.end(); ++it)
            {
                if (it->second < count)
                    continue;
                first = it->first;
                const uint32_t rest = it->second - count;
                free.erase(it);
                if (rest)
                    free[first + count] = rest;
                used += count;
                return true;
            }
            return false;
        }
        void Free(uint32_t first, uint32_t count)
        {
            if (count == 0)
                return;
            used -= count;
            auto next = free.lower_bound(first);
            if (next != free.end() && first + count == next->first)
            {
                count += next->second;
                next = free.erase(next);
            }
            if (next != free.begin())
            {
                const auto previous = std::prev(next);
                if (previous->first + previous->second == first)
                {
                    previous->second += count;
                    return;
                }
            }
            free[first] = count;
        }
    };

    // What a mesh's patches are worked out for: its cameras as they were then
    struct ReliefView
    {
        Float3   cameras[MaxReliefCameras]{};
        Float3   forward[MaxReliefCameras]{};
        bool     drawn[MaxReliefCameras]{};
        uint32_t count = 0;
        double   stepsPerUnit = 0;
        double   cone = 1.0;                                // radians from the view direction at full detail
        float    pressure = 0;

        uint32_t DrawnBits() const
        {
            uint32_t bits = 0;
            for (uint32_t i = 0; i < count; ++i)
                bits |= drawn[i] ? 1u << i : 0u;
            return bits;
        }
    };
    struct ReliefPlan
    {
        std::vector<uint32_t> records;                      // per patch as displace.hlsl reads them (DisplaceRecordWords)
        uint32_t patches = 0;
        uint64_t levelVertices = 0, levelTriangles = 0;     // what they make
        bool     capped = false;                            // MaxReliefPatches held it back
    };

    // A displaced mesh's acceleration structure: DisplaceBlasUnit units of one of the chunks
    struct BlasRange
    {
        uint32_t chunk = 0, first = 0, count = 0;   // count 0: none
    };

    enum class DisplaceState { Waiting, Reading, Ready, Skipped };
    struct Displacement
    {
        DisplaceState state = DisplaceState::Waiting;
        Geometry      base;
        std::string   materialName;
        uint64_t      firstSeen = 0;
        Float4        parallax{}, rowU{}, rowV{};
        uint32_t      texWidth = 0, texHeight = 0;
        uint32_t      readTries = 0;
        // From the mesh read back (ParseRelief)
        float         scale = 0, bias = 0;                  // object units (displace.hlsl)
        double        texelsPerUnit = 0;                    // of the height map, over the mesh
        std::vector<uint32_t>   corners;                    // per triangle its three vertices
        std::vector<uint32_t>   positionIds;                // per vertex: one for all the vertices at its position
        std::vector<Float3>     points;                     // per position id
        std::vector<std::pair<float, float>> heightTexels;  // per vertex: its height map coordinates times the map's size
        Float3        boundsMin{}, boundsMax{};
        bool          patchesCapped = false;                // logged: MaxReliefPatches held it back
        // This frame's: the camera in the object space of its nearest instances
        Float3        cameras[MaxReliefCameras]{};
        Float3        cameraForward[MaxReliefCameras]{};    // the view direction, unit length
        float         cameraDistance[MaxReliefCameras]{};
        bool          cameraDrawn[MaxReliefCameras]{};      // its instance the game drew within ReliefDrawnFrames
        uint32_t      cameraCount = 0;
        uint64_t      seenFrame = UINT64_MAX;
        const Instance* instance = nullptr;                 // one of this frame's, for its height map's slot
        // Worked out on the relief threads (EvaluateRelief): the last view asked for, and the plan in hand with its view
        uint64_t      askedFrame = 0;
        ReliefView    asked{};
        bool          planning = false;                     // a plan is under way
        ReliefView    planned{};
        std::vector<uint32_t> records;                      // per patch as displace.hlsl reads them (DisplaceRecordWords)
        uint32_t      patches = 0;
        uint64_t      levelVertices = 0, levelTriangles = 0;   // what they make
        uint64_t      planSerial = 0, builtSerial = 0;       // plans taken back, the one built
        // Built
        std::vector<uint32_t> builtRecords;
        Geometry      geometry{};
        BlasRange     blas;
        uint32_t      vertexFirst = 0, indexFirst = 0;      // its ranges in the displaced region
        // The raster layers' last frame (reliefEpoch) that drew it displaced, and that drew it flat (pt::Raster::FindRelief)
        uint64_t      rasterServed = 0, rasterMissed = 0;
    };
    std::unordered_map<uint64_t, Displacement> displacements;
    std::unordered_map<uint64_t, uint64_t> reliefInstances;   // an instance key -> its displacement's key
    struct DisplaceRead
    {
        uint64_t key;
        uint64_t vertexOffset, indexOffset, end;   // in the slot's readback
    };
    std::vector<DisplaceRead> displaceReads[FramesInFlight];
    Buffer displaceScratch, displaceReadback[FramesInFlight], displaceUpload[FramesInFlight];
    uint64_t displaceUploadUsed = 0;                      // of this slot's upload buffer
    RangeAllocator displaceVertexRanges, displaceIndexRanges;
    struct RetiredRelief
    {
        uint64_t frame;   // free from this frame on
        uint32_t vertexFirst, vertexCount, indexFirst, indexCount;
        BlasRange blas;
    };
    std::vector<RetiredRelief> displaceRetired;
    std::vector<Buffer> displaceBlasChunks;               // made as the relief needs them, kept to the level's end
    std::vector<RangeAllocator> displaceBlasRanges;       // per chunk, in DisplaceBlasUnit
    BlasRange displaceBlasNew;                            // made by AllocateDisplaceBlas, taken by BuildDisplacement
    uint64_t displaceBlasBytes = 0;                       // of all displaced meshes' acceleration structures
    bool     displaceBlasFull = false;                    // AllocateDisplaceBlas refused at MaxDisplaceBlasBytes
    float    displacePressure = 1.0f;                     // the steps this much coarser than asked: the memory ran out
    uint64_t displacePressureFrame = 0;                   // when it last changed
    uint32_t displacedMeshes = 0;
    uint64_t displacedTriangles = 0;                      // of all built meshes
    uint64_t displaceLogFrame = 0;
    uint32_t displaceBuildsLogged = 0;                    // builds since the last summary
    uint64_t displaceBuiltLogged = 0;                     // and their triangles
    uint32_t displacedInstancesLogged = 0;

    bool InWorldSpace(const Float4x4& transform);

    void FreeDisplaceBlas(const BlasRange& range)
    {
        if (range.count == 0)
            return;
        displaceBlasRanges[range.chunk].Free(range.first, range.count);
        displaceBlasBytes -= static_cast<uint64_t>(range.count) * DisplaceBlasUnit;
    }

    // A range of the chunks, a new chunk when none has room: creating a buffer per build stalls the frame
    D3D12_GPU_VIRTUAL_ADDRESS AllocateDisplaceBlas(uint64_t size)
    {
        // Left by a build that did not go ahead
        FreeDisplaceBlas(std::exchange(displaceBlasNew, BlasRange{}));
        const auto units = static_cast<uint32_t>((size + DisplaceBlasUnit - 1) / DisplaceBlasUnit);
        if (displaceBlasBytes + static_cast<uint64_t>(units) * DisplaceBlasUnit > MaxDisplaceBlasBytes)
        {
            displaceBlasFull = true;
            return 0;
        }
        uint32_t chunk = 0, first = 0;
        while (chunk < displaceBlasRanges.size() && !displaceBlasRanges[chunk].Allocate(units, first))
            ++chunk;
        if (chunk == displaceBlasRanges.size())
        {
            // Room for MaxDisplaceBlasBytes and what is retired or scattered between ranges, no more
            if (displaceBlasChunks.size() >= MaxDisplaceBlasBytes / DisplaceBlasChunkBytes + 2)
            {
                displaceBlasFull = true;
                return 0;
            }
            const uint64_t bytes = std::max(DisplaceBlasChunkBytes, static_cast<uint64_t>(units) * DisplaceBlasUnit);
            Buffer buffer;
            if (!CreateBuffer(buffer, bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                    "displaced BLAS", D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE))
            {
                displaceBlasFull = true;
                return 0;
            }
            displaceBlasChunks.push_back(buffer);
            displaceBlasRanges.emplace_back().Reset(static_cast<uint32_t>(bytes / DisplaceBlasUnit));
            displaceBlasRanges.back().Allocate(units, first);
            spdlog::info("PathTracing: relief acceleration structures: chunk {} of {} MB", displaceBlasChunks.size(), bytes >> 20);
        }
        displaceBlasNew = { chunk, first, units };
        displaceBlasBytes += static_cast<uint64_t>(units) * DisplaceBlasUnit;
        return displaceBlasChunks[chunk].Va() + static_cast<uint64_t>(first) * DisplaceBlasUnit;
    }

    // Whether the instance's mesh can take the relief of the game's parallax (its constants captured, its height map in)
    bool Displaceable(const Instance& inst)
    {
        if (!DisplacementEnabled() || !inst.heightMap || inst.parallax.w <= 0.0f || inst.parallax.x <= 0.0f ||
            inst.geometry.blas == 0 || inst.geometry.vertexBase >= StaticVertices || inst.geometry.indexCount < 3 ||
            inst.geometry.indexCount / 3 > MaxDisplaceBase || inst.translucent || inst.masked || inst.decal || inst.mirror ||
            inst.sky || inst.facade || inst.materialType == 1)
            return false;
        if (const MaterialOverride* ov = MaterialOverrides::Find(inst.materialHash); ov && ov->alphaMode == 1)
            return false;
        return TextureSlots(inst.heightMap).data != NoTexture;
    }

    // Why a surface with the game's parallax is not displaced; nullptr when it is, or when its height map is not in yet
    const char* NotDisplaced(const Instance& inst)
    {
        if (inst.geometry.blas == 0 || inst.geometry.indexCount < 3)
            return "no traced mesh";
        if (inst.geometry.vertexBase >= StaticVertices)
            return "a dynamic mesh";
        if (inst.geometry.indexCount / 3 > MaxDisplaceBase)
            return "over 65536 triangles";
        if (inst.translucent)
            return "translucent";
        if (inst.masked)
            return "alpha-tested";
        if (inst.decal)
            return "a decal";
        if (inst.mirror)
            return "a mirror";
        if (inst.sky)
            return "in the sky zone";
        if (inst.facade)
            return "a window facade";
        if (inst.materialType == 1)
            return "skinned";
        if (const MaterialOverride* ov = MaterialOverrides::Find(inst.materialHash); ov && ov->alphaMode == 1)
            return "alpha-tested by its override";
        return nullptr;
    }
    std::unordered_set<std::string> displaceExcludedLogged;

    void LogNotDisplaced(const Instance& inst)
    {
        if (!DisplacementEnabled() || !inst.heightMap || inst.parallax.w <= 0.0f || inst.parallax.x <= 0.0f)
            return;
        const char* reason = NotDisplaced(inst);
        if (reason && displaceExcludedLogged.insert(inst.materialName + '|' + reason).second)
            spdlog::info("PathTracing: {} keeps its parallax: {} ({} triangles)", inst.materialName, reason, inst.geometry.indexCount / 3);
    }

    // One displaced mesh per mesh, height map, parallax and height map placement
    uint64_t DisplaceKey(const Instance& inst)
    {
        uint64_t h = 1469598103934665603ull;
        const auto mix = [&](uint64_t v)
        {
            h ^= v;
            h *= 1099511628211ull;
            h ^= h >> 29;
        };
        const auto bits = [](float f)
        {
            uint32_t b;
            std::memcpy(&b, &f, sizeof(b));
            return b;
        };
        mix(inst.geometry.vertexBase);
        mix(inst.geometry.indexBase);
        mix(reinterpret_cast<uintptr_t>(inst.heightMap));
        for (const Float4* row : { &inst.parallax, &inst.normalUvRowU, &inst.normalUvRowV })
        {
            mix(bits(row->x) | (static_cast<uint64_t>(bits(row->y)) << 32));
            mix(bits(row->z) | (static_cast<uint64_t>(bits(row->w)) << 32));
        }
        return h;
    }

    const Displacement* DisplacedFor(const Instance& inst)
    {
        if (!Displaceable(inst))
            return nullptr;
        const auto it = displacements.find(DisplaceKey(inst));
        return it != displacements.end() && it->second.state == DisplaceState::Ready && it->second.geometry.blas ? &it->second : nullptr;
    }

    bool HeightMapSize(const Instance& inst, uint32_t& width, uint32_t& height)
    {
        D3DSURFACE_DESC level{};
        if (inst.heightMap->GetType() != D3DRTYPE_TEXTURE ||
            FAILED(static_cast<IDirect3DTexture9*>(inst.heightMap)->GetLevelDesc(0, &level)))
            return false;
        width = level.Width;
        height = level.Height;
        return width > 0 && height > 0;
    }

    DisplaceConstants DisplaceSetup(const Displacement& d, const Instance& inst)
    {
        DisplaceConstants c{};
        c.baseVertex = d.base.vertexBase;
        c.baseIndex = d.base.indexBase;
        c.triangles = d.base.indexCount / 3;
        c.heightTexture = TextureSlots(inst.heightMap).data;
        c.rowU[0] = d.rowU.x; c.rowU[1] = d.rowU.y; c.rowU[2] = d.rowU.z; c.rowU[3] = d.rowU.w;
        c.rowV[0] = d.rowV.x; c.rowV[1] = d.rowV.y; c.rowV[2] = d.rowV.z; c.rowV[3] = d.rowV.w;
        c.packedNormal = inst.vertexColour ? 1u : 0u;
        c.scale = d.scale;
        c.bias = d.bias;
        return c;
    }

    // One thread per item, in slices of MaxDisplaceGroups groups: a finely refined mesh has more vertices than one dispatch
    // reaches. The slices write apart, so only the last needs the barrier.
    void DisplaceDispatch(List* list, DisplacePass pass, DisplaceConstants c, uint64_t threads)
    {
        list->SetPipelineState(DisplacePipeline(pass));
        for (uint64_t first = 0; first < threads; first += MaxDisplaceGroups * 64ull)
        {
            c.threadBase = static_cast<uint32_t>(first);
            list->SetComputeRoot32BitConstants(0, sizeof(c) / 4, &c, 0);
            list->Dispatch(static_cast<uint32_t>(std::min<uint64_t>((threads - first + 63) / 64, MaxDisplaceGroups)), 1, 1);
        }
        UavBarrier(list);
    }

    // ---- Distances, object space

    Float3 RSub(const Float3& a, const Float3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    Float3 RAdd(const Float3& a, const Float3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    Float3 RScale(const Float3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    float  RDot(const Float3& a, const Float3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    float  RLengthSq(const Float3& a) { return RDot(a, a); }

    float SegmentDistanceSq(const Float3& p, const Float3& a, const Float3& b)
    {
        const Float3 ab = RSub(b, a);
        const float lengthSq = RLengthSq(ab);
        const float s = lengthSq > 0.0f ? std::clamp(RDot(RSub(p, a), ab) / lengthSq, 0.0f, 1.0f) : 0.0f;
        return RLengthSq(RSub(p, RAdd(a, RScale(ab, s))));
    }

    // The point of triangle abc nearest p (Ericson, Real-Time Collision Detection 5.1.5)
    Float3 ClosestOnTriangle(const Float3& p, const Float3& a, const Float3& b, const Float3& c)
    {
        const Float3 ab = RSub(b, a), ac = RSub(c, a), ap = RSub(p, a);
        const float d1 = RDot(ab, ap), d2 = RDot(ac, ap);
        if (d1 <= 0.0f && d2 <= 0.0f)
            return a;
        const Float3 bp = RSub(p, b);
        const float d3 = RDot(ab, bp), d4 = RDot(ac, bp);
        if (d3 >= 0.0f && d4 <= d3)
            return b;
        const float vc = d1 * d4 - d3 * d2;
        if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
            return RAdd(a, RScale(ab, d1 / (d1 - d3)));
        const Float3 cp = RSub(p, c);
        const float d5 = RDot(ab, cp), d6 = RDot(ac, cp);
        if (d6 >= 0.0f && d5 <= d6)
            return c;
        const float vb = d5 * d2 - d1 * d6;
        if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
            return RAdd(a, RScale(ac, d2 / (d2 - d6)));
        const float va = d3 * d6 - d5 * d4;
        if (va <= 0.0f && d4 - d3 >= 0.0f && d5 - d6 >= 0.0f)
            return RAdd(b, RScale(RSub(c, b), (d4 - d3) / ((d4 - d3) + (d5 - d6))));
        const float denom = 1.0f / (va + vb + vc);
        return RAdd(a, RAdd(RScale(ab, vb * denom), RScale(ac, vc * denom)));
    }

    float BoxDistance(const Float3& p, const Float3& lo, const Float3& hi)
    {
        const float x = std::max({ lo.x - p.x, 0.0f, p.x - hi.x });
        const float y = std::max({ lo.y - p.y, 0.0f, p.y - hi.y });
        const float z = std::max({ lo.z - p.z, 0.0f, p.z - hi.z });
        return std::sqrt(x * x + y * y + z * z);
    }

    Float3 TransformPoint(const Float3& p, const Float4x4& m);   // p * m, m row-vector affine

    // ---- The mesh read back

    struct PositionBits
    {
        uint32_t x, y, z;
        bool operator==(const PositionBits&) const = default;
    };
    struct PositionBitsHash
    {
        size_t operator()(const PositionBits& p) const
        {
            uint64_t h = 1469598103934665603ull;
            for (const uint32_t v : { p.x, p.y, p.z })
                h = (h ^ v) * 1099511628211ull;
            return static_cast<size_t>(h ^ (h >> 32));
        }
    };

    enum class ParseResult { Ready, Unreadable, Flat };

    // Its triangles and their corners shared by position, as displace.hlsl shares them, and the relief's depth: the game's
    // parallax h * c4.x - c4.y texture units times c4.z / c4.w, in object units
    ParseResult ParseRelief(Displacement& d, const uint8_t* vertexBytes, const uint8_t* indexBytes)
    {
        const uint32_t vertexCount = d.base.vertexCount, triangles = d.base.indexCount / 3;
        d.positionIds.resize(vertexCount);
        d.heightTexels.resize(vertexCount);
        d.points.clear();
        std::unordered_map<PositionBits, uint32_t, PositionBitsHash> ids;
        for (uint32_t v = 0; v < vertexCount; ++v)
        {
            Float3 p;
            float uv[2];
            std::memcpy(&p, vertexBytes + static_cast<size_t>(v) * VertexStride, sizeof(p));
            std::memcpy(uv, vertexBytes + static_cast<size_t>(v) * VertexStride + 24, sizeof(uv));
            if (!std::isfinite(p.x + p.y + p.z + uv[0] + uv[1]))
                return ParseResult::Unreadable;
            d.heightTexels[v] = { (uv[0] * d.rowU.x + uv[1] * d.rowU.y + d.rowU.w) * d.texWidth,
                                  (uv[0] * d.rowV.x + uv[1] * d.rowV.y + d.rowV.w) * d.texHeight };
            PositionBits key;
            std::memcpy(&key, &p, sizeof(key));
            const auto [it, fresh] = ids.try_emplace(key, static_cast<uint32_t>(d.points.size()));
            if (fresh)
                d.points.push_back(p);
            d.positionIds[v] = it->second;
        }
        d.corners.resize(static_cast<size_t>(triangles) * 3);
        std::memcpy(d.corners.data(), indexBytes, d.corners.size() * 4);
        for (const uint32_t v : d.corners)
            if (v >= vertexCount)
                return ParseResult::Unreadable;

        double objectArea = 0, texelArea = 0;
        float longestTexels = 0;
        d.boundsMin = { FLT_MAX, FLT_MAX, FLT_MAX };
        d.boundsMax = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        for (uint32_t t = 0; t < triangles; ++t)
        {
            const uint32_t* v = &d.corners[static_cast<size_t>(t) * 3];
            const Float3 &p0 = d.points[d.positionIds[v[0]]], &p1 = d.points[d.positionIds[v[1]]], &p2 = d.points[d.positionIds[v[2]]];
            const Float3 e1 = RSub(p1, p0), e2 = RSub(p2, p0);
            const Float3 n{ e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x };
            const double area = 0.5 * std::sqrt(static_cast<double>(RLengthSq(n)));
            const auto [u0, w0] = d.heightTexels[v[0]];
            const auto [u1, w1] = d.heightTexels[v[1]];
            const auto [u2, w2] = d.heightTexels[v[2]];
            const double tArea = 0.5 * std::abs((u1 - u0) * (w2 - w0) - (u2 - u0) * (w1 - w0));
            if (area > 1e-8 && std::isfinite(area + tArea))
            {
                objectArea += area;
                texelArea += tArea;
            }
            for (uint32_t e = 0; e < 3; ++e)
            {
                const auto& a = d.heightTexels[v[e]];
                const auto& b = d.heightTexels[v[(e + 1) % 3]];
                const float edgeTexels = std::hypot(b.first - a.first, b.second - a.second);
                if (std::isfinite(edgeTexels))
                    longestTexels = std::max(longestTexels, edgeTexels);
            }
            for (const Float3* p : { &p0, &p1, &p2 })
            {
                d.boundsMin = { std::min(d.boundsMin.x, p->x), std::min(d.boundsMin.y, p->y), std::min(d.boundsMin.z, p->z) };
                d.boundsMax = { std::max(d.boundsMax.x, p->x), std::max(d.boundsMax.y, p->y), std::max(d.boundsMax.z, p->z) };
            }
        }
        if (objectArea <= 0 || texelArea <= 0)
            return ParseResult::Unreadable;
        // A mesh whose triangles span under two texels has no relief finer than itself: the parallax shows it better
        if (longestTexels < 2.0f)
            return ParseResult::Flat;

        d.texelsPerUnit = std::sqrt(texelArea / objectArea);
        const double unitsPerUv = std::sqrt(objectArea / (texelArea / (static_cast<double>(d.texWidth) * d.texHeight)));
        const double depth = (d.parallax.z > 0.0f ? d.parallax.z / d.parallax.w : 1.0) * ReliefDepthFactor;
        d.scale = static_cast<float>(d.parallax.x * unitsPerUv * depth);
        d.bias = static_cast<float>(d.parallax.y * unitsPerUv * depth);
        d.records.clear();
        d.builtRecords.clear();
        return ParseResult::Ready;
    }

    // Copies the mesh's vertices and indices into the slot's readback; read when the slot comes round (ReadDisplaceMeshes)
    void RequestRead(List* list, Displacement& d, uint64_t key, const Instance& inst)
    {
        if (!HeightMapSize(inst, d.texWidth, d.texHeight))
        {
            d.state = DisplaceState::Skipped;
            return;
        }
        auto& reads = displaceReads[Slot()];
        const uint64_t vertexBytes = static_cast<uint64_t>(d.base.vertexCount) * VertexStride, indexBytes = d.base.indexCount * 4ull;
        const uint64_t vertexOffset = reads.empty() ? 0 : Align(reads.back().end, 256);
        const uint64_t indexOffset = Align(vertexOffset + vertexBytes, 256), end = indexOffset + indexBytes;
        if (end > DisplaceReadbackBytes)
            return;   // a later frame
        Transition(list, vertexArena, D3D12_RESOURCE_STATE_COPY_SOURCE);
        Transition(list, indexArena, D3D12_RESOURCE_STATE_COPY_SOURCE);
        list->CopyBufferRegion(displaceReadback[Slot()].resource, vertexOffset, vertexArena.resource,
            static_cast<uint64_t>(d.base.vertexBase) * VertexStride, vertexBytes);
        list->CopyBufferRegion(displaceReadback[Slot()].resource, indexOffset, indexArena.resource, d.base.indexBase * 4ull, indexBytes);
        reads.push_back({ key, vertexOffset, indexOffset, end });
        d.state = DisplaceState::Reading;
    }

    // The slot's fence has passed: its meshes are in
    void ReadDisplaceMeshes()
    {
        auto& reads = displaceReads[Slot()];
        if (reads.empty())
            return;
        Buffer& readback = displaceReadback[Slot()];
        void* mapped = nullptr;
        const D3D12_RANGE range{ 0, static_cast<SIZE_T>(reads.back().end) };
        const bool ok = SUCCEEDED(readback.resource->Map(0, &range, &mapped));
        for (const auto& r : reads)
        {
            const auto it = displacements.find(r.key);
            if (it == displacements.end() || it->second.state != DisplaceState::Reading)
                continue;
            Displacement& d = it->second;
            const auto* bytes = static_cast<const uint8_t*>(mapped);
            const ParseResult result = ok ? ParseRelief(d, bytes + r.vertexOffset, bytes + r.indexOffset) : ParseResult::Unreadable;
            if (result == ParseResult::Ready)
                d.state = DisplaceState::Ready;
            else if (result == ParseResult::Flat)
            {
                d.state = DisplaceState::Skipped;
                spdlog::info("PathTracing: {} keeps its parallax: its triangles span under two texels of its height map ({} triangles)",
                    d.materialName, d.base.indexCount / 3);
            }
            else
                // A slot whose frame was never submitted reads back zeros: read again, but not for ever
                d.state = ++d.readTries < 4 ? DisplaceState::Waiting : DisplaceState::Skipped;
            if (d.state != DisplaceState::Ready)
            {
                d.corners = {};
                d.positionIds = {};
                d.points = {};
                d.heightTexels = {};
            }
        }
        if (ok)
        {
            const D3D12_RANGE none{ 0, 0 };
            readback.resource->Unmap(0, &none);
        }
        reads.clear();
    }

    // Zeros where this frame's reads land, so that a frame never submitted reads back nothing
    void ClearDisplaceReads()
    {
        auto& reads = displaceReads[Slot()];
        if (reads.empty())
            return;
        void* mapped = nullptr;
        const D3D12_RANGE none{ 0, 0 };
        if (FAILED(displaceReadback[Slot()].resource->Map(0, &none, &mapped)))
            return;
        std::memset(mapped, 0, static_cast<size_t>(reads.back().end));
        const D3D12_RANGE written{ 0, static_cast<SIZE_T>(reads.back().end) };
        displaceReadback[Slot()].resource->Unmap(0, &written);
    }

    // ---- Levels

    struct ReliefPatch
    {
        uint32_t base;   // its triangle of the mesh
        uint32_t v[3];   // its corners: position ids, those of new points past the mesh's
        Float3   w[3];   // and their weights of the triangle's corners
    };

    uint64_t ReliefEdgeKey(uint32_t a, uint32_t b)
    {
        return (static_cast<uint64_t>(std::min(a, b)) << 32) | std::max(a, b);
    }

    uint32_t StepLevel(double steps)
    {
        return static_cast<uint32_t>(std::clamp<long>(std::lround(std::log2(std::max(steps, 1.0))), 0, MaxPatchLevel));
    }

    // Full detail for what may be in view, ReliefOffViewPixels coarser for the rest: a sphere at center, as camera i sees it,
    // on an instance the game drew lately
    double ViewFactor(const ReliefView& view, uint32_t i, const Float3& center, float radius)
    {
        if (!view.drawn[i])
            return 1.0 / ReliefOffViewPixels;   // the game's own visibility: behind walls, in another zone
        const Float3 v = RSub(center, view.cameras[i]);
        const double distance = std::sqrt(static_cast<double>(RLengthSq(v)));
        if (distance <= radius)
            return 1.0;
        const double angle = std::acos(std::clamp(RDot(v, view.forward[i]) / distance, -1.0, 1.0));
        const double spread = std::asin(std::min(radius / distance, 1.0));
        return angle - spread <= view.cone ? 1.0 : 1.0 / ReliefOffViewPixels;
    }

    // Splits the mesh's triangles into patches by halving longest edges (Rivara's bisection): a patch's edges are whole
    // edges of its neighbours, so each can have one level both sides share. A patch needing more than 2^MaxPatchLevel steps
    // is split: near the cameras the patches are small, far from them as large as the triangles. Each patch then takes as
    // many steps as it spans pixels / PathTracingDisplacementPixels where it is nearest a camera (stepsPerUnit at distance
    // 1), no more than the texels of the height map along it allow (ReliefTexelsPerStep), and at least as many as its edges (displace.hlsl OnEdge).
    // Runs on the relief threads: of the mesh it reads only what ParseRelief left, which nothing changes after.
    void EvaluateRelief(const Displacement& d, const ReliefView& view, ReliefPlan& plan)
    {
        const double stepsPerUnit = view.stepsPerUnit;
        std::vector<Float3> points = d.points;
        std::vector<ReliefPatch> patches;
        std::vector<uint32_t> generation;   // per patch slot: bumped when it is split
        const uint32_t triangles = d.base.indexCount / 3;
        patches.reserve(static_cast<size_t>(triangles) * 2);
        for (uint32_t t = 0; t < triangles; ++t)
        {
            const uint32_t* c = &d.corners[static_cast<size_t>(t) * 3];
            ReliefPatch p{ t, { d.positionIds[c[0]], d.positionIds[c[1]], d.positionIds[c[2]] },
                           { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
            if (p.v[0] != p.v[1] && p.v[1] != p.v[2] && p.v[2] != p.v[0])
                patches.push_back(p);
        }
        generation.assign(patches.size(), 0);

        // Steps for edges at their distance from each camera, as many as the finest of them wants, no more than their texels
        // allow (ReliefTexelsPerStep).
        // An edge counts as long as it looks: its part along the line of sight foreshortened away, down to ReliefGrazingFloor
        // of it; where the camera is within the sphere at center, its whole length.
        const auto steps = [&](const Float3* edges, uint32_t count, double texels, const Float3& center, float radius, auto distanceSq)
        {
            double best = 0;
            for (uint32_t i = 0; i < view.count; ++i)
            {
                const Float3 v = RSub(center, view.cameras[i]);
                const double toCenter = std::sqrt(static_cast<double>(RLengthSq(v)));
                double length = 0;
                for (uint32_t k = 0; k < count; ++k)
                {
                    const double whole = static_cast<double>(RLengthSq(edges[k]));
                    double seen = whole;
                    if (toCenter > radius)
                    {
                        const double along = RDot(edges[k], v) / toCenter;
                        seen = std::max(whole - along * along, whole * ReliefGrazingFloor * ReliefGrazingFloor);
                    }
                    length = std::max(length, seen);
                }
                const double distance = std::max(std::sqrt(static_cast<double>(distanceSq(view.cameras[i]))), MinReliefDistance);
                best = std::max(best, std::sqrt(length) * stepsPerUnit * ViewFactor(view, i, center, radius) / distance);
            }
            return std::min(texels / ReliefTexelsPerStep, best);
        };
        const auto texelsAt = [&](const ReliefPatch& p, uint32_t k)
        {
            const uint32_t* c = &d.corners[static_cast<size_t>(p.base) * 3];
            const auto &t0 = d.heightTexels[c[0]], &t1 = d.heightTexels[c[1]], &t2 = d.heightTexels[c[2]];
            const Float3& w = p.w[k];
            return std::pair<double, double>{ w.x * t0.first + w.y * t1.first + w.z * t2.first,
                                              w.x * t0.second + w.y * t1.second + w.z * t2.second };
        };
        const auto edgeTexels = [&](const ReliefPatch& p, uint32_t k)
        {
            const auto a = texelsAt(p, k), b = texelsAt(p, (k + 1) % 3);
            const double texels = std::hypot(b.first - a.first, b.second - a.second);
            return std::isfinite(texels) ? texels : 0.0;
        };
        const auto edgeLengthSq = [&](const ReliefPatch& p, uint32_t k)
        {
            return RLengthSq(RSub(points[p.v[(k + 1) % 3]], points[p.v[k]]));
        };
        // Its longest edge; between equal ones the one with the larger key, so that all patches on an edge agree
        const auto longest = [&](const ReliefPatch& p)
        {
            uint32_t best = 0;
            for (uint32_t k = 1; k < 3; ++k)
            {
                const float a = edgeLengthSq(p, k), b = edgeLengthSq(p, best);
                if (a > b || (a == b && ReliefEdgeKey(p.v[k], p.v[(k + 1) % 3]) > ReliefEdgeKey(p.v[best], p.v[(best + 1) % 3])))
                    best = k;
            }
            return best;
        };
        const auto longestKey = [&](const ReliefPatch& p)
        {
            const uint32_t k = longest(p);
            return ReliefEdgeKey(p.v[k], p.v[(k + 1) % 3]);
        };
        // Steps it needs along its longest edge
        const auto need = [&](const ReliefPatch& p)
        {
            const Float3 &p0 = points[p.v[0]], &p1 = points[p.v[1]], &p2 = points[p.v[2]];
            const Float3 center = RScale(RAdd(RAdd(p0, p1), p2), 1.0f / 3.0f);
            const float radius = std::sqrt(std::max({ RLengthSq(RSub(p0, center)), RLengthSq(RSub(p1, center)), RLengthSq(RSub(p2, center)) }));
            double texels = 0;
            for (uint32_t k = 0; k < 3; ++k)
                texels = std::max(texels, edgeTexels(p, k));
            const Float3 edges[3] = { RSub(p1, p0), RSub(p2, p1), RSub(p0, p2) };
            return steps(edges, 3, texels, center, radius,
                [&](const Float3& camera) { return RLengthSq(RSub(camera, ClosestOnTriangle(camera, p0, p1, p2))); });
        };

        std::unordered_map<uint64_t, std::vector<uint32_t>> edgePatches;   // the patches on each edge
        const auto link = [&](uint32_t i)
        {
            for (uint32_t k = 0; k < 3; ++k)
                edgePatches[ReliefEdgeKey(patches[i].v[k], patches[i].v[(k + 1) % 3])].push_back(i);
        };
        const auto unlink = [&](uint32_t i)
        {
            for (uint32_t k = 0; k < 3; ++k)
                std::erase(edgePatches[ReliefEdgeKey(patches[i].v[k], patches[i].v[(k + 1) % 3])], i);
        };
        for (uint32_t i = 0; i < patches.size(); ++i)
            link(i);

        // Halves every patch on the edge at its midpoint, keeping each one's winding
        const auto splitEdge = [&](uint64_t e)
        {
            const std::vector<uint32_t> on = edgePatches[e];
            if (on.empty())
                return;
            const auto a = static_cast<uint32_t>(e >> 32), b = static_cast<uint32_t>(e);
            const auto m = static_cast<uint32_t>(points.size());
            points.push_back(RScale(RAdd(points[a], points[b]), 0.5f));
            for (const uint32_t i : on)
            {
                const ReliefPatch p = patches[i];
                uint32_t k = 0;
                while (k < 3 && ReliefEdgeKey(p.v[k], p.v[(k + 1) % 3]) != e)
                    ++k;
                if (k == 3)
                    continue;
                const uint32_t k1 = (k + 1) % 3;
                const Float3 wm = RScale(RAdd(p.w[k], p.w[k1]), 0.5f);
                ReliefPatch first = p, second = p;
                first.v[k1] = m;   // (a, m, c)
                first.w[k1] = wm;
                second.v[k] = m;   // (m, b, c)
                second.w[k] = wm;
                unlink(i);
                patches[i] = first;
                ++generation[i];
                patches.push_back(second);
                generation.push_back(0);
                link(i);
                link(static_cast<uint32_t>(patches.size() - 1));
            }
            edgePatches.erase(e);
        };
        // Splits the patch at its longest edge, its neighbour there first split until that edge is its longest too
        const auto refine = [&](uint32_t start)
        {
            std::vector<std::pair<uint32_t, uint32_t>> stack{ { start, generation[start] } };
            while (!stack.empty() && patches.size() < MaxReliefPatches)
            {
                const auto [i, gen] = stack.back();
                if (generation[i] != gen)
                {
                    stack.pop_back();
                    continue;
                }
                const uint64_t e = longestKey(patches[i]);
                bool deferred = false;
                for (const uint32_t j : edgePatches[e])
                    if (j != i && longestKey(patches[j]) != e)
                    {
                        stack.emplace_back(j, generation[j]);
                        deferred = true;
                        break;
                    }
                if (deferred)
                    continue;
                splitEdge(e);
                stack.pop_back();
            }
        };

        const double limit = std::exp2(MaxPatchLevel + 0.5);
        for (uint32_t i = 0; i < patches.size() && patches.size() < MaxReliefPatches; ++i)
            while (patches.size() < MaxReliefPatches && need(patches[i]) > limit)
            {
                const uint32_t before = generation[i];
                refine(i);
                if (generation[i] == before)
                    break;
            }
        plan.capped = patches.size() >= MaxReliefPatches;

        // Each edge's level, the same for every patch on it
        std::unordered_map<uint64_t, double> edgeSteps;
        for (const auto& p : patches)
            for (uint32_t k = 0; k < 3; ++k)
            {
                double& texels = edgeSteps[ReliefEdgeKey(p.v[k], p.v[(k + 1) % 3])];
                texels = std::max(texels, edgeTexels(p, k));
            }
        std::unordered_map<uint64_t, uint32_t> edgeLevel;
        edgeLevel.reserve(edgeSteps.size());
        for (const auto& [e, texels] : edgeSteps)
        {
            const Float3 &a = points[static_cast<uint32_t>(e >> 32)], &b = points[static_cast<uint32_t>(e)];
            const Float3 edge = RSub(b, a);
            const double length = std::sqrt(static_cast<double>(RLengthSq(edge)));
            edgeLevel[e] = StepLevel(steps(&edge, 1, texels, RScale(RAdd(a, b), 0.5f), static_cast<float>(length * 0.5),
                [&](const Float3& camera) { return SegmentDistanceSq(camera, a, b); }));
        }

        // The records: where each patch's vertices and triangles start, its levels, its triangle and corners
        plan.patches = static_cast<uint32_t>(patches.size());
        plan.records.assign(patches.size() * DisplaceRecordWords, 0);
        plan.levelVertices = plan.levelTriangles = 0;
        for (size_t i = 0; i < patches.size(); ++i)
        {
            const ReliefPatch& p = patches[i];
            const uint32_t e0 = edgeLevel[ReliefEdgeKey(p.v[0], p.v[1])], e1 = edgeLevel[ReliefEdgeKey(p.v[1], p.v[2])],
                           e2 = edgeLevel[ReliefEdgeKey(p.v[2], p.v[0])];
            const uint32_t own = std::max({ StepLevel(need(p)), e0, e1, e2 });
            uint32_t* r = &plan.records[i * DisplaceRecordWords];
            r[0] = static_cast<uint32_t>(plan.levelVertices);
            r[1] = static_cast<uint32_t>(plan.levelTriangles);
            r[2] = own | (e0 << 5) | (e1 << 10) | (e2 << 15);
            r[3] = p.base;
            for (uint32_t k = 0; k < 3; ++k)
                std::memcpy(r + 4 + k * 4, &p.w[k], sizeof(Float3));
            const uint64_t level = 1ull << own;
            plan.levelVertices += (level + 1) * (level + 2) / 2;
            plan.levelTriangles += level * level;
        }
    }

    // Threads that work out the patches (EvaluateRelief) away from the frame: the frame asks with a snapshot of a mesh's
    // cameras and takes the plan back a few frames later. Made once and kept to the end of the process.
    class ReliefWorkers
    {
    public:
        struct Done
        {
            Displacement* d;
            ReliefPlan    plan;
        };

        ReliefWorkers()
        {
            for (uint32_t i = 0; i < ReliefThreads; ++i)
                std::thread([this] { Run(); }).detach();
        }
        void Ask(Displacement* d, const ReliefView& view)
        {
            {
                std::lock_guard lock(mutex);
                jobs.push_back({ d, view, generation });
                ++outstanding;
            }
            wake.notify_one();
        }
        std::vector<Done> Take()
        {
            std::lock_guard lock(mutex);
            outstanding -= static_cast<uint32_t>(done.size());
            return std::exchange(done, {});
        }
        uint32_t Outstanding()
        {
            std::lock_guard lock(mutex);
            return outstanding;
        }
        // Drops what is asked and waits out what is under way: the meshes are about to go
        void Clear()
        {
            std::unique_lock lock(mutex);
            ++generation;
            jobs.clear();
            idle.wait(lock, [this] { return busy == 0; });
            done.clear();
            outstanding = 0;
        }

    private:
        struct Job
        {
            Displacement* d;
            ReliefView    view;
            uint64_t      generation;
        };
        void Run()
        {
            for (;;)
            {
                std::unique_lock lock(mutex);
                wake.wait(lock, [this] { return !jobs.empty(); });
                const Job job = jobs.front();
                jobs.pop_front();
                ++busy;
                lock.unlock();
                Done result{ job.d, {} };
                EvaluateRelief(*job.d, job.view, result.plan);
                lock.lock();
                if (job.generation == generation)
                    done.push_back(std::move(result));
                --busy;
                if (busy == 0)
                    idle.notify_all();
            }
        }

        std::mutex mutex;
        std::condition_variable wake, idle;
        std::deque<Job> jobs;
        std::vector<Done> done;
        uint64_t generation = 0;
        uint32_t busy = 0, outstanding = 0;
    };
    ReliefWorkers* reliefWorkers = nullptr;

    // ---- Building

    void RaisePressure(uint64_t frameIndex)
    {
        if (displacePressure >= MaxReliefPressure || frameIndex < displacePressureFrame + ReliefPressureFrames)
            return;
        displacePressure = std::min(displacePressure * 1.25f, MaxReliefPressure);
        displacePressureFrame = frameIndex;
        spdlog::warn("PathTracing: relief memory is full ({} triangles, {} MB of acceleration structures): a step every {:.2f} pixels",
            displacedTriangles, displaceBlasBytes >> 20, DisplacementPixels() * displacePressure);
    }

    void RelaxPressure(uint64_t frameIndex)
    {
        if (displacePressure <= 1.0f || frameIndex < displacePressureFrame + ReliefRelaxFrames ||
            displaceVertexRanges.used > DisplacedVertices / 2 || displaceIndexRanges.used > DisplacedIndices / 2 ||
            displaceBlasBytes > MaxDisplaceBlasBytes / 2)
            return;
        displacePressure = std::max(1.0f, displacePressure / 1.25f);
        displacePressureFrame = frameIndex;
        spdlog::info("PathTracing: relief memory has room again: a step every {:.2f} pixels", DisplacementPixels() * displacePressure);
    }

    enum class BuildResult { Built, NoRoom, Later, Failed };

    // Refines and displaces the mesh at its evaluated levels into new ranges; its old ones are given up once the frames
    // in flight are done with them
    BuildResult BuildDisplacement(List* list, Displacement& d, const Instance& inst, uint64_t frameIndex)
    {
        const ReliefView& view = d.planned;
        const uint32_t triangles = d.base.indexCount / 3;
        if (d.patches == 0)
            return BuildResult::Failed;
        if (d.levelVertices > DisplacedVertices || d.levelTriangles * 3 > DisplacedIndices)
            return BuildResult::NoRoom;
        const auto outVertices = static_cast<uint32_t>(d.levelVertices), outTriangles = static_cast<uint32_t>(d.levelTriangles);
        Buffer& upload = displaceUpload[Slot()];
        const uint64_t at = Align(displaceUploadUsed, 256), recordBytes = DisplaceRecordsHeader + d.records.size() * 4ull;
        if (!upload.mapped || at + recordBytes > upload.size)
            return BuildResult::Later;
        uint32_t vertexFirst = 0, indexFirst = 0;
        if (!displaceVertexRanges.Allocate(outVertices, vertexFirst))
            return BuildResult::NoRoom;
        if (!displaceIndexRanges.Allocate(outTriangles * 3, indexFirst))
        {
            displaceVertexRanges.Free(vertexFirst, outVertices);
            return BuildResult::NoRoom;
        }

        DisplaceConstants c = DisplaceSetup(d, inst);
        c.cameraCount = view.count;
        c.lodScale = static_cast<float>(d.texelsPerUnit / view.stepsPerUnit);
        uint32_t entries = 64;
        while (entries < triangles * 6)
            entries <<= 1;
        c.edgeMask = c.cornerMask = entries - 1;
        c.cornerOffset = entries * 4;
        c.flagsOffset = entries * 8;
        c.outVertex = DisplaceVertexBase + vertexFirst;
        c.outIndex = DisplaceIndexBase + indexFirst;
        c.totalVertices = outVertices;
        c.totalTriangles = outTriangles;
        c.patches = d.patches;

        // Its acceleration structure first: when that memory is full, the steps are made coarser
        Geometry geometry{ c.outVertex, outVertices, c.outIndex, outTriangles * 3, 0 };
        displaceBlasFull = false;
        if (!QueueBlas(geometry, false, true))
        {
            displaceVertexRanges.Free(vertexFirst, outVertices);
            displaceIndexRanges.Free(indexFirst, outTriangles * 3);
            return displaceBlasFull ? BuildResult::NoRoom : BuildResult::Failed;
        }
        const BlasRange blas = std::exchange(displaceBlasNew, BlasRange{});

        // The cameras, then the patches
        uint8_t* out = upload.mapped + at;
        float header[DisplaceRecordsHeader / 4]{};
        for (uint32_t i = 0; i < view.count; ++i)
        {
            header[i * 4 + 0] = view.cameras[i].x;
            header[i * 4 + 1] = view.cameras[i].y;
            header[i * 4 + 2] = view.cameras[i].z;
            header[i * 4 + 3] = view.drawn[i] ? 1.0f : static_cast<float>(1.0 / ReliefOffViewPixels);
            header[16 + i * 4 + 0] = view.forward[i].x;
            header[16 + i * 4 + 1] = view.forward[i].y;
            header[16 + i * 4 + 2] = view.forward[i].z;
            header[16 + i * 4 + 3] = static_cast<float>(std::cos(std::min(view.cone, 3.14159265358979)));
        }
        std::memcpy(out, header, sizeof(header));
        std::memcpy(out + DisplaceRecordsHeader, d.records.data(), d.records.size() * 4);
        displaceUploadUsed = at + recordBytes;
        list->SetComputeRootShaderResourceView(5, upload.Va() + at);

        DisplaceDispatch(list, DisplacePass::Clear, c, 2ull * entries + triangles);
        DisplaceDispatch(list, DisplacePass::Insert, c, triangles * 3ull);
        DisplaceDispatch(list, DisplacePass::Classify, c, triangles * 3ull);
        DisplaceDispatch(list, DisplacePass::Corners, c, triangles);
        DisplaceDispatch(list, DisplacePass::Displace, c, std::max(outVertices, outTriangles));

        if (d.geometry.blas)
        {
            displaceRetired.push_back({ frameIndex + FramesInFlight, d.vertexFirst, d.geometry.vertexCount, d.indexFirst, d.geometry.indexCount, d.blas });
            displacedTriangles -= d.geometry.indexCount / 3;
            --displacedMeshes;
        }
        d.geometry = geometry;
        d.blas = blas;
        d.vertexFirst = vertexFirst;
        d.indexFirst = indexFirst;
        d.builtRecords = d.records;
        d.builtSerial = d.planSerial;
        ++displacedMeshes;
        displacedTriangles += outTriangles;
        spdlog::debug("PathTracing: displaced {}: {} triangles, {} patches -> {}, relief {:.2f} to {:.2f}, {} cameras, nearest {:.0f} units",
            d.materialName, triangles, d.patches, outTriangles, -d.bias, d.scale - d.bias, d.cameraCount, d.cameraDistance[0]);
        return BuildResult::Built;
    }

    // This frame's camera in the instance's object space, kept when it is among the mesh's nearest
    void AddReliefCamera(Displacement& d, const Instance& inst, const Float3& camera, const Float3& forward, bool drawn)
    {
        Float3 local = camera, localForward = forward;
        if (!InWorldSpace(inst.localToWorld))
        {
            Float4x4 toObject;
            if (!InverseAffine(inst.localToWorld, toObject))
                return;
            local = TransformPoint(camera, toObject);
            const Float3 f{ forward.x * toObject.m[0][0] + forward.y * toObject.m[1][0] + forward.z * toObject.m[2][0],
                            forward.x * toObject.m[0][1] + forward.y * toObject.m[1][1] + forward.z * toObject.m[2][1],
                            forward.x * toObject.m[0][2] + forward.y * toObject.m[1][2] + forward.z * toObject.m[2][2] };
            const float lengthSq = RLengthSq(f);
            if (!(lengthSq > 0.0f))
                return;
            localForward = RScale(f, 1.0f / std::sqrt(lengthSq));
        }
        // Kept in the order of the detail they ask for: distance, out of view ReliefOffViewPixels times as far
        const auto key = [&](uint32_t i) { return d.cameraDistance[i] * (d.cameraDrawn[i] ? 1.0f : static_cast<float>(ReliefOffViewPixels)); };
        const auto remove = [&](uint32_t at)
        {
            for (uint32_t i = at; i + 1 < d.cameraCount; ++i)
            {
                d.cameras[i] = d.cameras[i + 1];
                d.cameraForward[i] = d.cameraForward[i + 1];
                d.cameraDistance[i] = d.cameraDistance[i + 1];
                d.cameraDrawn[i] = d.cameraDrawn[i + 1];
            }
            --d.cameraCount;
        };
        for (uint32_t i = 0; i < d.cameraCount; ++i)
            if (RLengthSq(RSub(d.cameras[i], local)) == 0.0f)
            {
                // The same instance again (drawn and remembered): drawn if either says so
                if (d.cameraDrawn[i] || !drawn)
                    return;
                remove(i);
                break;
            }
        const float distance = BoxDistance(local, d.boundsMin, d.boundsMax);
        const float mine = distance * (drawn ? 1.0f : static_cast<float>(ReliefOffViewPixels));
        uint32_t at = 0;
        while (at < d.cameraCount && key(at) <= mine)
            ++at;
        if (at == MaxReliefCameras)
            return;
        const uint32_t last = std::min(d.cameraCount, MaxReliefCameras - 1);
        for (uint32_t i = last; i > at; --i)
        {
            d.cameras[i] = d.cameras[i - 1];
            d.cameraForward[i] = d.cameraForward[i - 1];
            d.cameraDistance[i] = d.cameraDistance[i - 1];
            d.cameraDrawn[i] = d.cameraDrawn[i - 1];
        }
        d.cameras[at] = local;
        d.cameraForward[at] = localForward;
        d.cameraDistance[at] = distance;
        d.cameraDrawn[at] = drawn;
        d.cameraCount = std::min(d.cameraCount + 1, MaxReliefCameras);
    }

    // Before FlushBuilds: reads new meshes back, works out levels for the camera, builds the meshes whose levels moved. The
    // arenas hold this frame's gathers.
    void UpdateDisplacements(List* list, const Frame& frame, const std::vector<Instance>& instances)
    {
        if (!DisplacementEnabled() || !displaceScratch.resource)
            return;
        const uint64_t frameIndex = frame.index;
        std::erase_if(displaceRetired, [&](const RetiredRelief& r)
        {
            if (r.frame > frameIndex)
                return false;
            displaceVertexRanges.Free(r.vertexFirst, r.vertexCount);
            displaceIndexRanges.Free(r.indexFirst, r.indexCount);
            FreeDisplaceBlas(r.blas);
            return true;
        });

        // The view direction: view space z in world space (the engine's WorldToCamera, row vectors), towards the side its
        // projection puts in front (w = z * m[2][3])
        const auto& toView = frame.camera.worldToView.m;
        const float facing = frame.camera.viewToClip.m[2][3] < 0.0f ? -1.0f : 1.0f;
        Float3 forward{ toView[0][2] * facing, toView[1][2] * facing, toView[2][2] * facing };
        const float forwardSq = RLengthSq(forward);
        const bool haveCamera = frame.camera.valid && forwardSq > 0.0f;
        if (haveCamera)
            forward = RScale(forward, 1.0f / std::sqrt(forwardSq));
        const Float3 camera = frame.camera.position;
        const size_t readsBefore = displaceReads[Slot()].size();
        const auto visit = [&](const Instance& inst, bool drawn)
        {
            if (!Displaceable(inst))
            {
                LogNotDisplaced(inst);
                return;
            }
            const uint64_t key = DisplaceKey(inst);
            reliefInstances[inst.instanceKey] = key;
            const auto [it, fresh] = displacements.try_emplace(key);
            Displacement& d = it->second;
            if (fresh)
            {
                d.base = inst.geometry;
                d.materialName = inst.materialName;
                d.firstSeen = frameIndex;
                d.parallax = inst.parallax;
                d.rowU = inst.normalUvRowU;
                d.rowV = inst.normalUvRowV;
                return;
            }
            if (d.state == DisplaceState::Waiting && frameIndex > d.firstSeen)
                RequestRead(list, d, key, inst);
            if (d.state != DisplaceState::Ready || !haveCamera)
                return;
            if (d.seenFrame != frameIndex)
            {
                d.seenFrame = frameIndex;
                d.cameraCount = 0;
                d.instance = &inst;
            }
            AddReliefCamera(d, inst, camera, forward, drawn);
        };
        for (const auto& inst : instances)
            visit(inst, true);
        for (const auto& inst : worldInstances)
            visit(inst, inst.lastSeenFrame != 0 && inst.lastSeenFrame + ReliefDrawnFrames >= frameIndex);
        if (displaceReads[Slot()].size() != readsBefore)
            ClearDisplaceReads();

        // Steps per object unit at distance 1: the traced image's pixels per unit there, over the pixels per step
        const double height = RenderHeight() ? RenderHeight() : frame.camera.height;
        const double focalPixels = frame.camera.viewToClip.m[1][1] * height * 0.5;
        if (!haveCamera || !(focalPixels > 0.0))
            return;
        RelaxPressure(frameIndex);
        const double stepsPerUnit = focalPixels / (DisplacementPixels() * displacePressure);
        // From the view direction to the view's corners, and a margin
        const auto& toClip = frame.camera.viewToClip.m;
        const double tanX = toClip[0][0] > 0.0f ? 1.0 / toClip[0][0] : 1.0, tanY = 1.0 / toClip[1][1];
        const double cone = std::atan(std::sqrt(tanX * tanX + tanY * tanY)) + ReliefViewMargin;

        // The plans the relief threads finished
        if (!reliefWorkers)
            reliefWorkers = new ReliefWorkers();
        for (auto& done : reliefWorkers->Take())
        {
            Displacement& d = *done.d;
            d.planning = false;
            d.planned = d.asked;
            d.records = std::move(done.plan.records);
            d.patches = done.plan.patches;
            d.levelVertices = done.plan.levelVertices;
            d.levelTriangles = done.plan.levelTriangles;
            ++d.planSerial;
            if (done.plan.capped && !d.patchesCapped)
            {
                d.patchesCapped = true;
                spdlog::warn("PathTracing: {} needs more than {} patches of relief; the rest are coarser", d.materialName, MaxReliefPatches);
            }
        }

        std::vector<Displacement*> live;
        for (auto& [key, d] : displacements)
            if (d.state == DisplaceState::Ready && d.seenFrame == frameIndex && d.cameraCount > 0)
                live.push_back(&d);

        // Plans asked for: meshes without one first, then the least recently asked, while the relief threads have room; a mesh
        // the camera has hardly moved or turned against, whose instances the game draws as before, keeps its own
        std::sort(live.begin(), live.end(), [](const Displacement* a, const Displacement* b)
        {
            const bool aNone = a->asked.count == 0, bNone = b->asked.count == 0;
            if (aNone != bNone)
                return aNone;
            return a->askedFrame != b->askedFrame ? a->askedFrame < b->askedFrame : a->cameraDistance[0] < b->cameraDistance[0];
        });
        uint32_t room = MaxReliefJobs - std::min(reliefWorkers->Outstanding(), MaxReliefJobs);
        for (Displacement* d : live)
        {
            if (room == 0)
                break;
            if (d->planning)
                continue;
            ReliefView view;
            view.count = d->cameraCount;
            for (uint32_t i = 0; i < d->cameraCount; ++i)
            {
                view.cameras[i] = d->cameras[i];
                view.forward[i] = d->cameraForward[i];
                view.drawn[i] = d->cameraDrawn[i];
            }
            view.stepsPerUnit = stepsPerUnit;
            view.cone = cone;
            view.pressure = displacePressure;
            const ReliefView& asked = d->asked;
            const float moved = std::sqrt(RLengthSq(RSub(view.cameras[0], asked.cameras[0])));
            const bool same = asked.count > 0 && asked.pressure == view.pressure &&
                moved < ReliefMoveFraction * std::max(d->cameraDistance[0], ReliefMoveFloor) &&
                RDot(view.forward[0], asked.forward[0]) >= ReliefTurnCos && view.DrawnBits() == asked.DrawnBits();
            if (same)
                continue;
            d->asked = view;
            d->askedFrame = frameIndex;
            d->planning = true;
            reliefWorkers->Ask(d, view);
            --room;
        }

        // Builds: meshes without relief yet, then those whose levels moved, the nearest first
        std::vector<Displacement*> changed;
        for (Displacement* d : live)
        {
            if (d->records.empty() || d->planned.pressure != displacePressure || d->planSerial == d->builtSerial)
                continue;
            if (d->records == d->builtRecords)
                d->builtSerial = d->planSerial;   // worked out again to the same
            else
                changed.push_back(d);
        }
        std::sort(changed.begin(), changed.end(), [](const Displacement* a, const Displacement* b)
        {
            const bool aNew = a->geometry.blas == 0, bNew = b->geometry.blas == 0;
            return aNew != bNew ? aNew : a->cameraDistance[0] < b->cameraDistance[0];
        });
        bool bound = false;
        uint32_t builds = 0;
        uint64_t built = 0;
        for (Displacement* d : changed)
        {
            if (builds == MaxDisplaceBuilds || (builds > 0 && built + d->levelTriangles > ReliefBuildTriangles))
                break;
            if (!bound)
            {
                bound = true;
                Transition(list, vertexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                Transition(list, indexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                UavBarrier(list);
                list->SetComputeRootSignature(DisplaceRootSignature());
                list->SetComputeRootUnorderedAccessView(1, vertexArena.Va());
                list->SetComputeRootUnorderedAccessView(2, indexArena.Va());
                list->SetComputeRootUnorderedAccessView(3, displaceScratch.Va());
                list->SetComputeRootDescriptorTable(4, GpuHandle(TextureBase));
            }
            const BuildResult result = BuildDisplacement(list, *d, *d->instance, frameIndex);
            if (result == BuildResult::Built)
            {
                ++builds;
                built += d->levelTriangles;
                continue;
            }
            if (result == BuildResult::NoRoom)
                RaisePressure(frameIndex);
            else if (result == BuildResult::Failed)
            {
                d->state = DisplaceState::Skipped;
                spdlog::warn("PathTracing: {} keeps its parallax: its relief could not be built", d->materialName);
            }
            break;
        }

        displaceBuildsLogged += builds;
        displaceBuiltLogged += built;
        if (builds > 0 && ((changed.size() == builds && frameIndex >= displaceLogFrame + 60) || frameIndex >= displaceLogFrame + 600))
        {
            spdlog::info("PathTracing: relief of {} meshes, {} triangles, {} MB of acceleration structures, {} MB of meshes, a step "
                         "every {:.2f} pixels; {} builds of {} triangles since the last",
                displacedMeshes, displacedTriangles, displaceBlasBytes >> 20,
                (static_cast<uint64_t>(displaceVertexRanges.used) * VertexStride + static_cast<uint64_t>(displaceIndexRanges.used) * 4) >> 20,
                DisplacementPixels() * displacePressure, displaceBuildsLogged, displaceBuiltLogged);
            displaceLogFrame = frameIndex;
            displaceBuildsLogged = 0;
            displaceBuiltLogged = 0;
        }
    }

    // ---- The relief in the raster layers (pt::Raster::FindRelief, relief_copy.hlsl)
    // The game's passes repeated into the raster layers draw a surface with real relief as its displaced mesh, so that the
    // layers show it where the rays meet it. D3D9On12 lends no vertex buffers to D3D12, not even ours, so the mesh is copied
    // on the GPU in the vertex layout the game draws it with (relief_copy.hlsl), read back, up to ReliefCopyBytes a frame,
    // and once all of it is in, written into new D3D9 buffers of its own in one Lock each: D3D9On12 waits for the GPU to
    // finish with a buffer before it lets the CPU write it, and dynamic buffers, written without waiting, are read by the
    // GPU from system memory. The indices are made on the CPU from the build's patches. A copy follows its mesh's builds a
    // few frames behind. Until its first is in, the passes draw the flat mesh with the game's parallax, and the path tracer
    // does not take the layers' surface on it (INST_FLAG_RELIEF_RASTER).
    // A 32-bit process: the readbacks are mapped only while read, the patches go in the builds' upload (displaceUpload)
    constexpr uint64_t ReliefCopyBytes       = 4ull << 20;    // per frame: copied and read back
    constexpr uint64_t MaxReliefStagedBytes  = 96ull << 20;   // copies read back and not yet written, in the process's memory
    constexpr uint64_t MaxReliefBufferBytes  = 1ull << 30;    // D3D9 buffers of all copies: drawn, and given up not yet freed
    constexpr uint64_t ReliefCopyIdleFrames  = 300;           // a copy the game has not drawn with for this long is let go
    constexpr uint64_t ReliefRetireFrames    = FramesInFlight + 2;   // a copy given up is kept while frames may draw it
    constexpr uint32_t MaxReliefElements     = 16;            // relief_copy.hlsl MAX_ELEMENTS
    constexpr uint32_t ReliefStreams         = Raster::ReliefStreams;

    struct ReliefCopyConstants
    {
        uint32_t outVertex, baseVertex, baseIndex, patches, first, count, gameFirst, elementCount, stamp, stampOffset, pad0, pad1;
        uint32_t elements[MaxReliefElements];
        uint32_t srcOffset[4], stride[4], srcLimit[4], outOffset[4];
    };
    static_assert(sizeof(ReliefCopyConstants) == 44 * 4);
    static_assert(ReliefStreams == 4);

    uint64_t reliefBufferBytes = 0;   // MaxReliefBufferBytes
    uint64_t reliefStagedBytes = 0;   // MaxReliefStagedBytes
    double   reliefCreateMs = 0, reliefLockMs = 0, reliefWriteMs = 0, reliefLongestMs = 0;   // since the last summary
    uint64_t reliefWriteBytes = 0;
    uint32_t reliefLocksBusy = 0;     // locks D3D9 turned away, the GPU not done with the buffer
    uint64_t reliefFillFrames = 0;    // frames the copies made waited for their buffers
    bool     reliefFullLogged = false;

    double Milliseconds(const LARGE_INTEGER& from, const LARGE_INTEGER& to)
    {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return 1000.0 * static_cast<double>(to.QuadPart - from.QuadPart) / static_cast<double>(frequency.QuadPart);
    }

    // A copy's D3D9 buffers: its streams and its indices
    struct ReliefBuffers
    {
        IDirect3DVertexBuffer9* vertices[ReliefStreams]{};
        IDirect3DIndexBuffer9*  indices = nullptr;
        uint64_t                bytes = 0;

        void Release()
        {
            for (auto*& buffer : vertices)
                Drop(buffer);
            Drop(indices);
            reliefBufferBytes -= bytes;
            bytes = 0;
        }
    };
    std::vector<std::pair<uint64_t, ReliefBuffers>> reliefRetired;   // free from that frame (reliefEpoch) on

    // A new buffer for a copy, written by FillReliefBuffer
    template <typename Buffer9>
    Buffer9* NewReliefBuffer(IDirect3DDevice9* d3d9, uint64_t size, ReliefBuffers& owner)
    {
        if (size == 0 || size > UINT32_MAX)
            return nullptr;
        if (reliefBufferBytes + size > MaxReliefBufferBytes)
        {
            if (!std::exchange(reliefFullLogged, true))
                spdlog::warn("PathTracing: relief copies are full ({} MB of D3D9 buffers); further ones keep their flat mesh",
                    reliefBufferBytes >> 20);
            return nullptr;
        }
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
        Buffer9* buffer = nullptr;
        HRESULT hr;
        if constexpr (std::is_same_v<Buffer9, IDirect3DIndexBuffer9>)
            hr = d3d9->CreateIndexBuffer(static_cast<UINT>(size), D3DUSAGE_WRITEONLY, D3DFMT_INDEX32, D3DPOOL_DEFAULT, &buffer, nullptr);
        else
            hr = d3d9->CreateVertexBuffer(static_cast<UINT>(size), D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &buffer, nullptr);
        QueryPerformanceCounter(&t1);
        reliefCreateMs += Milliseconds(t0, t1);
        if (FAILED(hr) || !buffer)
        {
            spdlog::warn("PathTracing: a D3D9 buffer of {} KB for a relief copy failed ({:08X})", size >> 10, static_cast<uint32_t>(hr));
            Drop(buffer);
            return nullptr;
        }
        reliefBufferBytes += size;
        owner.bytes += size;
        return buffer;
    }

    // D3D9On12 makes a Lock of a buffer in the default pool wait for the GPU, a new buffer's too, for up to a frame. A Lock
    // that does not wait is tried instead, each frame, until D3D9 lets it through. A buffer still turned away after
    // ReliefFillWaitFrames is written waiting.
    constexpr uint64_t ReliefFillWaitFrames = 60;
    enum class ReliefFill { Done, Busy, Failed };

    template <typename Buffer9>
    ReliefFill FillReliefBuffer(Buffer9* buffer, const void* data, uint64_t size, bool wait)
    {
        LARGE_INTEGER t0, t1, t2;
        QueryPerformanceCounter(&t0);
        void* mapped = nullptr;
        const HRESULT hr = buffer->Lock(0, 0, &mapped, wait ? 0 : D3DLOCK_DONOTWAIT);
        QueryPerformanceCounter(&t1);
        reliefLockMs += Milliseconds(t0, t1);
        if (hr == D3DERR_WASSTILLDRAWING)
        {
            ++reliefLocksBusy;
            return ReliefFill::Busy;
        }
        if (FAILED(hr) || !mapped)
        {
            spdlog::warn("PathTracing: a D3D9 buffer of {} KB for a relief copy cannot be written ({:08X})", size >> 10,
                static_cast<uint32_t>(hr));
            return ReliefFill::Failed;
        }
        std::memcpy(mapped, data, static_cast<size_t>(size));
        buffer->Unlock();
        QueryPerformanceCounter(&t2);
        reliefWriteMs += Milliseconds(t0, t2);
        reliefLongestMs = std::max(reliefLongestMs, Milliseconds(t0, t2));
        reliefWriteBytes += size;
        return ReliefFill::Done;
    }

    // A vertex declaration of the game's as relief_copy.hlsl reads it
    struct ReliefLayout
    {
        bool     usable = false;
        uint32_t streams = 0;   // a bit per stream it reads
        uint32_t elements[MaxReliefElements]{};
        uint32_t elementCount = 0;
        uint64_t hash = 0;
    };
    std::unordered_map<IDirect3DVertexDeclaration9*, ReliefLayout> reliefLayouts;

    const ReliefLayout& DescribeRelief(IDirect3DVertexDeclaration9* declaration)
    {
        auto [it, fresh] = reliefLayouts.try_emplace(declaration);
        ReliefLayout& layout = it->second;
        if (!fresh)
            return layout;
        D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
        UINT count = 0;
        if (FAILED(declaration->GetDeclaration(elements, &count)))
            return layout;
        bool position = false, usable = true;
        for (UINT i = 0; i < count && elements[i].Stream != 0xFF; ++i)
        {
            const auto& e = elements[i];
            if (e.Type == D3DDECLTYPE_UNUSED)
                continue;
            if (e.Stream >= ReliefStreams || e.Type > D3DDECLTYPE_FLOAT16_4 || e.Offset % 4 != 0 || e.Offset > 0xFFF ||
                e.Method != D3DDECLMETHOD_DEFAULT || layout.elementCount == MaxReliefElements)
            {
                usable = false;
                break;
            }
            uint32_t packed = e.Offset | (static_cast<uint32_t>(e.Stream) << 12) | (static_cast<uint32_t>(e.Type) << 16);
            if (e.Usage == D3DDECLUSAGE_POSITION && e.UsageIndex == 0)
            {
                if (e.Type != D3DDECLTYPE_FLOAT3 && e.Type != D3DDECLTYPE_FLOAT4)
                {
                    usable = false;
                    break;
                }
                packed |= 0x80000000u;
                position = true;
            }
            layout.elements[layout.elementCount++] = packed;
            layout.streams |= 1u << e.Stream;
        }
        layout.usable = usable && position;
        uint64_t h = 1469598103934665603ull;
        for (uint32_t i = 0; i < layout.elementCount; ++i)
            h = (h ^ layout.elements[i]) * 1099511628211ull;
        layout.hash = h;
        return layout;
    }

    // A displaced mesh in one vertex layout of the game's: the buffers the passes draw, and the build it is being brought
    // up to
    struct ReliefCopy
    {
        uint64_t displaceKey = 0;
        uint32_t gameFirst = 0;                      // the game's vertex of the mesh's vertex 0
        IDirect3DVertexBuffer9* sources[ReliefStreams]{};   // the game's, referenced
        uint32_t strides[ReliefStreams]{};
        ReliefLayout layout;
        bool     unusable = false;
        uint64_t usedEpoch = 0;                      // the raster layers' last frame that asked for it
        ReliefBuffers drawn;
        uint32_t vertices = 0, triangles = 0;        // 0: no copy yet
        uint64_t serial = 0;                         // the build of its mesh it copies (Displacement::builtSerial)
        bool     pending = false;                    // a newer build under way:
        uint64_t pendingSerial = 0;
        uint32_t pendingCount = 0, pendingTriangles = 0;
        uint32_t recorded = 0, written = 0;          // its vertices copied on the GPU, read back
        std::vector<uint8_t>  staged[ReliefStreams];
        std::vector<uint32_t> stagedIndices;
        ReliefBuffers filling;                       // all of it read back, into these (FillCopy):
        uint32_t fillMask = 0;                       // a bit per stream not yet written, bit ReliefStreams the indices
        uint64_t fillSince = 0;                      // reliefEpoch they were made
    };
    std::unordered_map<uint64_t, ReliefCopy> reliefCopies;

    // A frame's copy of part of a mesh, read back when its slot comes round
    struct ReliefChunk
    {
        uint64_t copyKey, serial;
        uint32_t first, count;
        uint64_t offsets[ReliefStreams];   // in the slot's readback
        uint64_t stampOffset;
        uint32_t stamp;
    };
    std::vector<ReliefChunk> reliefChunks[FramesInFlight];
    Buffer reliefStaging, reliefReadback[FramesInFlight];
    uint64_t reliefEpoch = 1;          // frames of the raster layers: those drawn before this frame's SceneBuild
    uint64_t reliefRasterEpoch = 0;    // the one SceneBuild reads (WriteInstance)
    uint32_t reliefStamp = 0;
    uint32_t reliefCopiesMade = 0;     // since the last summary
    uint64_t reliefCopiedVertices = 0;
    uint64_t reliefLogEpoch = 0;

    void FreeCopyPending(ReliefCopy& c)
    {
        for (auto& staged : c.staged)
        {
            reliefStagedBytes -= staged.size();
            std::vector<uint8_t>().swap(staged);
        }
        reliefStagedBytes -= c.stagedIndices.size() * 4;
        std::vector<uint32_t>().swap(c.stagedIndices);
        c.filling.Release();   // never drawn
        c.filling = {};
        c.fillMask = 0;
        c.pending = false;
        c.recorded = c.written = 0;
    }

    void RetireCopyBuffers(ReliefCopy& c)
    {
        if (c.drawn.bytes)
            reliefRetired.emplace_back(reliefEpoch + ReliefRetireFrames, c.drawn);
        c.drawn = {};
        c.vertices = c.triangles = 0;
    }

    void ReleaseCopy(ReliefCopy& c)
    {
        FreeCopyPending(c);
        RetireCopyBuffers(c);
        for (auto*& source : c.sources)
            Drop(source);
    }

    // The build's triangles as displace.hlsl DisplaceTriangle makes them (their order aside), each wound as the mesh's
    // triangle it lies in, which the game's culling expects
    bool ReliefIndices(const std::vector<uint32_t>& records, uint32_t triangles, std::vector<uint32_t>& out)
    {
        out.clear();
        out.reserve(static_cast<size_t>(triangles) * 3);
        for (size_t p = 0; p + DisplaceRecordWords <= records.size(); p += DisplaceRecordWords)
        {
            const uint32_t* r = records.data() + p;
            const uint32_t level = 1u << (r[2] & 31u), firstVertex = r[0];
            Float3 w[3];
            std::memcpy(&w[0], r + 4, sizeof(Float3));
            std::memcpy(&w[1], r + 8, sizeof(Float3));
            std::memcpy(&w[2], r + 12, sizeof(Float3));
            const float det = w[0].x * (w[1].y * w[2].z - w[1].z * w[2].y) - w[0].y * (w[1].x * w[2].z - w[1].z * w[2].x) +
                              w[0].z * (w[1].x * w[2].y - w[1].y * w[2].x);
            const bool flip = det < 0.0f;
            const auto row = [level](uint32_t a) { return a * (level + 1u) - (a * (a - 1u)) / 2u; };
            const auto add = [&](uint32_t a, uint32_t b, uint32_t c)
            {
                out.push_back(firstVertex + a);
                out.push_back(firstVertex + (flip ? c : b));
                out.push_back(firstVertex + (flip ? b : c));
            };
            for (uint32_t a = 0; a < level; ++a)
                for (uint32_t u = 0; u < level - a; ++u)
                {
                    add(row(a) + u, row(a + 1) + u, row(a) + u + 1);
                    if (u + 1 < level - a)
                        add(row(a + 1) + u, row(a + 1) + u + 1, row(a) + u + 1);
                }
        }
        return out.size() == static_cast<size_t>(triangles) * 3;
    }

    // The mesh's current build to be copied: room for it read back, its indices
    bool StartCopy(ReliefCopy& c, const Displacement& d)
    {
        const uint32_t vertices = d.geometry.vertexCount, triangles = d.geometry.indexCount / 3;
        uint64_t bytes = triangles * 12ull;
        for (uint32_t s = 0; s < ReliefStreams; ++s)
            if (c.layout.streams & (1u << s))
                bytes += static_cast<uint64_t>(vertices) * c.strides[s];
        if (reliefStagedBytes + bytes > MaxReliefStagedBytes)
            return false;   // a later frame, once others are in
        try
        {
            if (!ReliefIndices(d.builtRecords, triangles, c.stagedIndices))
            {
                spdlog::warn("PathTracing: the relief copy of {} found {} indices for {} triangles; it keeps its flat mesh",
                    d.materialName, c.stagedIndices.size(), triangles);
                std::vector<uint32_t>().swap(c.stagedIndices);
                c.unusable = true;
                return false;
            }
            for (uint32_t s = 0; s < ReliefStreams; ++s)
                if (c.layout.streams & (1u << s))
                    c.staged[s].resize(static_cast<size_t>(vertices) * c.strides[s]);
        }
        catch (const std::bad_alloc&)
        {
            for (auto& staged : c.staged)
                std::vector<uint8_t>().swap(staged);
            std::vector<uint32_t>().swap(c.stagedIndices);
            return false;
        }
        reliefStagedBytes += bytes;
        c.pending = true;
        c.pendingSerial = d.builtSerial;
        c.pendingCount = vertices;
        c.pendingTriangles = triangles;
        c.recorded = c.written = 0;
        return true;
    }

    // The build's buffers written as D3D9 lets them be; once all are, the passes draw them from the next frame on
    void FillCopy(ReliefCopy& c)
    {
        const bool wait = reliefEpoch >= c.fillSince + ReliefFillWaitFrames;
        for (uint32_t s = 0; s <= ReliefStreams; ++s)
        {
            if (!(c.fillMask & (1u << s)))
                continue;
            const ReliefFill fill = s < ReliefStreams
                ? FillReliefBuffer(c.filling.vertices[s], c.staged[s].data(), c.staged[s].size(), wait)
                : FillReliefBuffer(c.filling.indices, c.stagedIndices.data(), c.stagedIndices.size() * 4ull, wait);
            if (fill == ReliefFill::Failed)
            {
                FreeCopyPending(c);
                return;
            }
            if (fill == ReliefFill::Done)
                c.fillMask &= ~(1u << s);
        }
        if (c.fillMask)
            return;
        const ReliefBuffers made = std::exchange(c.filling, {});
        const uint32_t vertices = c.pendingCount, triangles = c.pendingTriangles;
        const uint64_t serial = c.pendingSerial;
        reliefFillFrames += reliefEpoch - c.fillSince;
        FreeCopyPending(c);
        RetireCopyBuffers(c);
        c.drawn = made;
        c.vertices = vertices;
        c.triangles = triangles;
        c.serial = serial;
        ++reliefCopiesMade;
        reliefCopiedVertices += vertices;
    }

    // All of the build read back: buffers for it
    void InstallCopy(IDirect3DDevice9* d3d9, ReliefCopy& c)
    {
        bool ok = true;
        for (uint32_t s = 0; s < ReliefStreams && ok; ++s)
            if (c.layout.streams & (1u << s))
            {
                ok = (c.filling.vertices[s] = NewReliefBuffer<IDirect3DVertexBuffer9>(d3d9, c.staged[s].size(), c.filling)) != nullptr;
                c.fillMask |= 1u << s;
            }
        ok = ok && (c.filling.indices = NewReliefBuffer<IDirect3DIndexBuffer9>(d3d9, c.stagedIndices.size() * 4ull, c.filling)) != nullptr;
        c.fillMask |= 1u << ReliefStreams;
        if (!ok)
        {
            FreeCopyPending(c);
            return;
        }
        c.fillSince = reliefEpoch;
        FillCopy(c);
    }

    // The slot's fence has passed: its chunks are in. A chunk whose frame was never submitted lacks its stamp, and its copy
    // starts again.
    void ReadReliefChunks(IDirect3DDevice9* d3d9)
    {
        auto& chunks = reliefChunks[Slot()];
        if (chunks.empty())
            return;
        uint64_t end = 0;
        for (const auto& chunk : chunks)
            end = std::max(end, chunk.stampOffset + 4);
        Buffer& readback = reliefReadback[Slot()];
        void* mapped = nullptr;
        const D3D12_RANGE range{ 0, static_cast<SIZE_T>(end) };
        const bool ok = SUCCEEDED(readback.resource->Map(0, &range, &mapped)) && mapped;
        const auto* bytes = static_cast<const uint8_t*>(mapped);
        std::vector<ReliefCopy*> complete;
        for (const auto& chunk : chunks)
        {
            const auto it = reliefCopies.find(chunk.copyKey);
            if (it == reliefCopies.end() || !it->second.pending || it->second.pendingSerial != chunk.serial)
                continue;
            ReliefCopy& c = it->second;
            uint32_t stamp = 0;
            if (ok)
                std::memcpy(&stamp, bytes + chunk.stampOffset, sizeof(stamp));
            if (!ok || stamp != chunk.stamp)
            {
                FreeCopyPending(c);
                continue;
            }
            for (uint32_t s = 0; s < ReliefStreams; ++s)
                if (c.layout.streams & (1u << s))
                    std::memcpy(c.staged[s].data() + static_cast<size_t>(chunk.first) * c.strides[s], bytes + chunk.offsets[s],
                        static_cast<size_t>(chunk.count) * c.strides[s]);
            c.written += chunk.count;
            if (c.written == c.pendingCount)
                complete.push_back(&c);
        }
        if (ok)
        {
            const D3D12_RANGE none{ 0, 0 };
            readback.resource->Unmap(0, &none);
        }
        chunks.clear();
        for (ReliefCopy* c : complete)
            InstallCopy(d3d9, *c);
    }

    // After UpdateDisplacements: the copies the raster layers asked for brought up to their meshes' builds, as far as this
    // frame's ReliefCopyBytes go, those without one first
    void UpdateReliefCopies(List* list, Unwrapper& unwrapper, IDirect3DDevice9* d3d9)
    {
        reliefRasterEpoch = reliefEpoch++;
        if (!DisplacementEnabled() || !d3d9 || !reliefStaging.resource)
            return;
        for (auto& [key, c] : reliefCopies)
            if (c.fillMask)
                FillCopy(c);
        ReadReliefChunks(d3d9);
        std::erase_if(reliefRetired, [](auto& retired)
        {
            if (retired.first > reliefEpoch)
                return false;
            retired.second.Release();
            return true;
        });
        std::erase_if(reliefCopies, [](auto& entry)
        {
            if (entry.second.usedEpoch + ReliefCopyIdleFrames >= reliefEpoch)
                return false;
            ReleaseCopy(entry.second);
            return true;
        });

        std::vector<std::pair<uint64_t, ReliefCopy*>> work;
        for (auto& [key, c] : reliefCopies)
        {
            if (c.unusable)
                continue;
            const auto it = displacements.find(c.displaceKey);
            if (it == displacements.end() || it->second.state != DisplaceState::Ready || !it->second.geometry.blas ||
                it->second.builtRecords.empty())
                continue;
            const Displacement& d = it->second;
            if (c.pending && c.pendingSerial != d.builtSerial)
                FreeCopyPending(c);
            if ((!c.pending && c.serial == d.builtSerial && c.vertices > 0) || (c.pending && c.recorded == c.pendingCount))
                continue;
            work.emplace_back(key, &c);
        }
        std::sort(work.begin(), work.end(), [](const auto& a, const auto& b)
        {
            return (a.second->vertices == 0) > (b.second->vertices == 0);
        });

        auto& chunks = reliefChunks[Slot()];
        Buffer& upload = displaceUpload[Slot()];
        uint64_t used = 0;
        bool bound = false;
        for (auto& [key, cp] : work)
        {
            ReliefCopy& c = *cp;
            const Displacement& d = displacements.find(c.displaceKey)->second;
            uint64_t vertexBytes = 0;
            uint32_t streamCount = 0;
            for (uint32_t s = 0; s < ReliefStreams; ++s)
                if (c.layout.streams & (1u << s))
                {
                    vertexBytes += c.strides[s];
                    ++streamCount;
                }
            const uint64_t recordBytes = d.builtRecords.size() * 4ull;
            const uint64_t overhead = 256ull * (streamCount + 1ull);
            const uint64_t at = Align(displaceUploadUsed, 256);
            if (!upload.mapped || used + overhead + vertexBytes > ReliefCopyBytes || at + recordBytes > upload.size)
                break;
            if (!c.pending && !StartCopy(c, d))
                continue;

            // The game's vertices, as the gather reads them
            ReliefCopyConstants k{};
            D3D12_GPU_VIRTUAL_ADDRESS sources[ReliefStreams]{};
            bool readable = true;
            for (uint32_t s = 0; s < ReliefStreams && readable; ++s)
            {
                if (!(c.layout.streams & (1u << s)))
                    continue;
                BufferData data;
                const BufferRange range{ c.gameFirst * c.strides[s], d.base.vertexCount * c.strides[s] };
                readable = GetBuffer(list, unwrapper, c.sources[s], range, data);
                sources[s] = data.va;
                k.srcOffset[s] = 0u - data.base;
                k.stride[s] = c.strides[s];
                k.srcLimit[s] = data.size;
            }
            if (!readable)
            {
                FreeCopyPending(c);
                c.unusable = true;
                spdlog::warn("PathTracing: the game's vertices of {} cannot be read; it keeps its flat mesh in the raster layers", d.materialName);
                continue;
            }

            const uint32_t count = static_cast<uint32_t>(std::min<uint64_t>((ReliefCopyBytes - used - overhead) / vertexBytes,
                c.pendingCount - c.recorded));
            std::memcpy(upload.mapped + at, d.builtRecords.data(), static_cast<size_t>(recordBytes));
            const D3D12_GPU_VIRTUAL_ADDRESS records = upload.Va() + at;
            displaceUploadUsed = at + recordBytes;

            ReliefChunk chunk{ key, c.pendingSerial, c.recorded, count, {}, 0, 0 };
            for (uint32_t s = 0; s < ReliefStreams; ++s)
            {
                if (!(c.layout.streams & (1u << s)))
                    continue;
                chunk.offsets[s] = used;
                k.outOffset[s] = static_cast<uint32_t>(used);
                used = Align(used + static_cast<uint64_t>(count) * c.strides[s], 256);
            }
            chunk.stampOffset = used;
            chunk.stamp = ++reliefStamp ? reliefStamp : ++reliefStamp;
            used += 256;

            k.outVertex = d.geometry.vertexBase;
            k.baseVertex = d.base.vertexBase;
            k.baseIndex = d.base.indexBase;
            k.patches = static_cast<uint32_t>(d.builtRecords.size() / DisplaceRecordWords);
            k.first = c.recorded;
            k.count = count;
            k.gameFirst = c.gameFirst;
            k.elementCount = c.layout.elementCount;
            k.stamp = chunk.stamp;
            k.stampOffset = static_cast<uint32_t>(chunk.stampOffset);
            std::memcpy(k.elements, c.layout.elements, sizeof(k.elements));

            if (!bound)
            {
                bound = true;
                Transition(list, vertexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                Transition(list, indexArena, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                Transition(list, reliefStaging, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                UavBarrier(list);
                list->SetComputeRootSignature(ReliefCopyRootSignature());
                list->SetPipelineState(ReliefCopyPipeline());
                list->SetComputeRootUnorderedAccessView(1, vertexArena.Va());
                list->SetComputeRootUnorderedAccessView(2, indexArena.Va());
                list->SetComputeRootUnorderedAccessView(8, reliefStaging.Va());
            }
            list->SetComputeRoot32BitConstants(0, sizeof(k) / 4, &k, 0);
            list->SetComputeRootShaderResourceView(3, records);
            for (uint32_t s = 0; s < ReliefStreams; ++s)
                list->SetComputeRootShaderResourceView(4 + s, sources[s] ? sources[s] : records);
            list->Dispatch((count + 63) / 64, 1, 1);
            chunks.push_back(chunk);
            c.recorded += count;
        }
        if (used > 0)
        {
            UavBarrier(list);
            Transition(list, reliefStaging, D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(reliefReadback[Slot()].resource, 0, reliefStaging.resource, 0, used);
        }

        if (reliefCopiesMade > 0 && reliefEpoch >= reliefLogEpoch + 300)
        {
            uint32_t drawn = 0, underWay = 0;
            for (const auto& [key, c] : reliefCopies)
            {
                drawn += c.vertices > 0;
                underWay += c.pending;
            }
            spdlog::info("PathTracing: relief in the raster layers: {} copies drawn, {} under way, {} MB of D3D9 buffers; {} copies "
                         "of {} vertices made since the last, {} MB written in {:.1f} ms ({:.1f} creating buffers, {:.1f} in Lock, "
                         "longest {:.1f}); {} locks turned away, {:.1f} frames waited for the buffers",
                drawn, underWay, reliefBufferBytes >> 20, reliefCopiesMade, reliefCopiedVertices, reliefWriteBytes >> 20, reliefWriteMs,
                reliefCreateMs, reliefLockMs, reliefLongestMs, reliefLocksBusy,
                static_cast<double>(reliefFillFrames) / reliefCopiesMade);
            reliefLogEpoch = reliefEpoch;
            reliefCopiesMade = 0;
            reliefCopiedVertices = 0;
            reliefCreateMs = reliefLockMs = reliefWriteMs = reliefLongestMs = 0;
            reliefWriteBytes = 0;
            reliefLocksBusy = 0;
            reliefFillFrames = 0;
        }
    }

    bool InWorldSpace(const Float4x4& transform)
    {
        for (size_t row = 0; row < 4; ++row)
            for (size_t column = 0; column < 4; ++column)
                if (transform.m[row][column] != (row == column ? 1.f : 0.f))
                    return false;
        return true;
    }

    // A remembered mesh an actor places (a swinging lamp) that the game does not draw this frame (out of view) moves on with
    // its actor: from where the actor stood when the game last drew it to where it stands now
    void FollowActors(const Frame& frame)
    {
        if (frame.actorPoses.empty())
            return;
        std::unordered_map<const void*, const Float4x4*> poses;
        for (const auto& a : frame.actorPoses)
            poses.emplace(a.actor, &a.pose);
        for (auto& inst : worldInstances)
        {
            if (!inst.actor || inst.lastSeenFrame >= frame.index)
                continue;
            const auto it = poses.find(inst.actor);
            if (it == poses.end())
                continue;
            const auto& then = inst.actorPose.m;
            const auto& now = it->second->m;
            // Out of the actor's frame as it was, into it as it is (row vectors)
            Float4x4 d{};
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    d.m[i][j] = then[0][i] * now[0][j] + then[1][i] * now[1][j] + then[2][i] * now[2][j];
            for (int j = 0; j < 3; ++j)
                d.m[3][j] = now[3][j] - (then[3][0] * d.m[0][j] + then[3][1] * d.m[1][j] + then[3][2] * d.m[2][j]);
            d.m[3][3] = 1.0f;
            Float4x4 moved{};
            const auto& placed = inst.placedLocalToWorld.m;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j)
                    moved.m[i][j] = placed[i][0] * d.m[0][j] + placed[i][1] * d.m[1][j] + placed[i][2] * d.m[2][j] +
                        placed[i][3] * d.m[3][j];
            inst.prevLocalToWorld = inst.localToWorld;
            inst.localToWorld = moved;
            inst.worldAnchor = { moved.m[3][0], moved.m[3][1], moved.m[3][2] };
        }
    }

    void RememberWorldInstance(const Instance& instance)
    {
        const auto existing = worldByKey.find(instance.instanceKey);
        if (existing != worldByKey.end())
        {
            *existing->second = instance;
            worldInstances.splice(worldInstances.begin(), worldInstances, existing->second);
            return;
        }
        if (worldInstances.size() == MaxStatics)
        {
            worldByKey.erase(worldInstances.back().instanceKey);
            worldInstances.pop_back();
        }
        worldInstances.push_front(instance);
        worldByKey.emplace(instance.instanceKey, worldInstances.begin());
    }

    struct SeenRigid
    {
        D3D12_GPU_VIRTUAL_ADDRESS blas;
        uint64_t                  instanceKey;
        Float3                    anchor;
    };

    bool AnchorInViewFrustum(const Camera& cam, const Float3& p)
    {
        const auto& v = cam.worldToView.m;
        const float vx = p.x * v[0][0] + p.y * v[1][0] + p.z * v[2][0] + v[3][0];
        const float vy = p.x * v[0][1] + p.y * v[1][1] + p.z * v[2][1] + v[3][1];
        const float vz = p.x * v[0][2] + p.y * v[1][2] + p.z * v[2][2] + v[3][2];
        if (vz < 15.0f || vz > 2400.0f)
            return false;
        const auto& pr = cam.viewToClip.m;
        const float cx = vx * pr[0][0] + vy * pr[1][0] + vz * pr[2][0] + pr[3][0];
        const float cy = vx * pr[0][1] + vy * pr[1][1] + vz * pr[2][1] + pr[3][1];
        const float cw = vx * pr[0][3] + vy * pr[1][3] + vz * pr[2][3] + pr[3][3];
        if (cw <= 1e-4f)
            return false;
        return std::abs(cx / cw) < 0.92f && std::abs(cy / cw) < 0.92f;
    }

    // Drops remembered geometry that is gone. A survey (pt_capture.cpp) lists all there is: what neither it nor the
    // game's view had in its frame is gone. Otherwise a static mesh is gone when its mesh shows up close by at a new
    // place (a door swung, a lamp moved: seenRigid holds only placements not remembered before, so a row of the same
    // mesh keeps its members the camera does not see), or when it is not drawn in the view frustum (destroyed, shot out,
    // picked up). The engine culls in-view geometry by zones and portals too, so the survey's geometry is exempt from
    // that, but for glowing meshes: a shot-out light has to go at once.
    void EvictGoneInstances(const Frame& frame, const std::vector<SeenRigid>& seenRigid, bool surveyed)
    {
        std::unordered_set<const void*> placers;
        for (const auto& a : frame.actorPoses)
            placers.insert(a.actor);
        for (auto it = worldInstances.begin(); it != worldInstances.end(); )
        {
            const auto& inst = *it;
            const bool present = inst.lastSeenFrame >= frame.index || inst.surveyFrame >= frame.index;
            bool evict = false;
            if (present)
                evict = false;
            else if (surveyed)
                evict = true;
            else if (!inst.inWorldSpace)
            {
                for (const auto& s : seenRigid)
                {
                    if (s.blas == inst.geometry.blas && s.instanceKey != inst.instanceKey)
                    {
                        const float dx = s.anchor.x - inst.worldAnchor.x;
                        const float dy = s.anchor.y - inst.worldAnchor.y;
                        const float dz = s.anchor.z - inst.worldAnchor.z;
                        if (dx * dx + dy * dy + dz * dz < 260.0f * 260.0f)
                        {
                            // The moved copy is the same mesh: it is in the survey if this one was
                            if (const auto moved = worldByKey.find(s.instanceKey); moved != worldByKey.end())
                                moved->second->surveyFrame = std::max(moved->second->surveyFrame, inst.surveyFrame);
                            evict = true;
                            break;
                        }
                    }
                }
                const bool isEmissive = (inst.emissive.x + inst.emissive.y + inst.emissive.z) > 0.05f || inst.emissiveMaskScale > 0.01f;
                // Glass and water the game drew, then stops drawing in view, are gone (a shot out window): camera rays
                // see surveyed glass the game has not drawn (WriteInstance)
                const bool goneGlass = inst.translucent && inst.lastSeenFrame != 0;
                const uint64_t graceFrames = isEmissive || goneGlass ? 2u : 8u;
                const bool inSurvey = inst.surveyFrame != 0 && inst.surveyFrame == lastSurveyFrame && !isEmissive && !goneGlass;
                // A lamp's glowing mesh the game skips (behind a wall, too far) is still there: it goes with its actor
                const bool lamp = inst.unlit && !inst.translucent;
                if (!evict && !inSurvey && !lamp && frame.index > inst.lastSeenFrame + graceFrames &&
                    AnchorInViewFrustum(frame.camera, inst.worldAnchor))
                    evict = true;
                if (!evict && inst.actor && !placers.empty() && !placers.contains(inst.actor))
                    evict = true;
            }

            if (evict)
            {
                worldByKey.erase(inst.instanceKey);
                it = worldInstances.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    // Buildings' outside walls, by the game's material names (Build*, Windows*): where the game reflects its cubemap on
    // them, a window pane with a room behind it (pt_primary.hlsl InteriorRoom)
    bool IsFacade(const DrawPacket& draw)
    {
        const std::string_view name = draw.materialName;
        return !draw.dynamic && !draw.palette && (name.starts_with("Build") || name.starts_with("Windows"));
    }

    // Room surfaces from the level's own interior materials, by their names' prefixes: walls, floor, ceiling
    constexpr std::string_view RoomPrefixes[3]{ "WallPaint", "Floor", "Ceiling" };

    Instance MakeInstance(const DrawPacket& draw, const Geometry& g, uint64_t frameIndex)
    {
        Instance inst;
        inst.instanceKey = draw.instanceKey;
        inst.lastSeenFrame = frameIndex;
        inst.materialHash = draw.materialHash;
        inst.materialName = draw.materialName;
        inst.facade = IsFacade(draw);
        inst.inWorldSpace = InWorldSpace(draw.localToWorld);
        inst.worldAnchor = { draw.localToWorld.m[3][0], draw.localToWorld.m[3][1], draw.localToWorld.m[3][2] };
        inst.geometry = g;
        inst.localToWorld = draw.localToWorld;
        inst.prevLocalToWorld = draw.localToWorld;
        inst.albedo = draw.albedo;
        inst.normalMap = draw.normalMap;
        inst.specularMap = draw.specularMap;
        inst.emissiveMap = draw.emissiveMap;
        inst.heightMap = draw.heightMap;
        inst.heightScale = draw.heightScale;
        inst.parallax = draw.parallax;
        inst.tint = draw.tint;
        inst.uvRowU = draw.texcoordU;
        inst.uvRowV = draw.texcoordV;
        inst.normalUvRowU = draw.normalUvU;
        inst.normalUvRowV = draw.normalUvV;
        inst.normalUvFromPosition = draw.normalUvFromPosition;
        inst.environmentPasses = draw.environmentPasses;
        inst.emissive = draw.emissive;
        inst.emissiveMaskScale = draw.emissiveMaskScale;
        inst.unlit = draw.unlit;
        inst.unlitColour = draw.unlitColour;
        inst.actor = draw.actor;
        inst.actorPose = draw.actorPose;
        inst.placedLocalToWorld = draw.localToWorld;
        inst.specularStrength = draw.specularStrength;
        inst.specularExponent = draw.specularExponent;
        inst.specularColor = draw.specularColor;
        inst.envFresnel = draw.envFresnel;
        inst.specularMaskScale = draw.specularMaskScale;
        inst.specularExponentScale = draw.specularExponentScale;
        inst.envReflectivity = draw.envReflectivity;
        inst.wetness = draw.wetness;
        inst.specularChannel = draw.specularChannel;
        inst.materialType = draw.palette ? 1u : draw.materialType;
        inst.receiverMask = draw.palette ? CharacterReceiver : WorldReceiver;
        inst.masked = draw.blend == Blend::Masked;
        inst.translucent = draw.blend == Blend::Translucent;
        inst.decal = draw.blend == Blend::Decal;
        inst.mirror = draw.mirror;
        inst.sky = draw.sky;
        inst.skyDome = draw.sky && draw.skyDome;
        inst.skyGlow = inst.skyDome && draw.skyGlow;
        inst.skyFog = draw.sky && draw.skyFog;
        inst.vertexColour = draw.color.type != D3DDECLTYPE_UNUSED && !draw.palette && !draw.sky;
        inst.alphaRef = draw.alphaRef;
        inst.layerGroup = draw.layerGroup;
        inst.layerOrder = draw.layerOrder;
        inst.glassLighting = draw.glassLighting;
        inst.glassAmbient = draw.glassAmbient;
        inst.glassLights = draw.glassLights;
        return inst;
    }

    // Where an instance stands among the glass materials the game layers over one surface (same mesh, same place: the
    // lighthouse beach's waves). Rays find only the layer drawn last; each layer names the one drawn before it, which
    // pt_primary.hlsl composites under it at the same hit, as the game's blending stacks them.
    struct GlassLayer
    {
        uint32_t next = ~0u;    // the record of the layer under this one
        bool     under = false; // not the top layer: out of every ray mask
    };

    std::vector<GlassLayer> LinkGlassLayers()
    {
        std::vector<GlassLayer> layers(submittedInstances.size());
        std::unordered_map<uint64_t, std::vector<uint32_t>> groups;
        for (uint32_t i = 0; i < submittedInstances.size(); ++i)
        {
            const Instance& inst = *submittedInstances[i];
            if (inst.translucent && inst.layerGroup != 0)
                groups[inst.layerGroup].push_back(i);
        }
        for (auto& [group, members] : groups)
        {
            if (members.size() < 2)
                continue;
            std::sort(members.begin(), members.end(), [&](uint32_t a, uint32_t b)
                { return submittedInstances[a]->layerOrder > submittedInstances[b]->layerOrder; });
            for (size_t k = 0; k < members.size(); ++k)
            {
                layers[members[k]].next = k + 1 < members.size() ? members[k + 1] : ~0u;
                layers[members[k]].under = k > 0;
            }
        }
        return layers;
    }

    // drawn: the game drew it this frame. Remembered geometry it did not draw (culled, or hidden from the camera)
    // still casts shadows and shows in bounces and reflections, but camera rays pass it by.
    // elsewhere: a remembered stand-in the game is not drawing now, which no ray sees.
    void WriteInstance(uint32_t index, const Instance& inst, bool drawn, bool elsewhere, const GlassLayer& layer)
    {
        // A parallax surface with its relief built traces that mesh (UpdateDisplacements)
        const Displacement* displaced = DisplacedFor(inst);
        const Geometry& geometry = displaced ? displaced->geometry : inst.geometry;
        D3D12_RAYTRACING_INSTANCE_DESC desc{};
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 4; c++)
                desc.Transform[r][c] = inst.localToWorld.m[c][r];   // row-vector matrix -> 3x4 column form
        const MaterialOverride* ov = MaterialOverrides::Find(inst.materialHash);
        bool masked = inst.masked;
        bool translucent = inst.translucent;
        if (ov)
        {
            if (ov->alphaMode == 1) { masked = true; translucent = false; }
            else if (ov->alphaMode == 2) { masked = false; translucent = false; }
        }

        const auto color = TextureSlots(inst.albedo);
        desc.InstanceID = index;
        // 3-bit ray mask:
        //   Bit 0 (0x01) = opaque/masked geometry (hit by primary 0x05, bounce/transmission 0x01, reflection 0x05)
        //   Bit 1 (0x02) = shadow-casting opaque/masked geometry (hit by shadow rays 0x02)
        //   Bit 2 (0x04) = translucent water/glass/bottles (hit by primary 0x05, reflection 0x05, & F8 picker;
        //                  skipped by shadow rays 0x02 and transmission rays 0x01 so light/refractions pass through!)
        //   Bits 3, 4 (0x08, 0x10) = bits 0 and 2 of geometry the game did not draw this frame (not hit by primary rays)
        // A glowing surface casts no shadow: a lamp's light sits inside its bulb or tube. A dim unlit one (a far building
        // the game draws unlit) is no lamp.
        const bool isEmissiveMesh = (inst.emissive.x + inst.emissive.y + inst.emissive.z) > 0.05f || inst.emissiveMaskScale > 0.01f ||
            (inst.unlit && std::max({ inst.unlitColour.x, inst.unlitColour.y, inst.unlitColour.z }) >= 0.5f);
        const bool decal = inst.decal && !translucent;
        if (!translucent && (inst.albedo || masked || decal) && color.color == NoTexture)
            desc.InstanceMask = 0;
        else if (translucent)
            desc.InstanceMask = 0x04;
        else if (decal)
            desc.InstanceMask = 0x01;   // visible to camera, GI and reflections; never casts shadows
        else
            desc.InstanceMask = isEmissiveMesh ? 0x01 : 0x03;
        // Glass and water from the latest survey that the game has drawn before stay visible to the camera: the game's own
        // capture of them lags a frame, so a pane coming back into view would be missing for one (EvictGoneInstances drops
        // the ones it stops drawing). Never drawn, they stay hidden like the walls they are on: the game culls those
        // (zones, portals), and a pane or a dirt layer on glass would hang in the air without them.
        const bool surveyedGlass = translucent && inst.lastSeenFrame != 0 && inst.surveyFrame != 0 && inst.surveyFrame == lastSurveyFrame;
        if (!drawn && !surveyedGlass)
            desc.InstanceMask = (desc.InstanceMask & 0x02) | ((desc.InstanceMask & 0x05) << 3);
        // 0x20: the sky zone, which only rays that leave the world look for (pt_shared.hlsli SkyRay); 0x40 its dome, which
        // the physical sky replaces
        if (inst.sky)
            desc.InstanceMask = desc.InstanceMask ? (inst.skyDome ? 0x40 : 0x20) : 0;
        if (layer.under || elsewhere)
            desc.InstanceMask = 0;
        desc.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE |
            ((masked || decal) ? D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_NON_OPAQUE : D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_OPAQUE);
        desc.AccelerationStructure = geometry.blas;
        memcpy(instanceDescs[Slot()].mapped + static_cast<size_t>(index) * sizeof(desc), &desc, sizeof(desc));

        float envRefl = std::clamp(inst.envReflectivity, 0.f, 1.f);
        float roughOv = -1.0f;
        float metalOv = -1.0f;
        // Glass: its normal map as the game's environment pass reads it (texture * 2 - 1, unscaled)
        float normalStrength = translucent && (inst.wetness < 0.95f || inst.layerGroup != 0) ? 1.0f : 1.35f;
        // A puddle's two environment passes (pt_capture.cpp GlassPass): the material's, nearly flat, and the ripples'. Each
        // adds its cubemap, so one mirror ray stands for both: twice as strong, about the normal halfway between theirs
        // (L(a) + L(b) ~ 2 L((a + b) / 2) where the reflection changes smoothly)
        Float3 envColour = inst.specularColor;
        if (translucent && (inst.environmentPasses & 2u))
        {
            normalStrength = 1.0f;
            if (inst.environmentPasses == 3u)
            {
                normalStrength = 0.5f;
                envColour = { envColour.x * 2.0f, envColour.y * 2.0f, envColour.z * 2.0f };
            }
        }
        float heightScale = inst.heightScale;
        float emissiveAdd = 0.0f;
        uint32_t matType = inst.materialType;
        if (ov)
        {
            if (ov->reflectMode == 1) { envRefl = std::max(envRefl, 0.72f); roughOv = 0.08f; matType = 2; }
            else if (ov->reflectMode == 2) { envRefl = 1.0f; roughOv = 0.015f; metalOv = 0.95f; matType = 2; }
            else if (ov->reflectMode == 3) { envRefl = 0.0f; roughOv = 0.85f; metalOv = 0.0f; matType = 0; }
            if (ov->envReflectivity >= 0.0f) envRefl = std::clamp(ov->envReflectivity, 0.0f, 1.0f);
            if (ov->roughness >= 0.0f) roughOv = std::clamp(ov->roughness, 0.01f, 1.0f);
            if (ov->metallic >= 0.0f) metalOv = std::clamp(ov->metallic, 0.0f, 1.0f);
            normalStrength = std::clamp(ov->normalStrength, 0.0f, 2.5f);
            if (ov->heightScale >= 0.0f) heightScale = std::clamp(ov->heightScale, 0.0f, 0.12f);
            emissiveAdd = std::max(ov->emissiveBoost, 0.0f);
        }

        InstanceRecord record{};
        record.receiverMask = inst.receiverMask;
        record.vertexBase = geometry.vertexBase;
        record.indexBase = geometry.indexBase;
        record.texture = color.color;
        record.decodeSrgb = color.decodeSrgb;
        record.tint[0] = inst.tint.x; record.tint[1] = inst.tint.y; record.tint[2] = inst.tint.z; record.tint[3] = inst.tint.w;
        // Unlit: the colour its texture is multiplied by (INST_FLAG_UNLIT)
        record.emissive[0] = inst.unlit ? inst.unlitColour.x : inst.emissive.x + emissiveAdd;
        record.emissive[1] = inst.unlit ? inst.unlitColour.y : inst.emissive.y + emissiveAdd;
        record.emissive[2] = inst.unlit ? inst.unlitColour.z : inst.emissive.z + emissiveAdd;
        record.alphaRef = inst.alphaRef;
        record.specularStrength = std::clamp(inst.specularStrength, 0.f, 1.f);
        record.specularExponent = inst.specularExponent;
        const auto normalSlots = TextureSlots(inst.normalMap);
        record.normalTexture = normalSlots.data;
        record.specularTexture = TextureSlots(inst.specularMap).data;
        record.windowMap = !inst.facade ? NoTexture
            : WindowMapSlot(inst.specularChannel == 3 && inst.normalMap ? inst.normalMap : inst.specularMap);
        record.specularColor[0] = envColour.x;
        record.specularColor[1] = envColour.y;
        record.specularColor[2] = envColour.z;
        record.specularMaskScale = inst.specularMaskScale;
        record.specularExponentScale = inst.specularExponentScale;
        record.emissiveTexture = TextureSlots(inst.emissiveMap).data;
        record.emissiveMaskScale = inst.emissiveMaskScale;
        record.envReflectivity = envRefl;
        record.wetness = std::clamp(inst.wetness, 0.f, 1.f);
        record.specularChannel = inst.specularChannel;
        record.materialType = matType;
        record.heightTexture = TextureSlots(inst.heightMap).data;
        record.heightScale = heightScale;
        const bool isWater = translucent && inst.wetness >= 0.95f;
        record.flags = (normalSlots.signedNormal ? 1u : 0u) | (normalSlots.twoChannelNormal ? 2u : 0u) |
            (translucent ? 4u : 0u) | (isWater ? 8u : 0u) | (decal ? 16u : 0u) | (inst.mirror ? 32u : 0u) | (inst.sky ? 64u : 0u) |
            (inst.vertexColour ? 128u : 0u) | (inst.glassLighting != GlassLighting::Unknown ? 256u : 0u) |
            (inst.glassLighting == GlassLighting::GameUnlit ? 512u : 0u) | (inst.translucent && inst.layerGroup != 0 ? 1024u : 0u) |
            (inst.facade && !translucent ? 2048u : 0u) | (inst.unlit && !translucent ? 4096u : 0u) | (inst.skyDome ? 16384u : 0u) |
            (inst.skyGlow ? 32768u : 0u) | (inst.skyFog ? 65536u : 0u) | (displaced ? 131072u : 0u) |
            (inst.normalUvFromPosition ? 524288u : 0u);
        // The raster layers drew its relief, every pass of it, this frame (UpdateReliefCopies)
        if (displaced && displaced->rasterServed == reliefRasterEpoch && displaced->rasterMissed != reliefRasterEpoch)
            record.flags |= 262144u;
        record.nextLayer = layer.next;
        record.glassAmbient[0] = inst.glassAmbient.x;
        record.glassAmbient[1] = inst.glassAmbient.y;
        record.glassAmbient[2] = inst.glassAmbient.z;
        static_assert(sizeof(GlassVertexLights) == sizeof(float) * 40);
        memcpy(record.glassLightPosition, &inst.glassLights, sizeof(GlassVertexLights));
        record.envFresnelBias = inst.envFresnel.y;
        record.uvRowU[0] = inst.uvRowU.x; record.uvRowU[1] = inst.uvRowU.y;
        record.uvRowU[2] = inst.uvRowU.z; record.uvRowU[3] = inst.uvRowU.w;
        record.uvRowV[0] = inst.uvRowV.x; record.uvRowV[1] = inst.uvRowV.y;
        record.uvRowV[2] = inst.uvRowV.z; record.uvRowV[3] = inst.uvRowV.w;
        record.normalUvRowU[0] = inst.normalUvRowU.x; record.normalUvRowU[1] = inst.normalUvRowU.y;
        record.normalUvRowU[2] = inst.normalUvRowU.z; record.normalUvRowU[3] = inst.normalUvRowU.w;
        record.normalUvRowV[0] = inst.normalUvRowV.x; record.normalUvRowV[1] = inst.normalUvRowV.y;
        record.normalUvRowV[2] = inst.normalUvRowV.z; record.normalUvRowV[3] = inst.normalUvRowV.w;
        record.roughnessOverride = roughOv;
        record.metallicOverride = metalOv;
        record.normalStrength = normalStrength;
        record.envFresnelScale = inst.envFresnel.x;
        for (int c = 0; c < 4; ++c)
        {
            record.prevObjRow0[c] = inst.prevLocalToWorld.m[c][0];
            record.prevObjRow1[c] = inst.prevLocalToWorld.m[c][1];
            record.prevObjRow2[c] = inst.prevLocalToWorld.m[c][2];
        }
        memcpy(records[Slot()].mapped + static_cast<size_t>(index) * sizeof(record), &record, sizeof(record));
    }

    // Lights attached to movable meshes. SCCT never moves a Light actor with the lamp it belongs to (a swinging lamp
    // hit by a thrown object moves, its light stays put). Lights based on a lamp actor already follow it (Lights.cpp);
    // every other local light is bound once, while at rest, to the nearest movable mesh that plausibly carries it, and
    // from then on follows that mesh's transform.
    struct LightAttachment
    {
        uint64_t geometryKey = 0;    // 0: nothing found yet
        Float3   meshAnchor{};       // where the mesh was last seen
        Float3   restAnchor{};       // where the mesh was when the light was bound
        Float3   localPos{};         // light position in the mesh's object space
        Float3   localDir{};
        Float3   lastPos{};
        Float3   lastDir{};
        uint64_t nextSearch = 0;
    };
    std::unordered_map<uint64_t, LightAttachment> lightAttachments;
    std::vector<Light> frameLights;

    Float3 TransformPoint(const Float3& p, const Float4x4& m)
    {
        return { p.x * m.m[0][0] + p.y * m.m[1][0] + p.z * m.m[2][0] + m.m[3][0],
                 p.x * m.m[0][1] + p.y * m.m[1][1] + p.z * m.m[2][1] + m.m[3][1],
                 p.x * m.m[0][2] + p.y * m.m[1][2] + p.z * m.m[2][2] + m.m[3][2] };
    }

    Float3 TransformDir(const Float3& d, const Float4x4& m)
    {
        const Float3 r{ d.x * m.m[0][0] + d.y * m.m[1][0] + d.z * m.m[2][0],
                        d.x * m.m[0][1] + d.y * m.m[1][1] + d.z * m.m[2][1],
                        d.x * m.m[0][2] + d.y * m.m[1][2] + d.z * m.m[2][2] };
        const float len = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
        return len > 1e-6f ? Float3{ r.x / len, r.y / len, r.z / len } : d;
    }

    float DistSq(const Float3& a, const Float3& b)
    {
        const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        return x * x + y * y + z * z;
    }

    void AttachLightsToMovers(const Frame& frame)
    {
        frameLights = frame.lights;
        if (UsesSensorMaterials(frame.camera.vision))
            return;

        struct Mover { const DrawPacket* draw; Float3 anchor; bool emissive; };
        std::vector<Mover> movers;
        for (const auto& d : frame.draws)
        {
            if (d.dynamic || d.palette || !Traced(d) || d.primitiveCount > 4000 || InWorldSpace(d.localToWorld))
                continue;
            const bool emissive = d.emissiveMap != nullptr || d.emissiveMaskScale > 0.01f ||
                (d.emissive.x + d.emissive.y + d.emissive.z) > 0.05f;
            movers.push_back({ &d, { d.localToWorld.m[3][0], d.localToWorld.m[3][1], d.localToWorld.m[3][2] }, emissive });
        }

        for (auto& light : frameLights)
        {
            if (light.kind == LightKind::Directional || light.followsActor)
                continue;
            const int32_t q[3]{ static_cast<int32_t>(std::lround(light.position.x)), static_cast<int32_t>(std::lround(light.position.y)),
                                static_cast<int32_t>(std::lround(light.position.z)) };
            uint64_t key = 14695981039346656037ull;
            for (int32_t v : q)
                key = (key ^ static_cast<uint32_t>(v)) * 1099511628211ull;
            auto& att = lightAttachments[key];

            if (att.geometryKey == 0)
            {
                if (frame.index < att.nextSearch)
                    continue;
                att.nextSearch = frame.index + 60;
                // A hanging lamp pivots at its hinge above the bulb and has a glowing bulb or shade. Only emissive
                // meshes qualify: weapons and gadgets carried by characters are rigid meshes too.
                const Mover* best = nullptr;
                float bestD2 = 150.0f * 150.0f;
                for (const auto& mv : movers)
                {
                    if (!mv.emissive || mv.anchor.z < light.position.z - 30.0f)
                        continue;
                    const float d2 = DistSq(mv.anchor, light.position);
                    if (d2 < bestD2)
                    {
                        bestD2 = d2;
                        best = &mv;
                    }
                }
                Float4x4 inv;
                if (!best || !InverseAffine(best->draw->localToWorld, inv))
                    continue;
                att.geometryKey = best->draw->geometryKey;
                att.meshAnchor = best->anchor;
                att.restAnchor = best->anchor;
                att.localPos = TransformPoint(light.position, inv);
                att.localDir = TransformDir(light.direction, inv);
                att.lastPos = light.position;
                att.lastDir = light.direction;
                continue;
            }

            const Mover* found = nullptr;
            float bestD2 = 300.0f * 300.0f;
            for (const auto& mv : movers)
            {
                if (mv.draw->geometryKey != att.geometryKey)
                    continue;
                const float d2 = DistSq(mv.anchor, att.meshAnchor);
                if (d2 < bestD2)
                {
                    bestD2 = d2;
                    found = &mv;
                }
            }
            if (found)
            {
                // A lamp swings around its hinge; anything travelling further was not the lamp. Let go of it.
                if (DistSq(found->anchor, att.restAnchor) > 120.0f * 120.0f)
                {
                    att = {};
                    att.nextSearch = UINT64_MAX;
                    continue;
                }
                att.meshAnchor = found->anchor;
                att.lastPos = TransformPoint(att.localPos, found->draw->localToWorld);
                att.lastDir = TransformDir(att.localDir, found->draw->localToWorld);
            }
            light.position = att.lastPos;
            if (light.kind == LightKind::Spot)
                light.direction = att.lastDir;
        }
    }

    // Where the game has the light (a light that follows its lamp is placed where it was bound)
    Float3 PlacedPosition(const Light& light)
    {
        Float3 placed = light.position;
        if (light.followsActor)
        {
            const auto& m = light.toPlaced.m;
            const Float3 p = light.position;
            placed = { p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + m[3][0],
                       p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + m[3][1],
                       p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + m[3][2] };
        }
        return placed;
    }

    // The texture the game projects for a light, matched by where the game has the light
    const SpotCookie* FindCookie(const Frame& frame, const Light& light)
    {
        if (light.kind == LightKind::Directional || frame.cookies.empty())
            return nullptr;
        const Float3 placed = PlacedPosition(light);
        for (const auto& cookie : frame.cookies)
            if (DistSq(cookie.position, placed) < 4.0f)
                return &cookie;
        return nullptr;
    }

    void WriteCookie(LightRecord& r, const Frame& frame, const Light& light)
    {
        r.cookieTexture = NoTexture;
        const SpotCookie* cookie = FindCookie(frame, light);
        const auto slots = cookie ? TextureSlots(cookie->texture) : MaterialTextureSlots{};
        if (slots.data == NoTexture)
            return;
        r.cookieTexture = slots.data;
        Float4 rows[3]{ cookie->u, cookie->v, cookie->w };
        if (light.followsActor)
            for (auto& row : rows)
                row = Pullback(light.toPlaced, row);
        float* out[3]{ r.cookieU, r.cookieV, r.cookieW };
        for (int i = 0; i < 3; ++i)
        {
            out[i][0] = rows[i].x; out[i][1] = rows[i].y; out[i][2] = rows[i].z; out[i][3] = rows[i].w;
        }
    }

    uint32_t WriteLights(const Frame& frame)
    {
        if (frameLights.size() > MaxLights && !logged.lights)
        {
            spdlog::warn("PathTracing: {} lights this frame, only the first {} are traced", frameLights.size(), MaxLights);
            logged.lights = true;
        }

        const uint32_t count = static_cast<uint32_t>(std::min<size_t>(frameLights.size(), MaxLights));
        uint32_t cookies = 0;
        for (uint32_t i = 0; i < count; i++)
        {
            const Light& light = frameLights[i];
            Float3 dir = light.direction;
            const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
            if (len > 0)
                dir = { dir.x / len, dir.y / len, dir.z / len };

            LightRecord r{};
            r.position[0] = light.position.x; r.position[1] = light.position.y; r.position[2] = light.position.z;
            r.radius = light.radius;
            r.specularRadius = light.specularRadius;
            r.specularColor[0] = light.specularColor.x;
            r.specularColor[1] = light.specularColor.y;
            r.specularColor[2] = light.specularColor.z;
            r.direction[0] = dir.x; r.direction[1] = dir.y; r.direction[2] = dir.z;
            r.cosInner = light.cosInner;
            r.color[0] = light.color.x; r.color[1] = light.color.y; r.color[2] = light.color.z;
            r.cosOuter = light.cosOuter;
            r.kind = static_cast<uint32_t>(light.kind);
            r.castShadows = light.castShadows ? 1 : 0;
            r.receiverMask = light.receiverMask;
            r.enableSpecular = light.enableSpecular ? 1 : 0;
            r.sourceRadius = light.sourceRadius > 0.f ? light.sourceRadius : 12.f;
            WriteCookie(r, frame, light);
            cookies += r.cookieTexture != NoTexture;
            memcpy(lightBuffers[Slot()].mapped + static_cast<size_t>(i) * sizeof(r), &r, sizeof(r));
        }
        if (!frame.cookies.empty() && !logged.cookies)
        {
            spdlog::info("PathTracing: {} projected spot light textures, {} of {} lights use one", frame.cookies.size(), cookies, count);
            logged.cookies = true;
        }
        return count;
    }

    float LightReach(const Light& light)
    {
        return std::max(light.radius, light.enableSpecular ? light.specularRadius : 0.f);
    }

    void WriteLightGrid(const Frame& frame, SceneBindings& out)
    {
        Float3 low{}, high{};
        bool haveLocalLight = false;
        for (uint32_t i = 0; i < out.lightCount; ++i)
        {
            const auto& light = frameLights[i];
            const float reach = LightReach(light);
            if (light.kind == LightKind::Directional || reach <= 0)
                continue;
            const auto p = light.position;
            const float pad = std::min(reach, 2500.f);
            const Float3 pMin{ p.x - pad, p.y - pad, p.z - pad };
            const Float3 pMax{ p.x + pad, p.y + pad, p.z + pad };
            if (!haveLocalLight)
            {
                low = pMin;
                high = pMax;
            }
            else
            {
                low = { std::min(low.x, pMin.x), std::min(low.y, pMin.y), std::min(low.z, pMin.z) };
                high = { std::max(high.x, pMax.x), std::max(high.y, pMax.y), std::max(high.z, pMax.z) };
            }
            haveLocalLight = true;
        }
        out.lightGridOrigin = low;
        const Float3 scale = { GridSide / std::max(1.f, high.x - low.x), GridSide / std::max(1.f, high.y - low.y),
                               GridSide / std::max(1.f, high.z - low.z) };
        out.lightGridScale = scale;
        for (auto& lights : cellLights)
            lights.clear();
        const auto cell = [](float p, float origin, float s)
        {
            return static_cast<uint32_t>(std::clamp((p - origin) * s, 0.f, static_cast<float>(GridSide - 1)));
        };
        for (uint32_t i = 0; i < out.lightCount; ++i)
        {
            const auto& light = frameLights[i];
            if (light.kind == LightKind::Directional)
            {
                for (auto& lights : cellLights)
                    lights.push_back(i);
                continue;
            }
            const auto p = light.position;
            const float r = LightReach(light);
            if (r <= 0)
                continue;
            const auto x0 = cell(p.x - r, low.x, scale.x), x1 = cell(p.x + r, low.x, scale.x);
            const auto y0 = cell(p.y - r, low.y, scale.y), y1 = cell(p.y + r, low.y, scale.y);
            const auto z0 = cell(p.z - r, low.z, scale.z), z1 = cell(p.z + r, low.z, scale.z);
            for (auto z = z0; z <= z1; ++z)
                for (auto y = y0; y <= y1; ++y)
                    for (auto x = x0; x <= x1; ++x)
                        cellLights[x + GridSide * (y + GridSide * z)].push_back(i);
        }

        auto* words = reinterpret_cast<uint32_t*>(lightGrids[Slot()].mapped);
        uint32_t offset = 2 * GridCells;
        uint32_t dropped = 0;
        for (uint32_t c = 0; c < GridCells; ++c)
        {
            const auto& lights = cellLights[c];
            const uint32_t avail = offset < MaxGridWords ? (MaxGridWords - offset) : 0;
            const uint32_t count = std::min<uint32_t>(static_cast<uint32_t>(lights.size()), avail);
            dropped += static_cast<uint32_t>(lights.size()) - count;
            words[2 * c] = offset;
            words[2 * c + 1] = count;
            if (count > 0)
                std::copy_n(lights.begin(), count, words + offset);
            offset += count;
        }
        if (dropped > 0 && !logged.lights)
        {
            spdlog::warn("PathTracing: spatial light grid truncated {} entries (used {}/{})", dropped, offset, MaxGridWords);
            logged.lights = true;
        }
        out.lightGrid = lightGrids[Slot()].Va();
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS TlasInputs(uint32_t count)
    {
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS inputs{};
        inputs.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
        inputs.Flags = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        inputs.NumDescs = count;
        inputs.DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY;
        inputs.InstanceDescs = instanceDescs[Slot()].Va();
        return inputs;
    }

    // The frame's dynamic acceleration structures all fit: the slot's memory, which its fence has freed, grows to what
    // they need. Busier frames than any before grow it again.
    void ReserveDynamicBlas()
    {
        uint64_t need = dynamicBlasUsed;
        for (auto& entry : dynamics)
        {
            const auto desc = TriangleDesc(entry.geometry);
            const auto inputs = BlasInputs(&desc, true);
            Dev()->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &entry.prebuild);
            need += Align(entry.prebuild.ResultDataMaxSizeInBytes, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
        }
        Buffer& arena = dynamicBlas[Slot()];
        if (need <= arena.size)
            return;
        const uint64_t size = Align(need + need / 4, 1ull << 20);
        Release(arena);
        if (!CreateBuffer(arena, size, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, "dynamic BLAS",
                D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE))
            return;
        spdlog::info("PathTracing: dynamic acceleration structures of frame slot {} grown to {} MB for {} meshes", Slot(), size >> 20,
            dynamics.size());
    }

    void AddFrameDraws(List* list, Unwrapper& unwrapper, const Frame& frame)
    {
        const bool haveDynamics = dynamicFrame == frame.index;
        if (haveDynamics)
            ReserveDynamicBlas();
        curFramePoses.clear();
        curFramePoses.reserve(frame.draws.size());
        std::vector<SeenRigid> seenRigid;
        seenRigid.reserve(frame.draws.size());
        for (uint32_t i = 0; i < frame.draws.size(); i++)
        {
            const DrawPacket& draw = frame.draws[i];
            if (!Traced(draw))
                continue;

            if (draw.dynamic)
            {
                if (!haveDynamics)
                    continue;
                auto it = std::find_if(dynamics.begin(), dynamics.end(), [&](const DynamicEntry& e) { return e.drawIndex == i; });
                if (it != dynamics.end() && QueueBlas(it->geometry, true, false, &it->prebuild))
                {
                    auto inst = MakeInstance(draw, it->geometry, frame.index);
                    inst.prevLocalToWorld = FindPrevTransform(inst, true);
                    if (!inst.inWorldSpace)
                        curFramePoses.push_back({ inst.geometry.blas, inst.materialHash, inst.geometry.vertexCount, inst.worldAnchor, inst.localToWorld, true, false });
                    frameInstances.push_back(std::move(inst));
                }
                continue;
            }

            const GeoKey key{ draw.geometryKey, draw.revision };
            auto found = geometries.find(key);
            if (found == geometries.end())
            {
                Geometry g;
                GatherStatic(list, unwrapper, draw, g);
                found = geometries.emplace(key, g).first;
            }
            if (found->second.blas == 0)
                continue;

            auto instance = MakeInstance(draw, found->second, frame.index);
            // The sky zone stands somewhere in the level, but is seen only through the sky: it is never remembered as world
            if (draw.sky || skyKeys.count(instance.instanceKey))
            {
                if (!draw.sky)
                    continue;
                skyKeys.insert(instance.instanceKey);
                if (const auto known = worldByKey.find(instance.instanceKey); known != worldByKey.end())
                {
                    worldInstances.erase(known->second);
                    worldByKey.erase(known);
                }
                frameInstances.push_back(std::move(instance));
                continue;
            }
            // Persist all static world and StaticMesh geometry across frames so offscreen/culled objects
            // continue casting shadows, bouncing GI, and appearing in reflections.
            if (!UsesSensorMaterials(frame.camera.vision))
            {
                const auto known = worldByKey.find(instance.instanceKey);
                const bool fresh = known == worldByKey.end();
                if (draw.surveyed)
                {
                    instance.surveyFrame = frame.index;
                    instance.lastSeenFrame = fresh ? 0 : known->second->lastSeenFrame;
                    // The survey cannot tell how the game lights glass (pt_capture.cpp): what its own view told stays
                    if (!fresh && instance.glassLighting == GlassLighting::Unknown)
                    {
                        instance.glassLighting = known->second->glassLighting;
                        instance.glassAmbient = known->second->glassAmbient;
                        instance.glassLights = known->second->glassLights;
                    }
                }
                else if (!fresh)
                    instance.surveyFrame = known->second->surveyFrame;
                if (!instance.inWorldSpace)
                {
                    if (fresh)
                        instance.prevLocalToWorld = FindPrevTransform(instance, false);
                    if (!draw.surveyed)
                        curFramePoses.push_back({ instance.geometry.blas, instance.materialHash, instance.geometry.vertexCount, instance.worldAnchor, instance.localToWorld, false, false });
                    if (fresh)
                        seenRigid.push_back({ instance.geometry.blas, instance.instanceKey, instance.worldAnchor });
                }
                RememberWorldInstance(instance);
            }
            else
            {
                frameInstances.push_back(std::move(instance));
            }
        }
        if (!UsesSensorMaterials(frame.camera.vision))
        {
            // Only a frame that carries the survey's draws can tell what is gone
            const bool surveyed = frame.survey != lastSurvey && frame.survey != 0 &&
                std::any_of(frame.draws.begin(), frame.draws.end(), [](const DrawPacket& d) { return d.surveyed; });
            if (surveyed)
                lastSurveyFrame = frame.index;
            lastSurvey = frame.survey;
            EvictGoneInstances(frame, seenRigid, surveyed);
            if (surveyed)
                spdlog::info("PathTracing: the survey leaves {} static instances, {} of them out of the game's view",
                    worldInstances.size(),
                    std::count_if(worldInstances.begin(), worldInstances.end(), [&](const Instance& i) { return i.lastSeenFrame < frame.index; }));
        }
        prevFramePoses.swap(curFramePoses);
    }
}

bool pt::bk::SceneInit()
{
    const auto uav = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    // The displaced region after the dynamic ones, only with Graphics.PathTracingDisplacement
    const bool displace = DisplacementEnabled();
    if (!CreateBuffer(vertexArena, static_cast<uint64_t>(DisplaceVertexBase + (displace ? DisplacedVertices : 0)) * VertexStride,
            D3D12_HEAP_TYPE_DEFAULT, uav, "vertex arena") ||
        !CreateBuffer(indexArena, static_cast<uint64_t>(DisplaceIndexBase + (displace ? DisplacedIndices : 0)) * 4,
            D3D12_HEAP_TYPE_DEFAULT, uav, "index arena") ||
        !CreateBuffer(scratch, ScratchSize, D3D12_HEAP_TYPE_DEFAULT, uav, "BLAS scratch", D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
        return false;

    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
    const auto inputs = TlasInputs(MaxInstances);
    Dev()->GetRaytracingAccelerationStructurePrebuildInfo(&inputs, &info);
    if (!CreateBuffer(tlas, info.ResultDataMaxSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, uav, "TLAS",
            D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE) ||
        !CreateBuffer(tlasScratch, info.ScratchDataSizeInBytes, D3D12_HEAP_TYPE_DEFAULT, uav, "TLAS scratch",
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
        return false;

    for (uint32_t i = 0; i < FramesInFlight; i++)
    {
        if (!CreateBuffer(dynamicBlas[i], DynamicBlasSize, D3D12_HEAP_TYPE_DEFAULT, uav, "dynamic BLAS",
                D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE) ||
            !CreateBuffer(instanceDescs[i], MaxInstances * sizeof(D3D12_RAYTRACING_INSTANCE_DESC), D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_FLAG_NONE, "instance descs") ||
            !CreateBuffer(records[i], MaxInstances * sizeof(InstanceRecord), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "instance records") ||
            !CreateBuffer(lightBuffers[i], MaxLights * sizeof(LightRecord), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "lights") ||
            !CreateBuffer(lightGrids[i], (MaxGridWords + ReceiverWords) * sizeof(uint32_t), D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_FLAG_NONE, "spatial light index"))
            return false;
    }
    if (displace)
    {
        if (!CreateBuffer(displaceScratch, DisplaceScratchBytes, D3D12_HEAP_TYPE_DEFAULT, uav, "displacement scratch",
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            return false;
        // Mapped only while a slot's meshes are read: the readbacks are large for a 32-bit process
        for (auto& readback : displaceReadback)
            if (!CreateBuffer(readback, DisplaceReadbackBytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, "displacement readback"))
                return false;
        for (auto& upload : displaceUpload)
            if (!CreateBuffer(upload, DisplaceUploadBytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "displacement records"))
                return false;
        // The relief copies for the raster layers (UpdateReliefCopies)
        if (!CreateBuffer(reliefStaging, ReliefCopyBytes, D3D12_HEAP_TYPE_DEFAULT, uav, "relief copies",
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            return false;
        reliefStaging.state = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        for (auto& readback : reliefReadback)
            if (!CreateBuffer(readback, ReliefCopyBytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, "relief copy readback"))
                return false;
        displaceVertexRanges.Reset(DisplacedVertices);
        displaceIndexRanges.Reset(DisplacedIndices);
    }
    return true;
}

void pt::bk::SceneBeginSlot()
{
    ReadDisplaceMeshes();
    displaceUploadUsed = 0;
    paletteCursor = 0;
    uploadPage = 0;
    uploadUsed = 0;
    uploads.clear();
    dynamicVertexUsed = dynamicIndexUsed = 0;
    dynamicBlasUsed = 0;
    dynamicFrame = UINT64_MAX;
    dynamics.clear();
}

void pt::bk::SceneDynamicDraw(List* list, Unwrapper& unwrapper, const DrawPacket& draw, uint32_t drawIndex, uint64_t frameIndex)
{
    // A frame that was never composited leaves its gathers unused; the region is free again
    if (frameIndex != dynamicFrame)
    {
        dynamicVertexUsed = dynamicIndexUsed = 0;
        dynamics.clear();
        dynamicFrame = frameIndex;
    }

    std::erase_if(uploads, [](const BufferData& u) { return u.rewritten; });
    Counts counts;
    if (!CountDraw(draw, counts))
        return;

    if (dynamics.size() >= MaxDynamic || dynamicVertexUsed + counts.vertices > DynamicVertices ||
        dynamicIndexUsed + counts.triangles * 3 > DynamicIndices)
    {
        if (!logged.dynamics)
            spdlog::warn("PathTracing: dynamic geometry for this frame is full ({} draws, {} vertices), further dynamic draws are not traced",
                dynamics.size(), dynamicVertexUsed);
        logged.dynamics = true;
        return;
    }

    Geometry g{ StaticVertices + Slot() * DynamicVertices + dynamicVertexUsed, counts.vertices,
                StaticIndices + Slot() * DynamicIndices + dynamicIndexUsed, counts.triangles * 3, 0 };
    if (!RecordGather(list, unwrapper, draw, counts, g))
        return;

    dynamicVertexUsed += counts.vertices;
    dynamicIndexUsed += counts.triangles * 3;
    auto existing = std::find_if(dynamics.begin(), dynamics.end(), [&](const DynamicEntry& e) { return e.drawIndex == drawIndex; });
    if (existing != dynamics.end())
        existing->geometry = g;
    else
        dynamics.push_back({ drawIndex, g });
}

bool pt::bk::SceneBuild(List* list, Unwrapper& unwrapper, const Frame& frame, SceneBindings& out, IDirect3DDevice9* d3d9)
{
    std::erase_if(uploads, [](const BufferData& u) { return u.rewritten; });
    uint32_t budget = MaxTextureCopies;
    NextTextureFrame();
    for (const auto& draw : frame.draws)
        if (Traced(draw))
        {
            EnsureTexture(list, unwrapper, draw.albedo, budget);
            EnsureTexture(list, unwrapper, draw.specularMap, budget, true);
            EnsureTexture(list, unwrapper, draw.normalMap, budget, true, draw.normalMapRendered);
            EnsureTexture(list, unwrapper, draw.emissiveMap, budget, true);
            EnsureTexture(list, unwrapper, draw.heightMap, budget, true);
            if (IsFacade(draw))
            {
                const bool normalAlpha = draw.specularChannel == 3 && draw.normalMap;
                EnsureWindowMap(list, normalAlpha ? draw.normalMap : draw.specularMap, normalAlpha ? 3u : draw.specularChannel,
                    draw.materialName);
            }
        }
    // The game's shaders read the projected textures' stored values, without sRGB decoding
    for (const auto& cookie : frame.cookies)
        EnsureTexture(list, unwrapper, cookie.texture, budget, true);

    frameInstances.clear();
    AddFrameDraws(list, unwrapper, frame);
    FollowActors(frame);
    UpdateDisplacements(list, frame, frameInstances);
    UpdateReliefCopies(list, unwrapper, d3d9);
    FlushBuilds(list);
    submittedInstances.clear();
    std::vector<bool> drawn;
    for (const auto& inst : frameInstances)
    {
        if (submittedInstances.size() == MaxInstances)
            break;
        submittedInstances.push_back(&inst);
        drawn.push_back(true);
    }
    if (!UsesSensorMaterials(frame.camera.vision))
    {
        for (const auto& inst : worldInstances)
        {
            if (submittedInstances.size() == MaxInstances)
                break;
            submittedInstances.push_back(&inst);
            drawn.push_back(inst.lastSeenFrame >= frame.index);
        }
    }
    const auto layers = LinkGlassLayers();
    const auto count = static_cast<uint32_t>(submittedInstances.size());

    // The level's stand-ins (low-detail models of what is near, which the game draws only from afar: the lighthouse
    // beach's SM_MOCKUP_Fort encloses the real fort) are traced only while the game draws them; every other remembered
    // mesh stays, in whatever zone, and casts its shadows
    const MeshZones* zones = frame.env.meshZones.get();
    for (uint32_t i = 0; i < count; ++i)
    {
        const Instance& inst = *submittedInstances[i];
        const bool standIn = !drawn[i] && zones && !inst.sky && !inst.inWorldSpace && zones->StandIn(inst.worldAnchor);
        WriteInstance(i, inst, drawn[i], standIn, layers[i]);
    }
    if (DisplacementEnabled())
    {
        uint32_t traced = 0, inView = 0;
        for (uint32_t i = 0; i < count; ++i)
            if (DisplacedFor(*submittedInstances[i]))
            {
                ++traced;
                inView += drawn[i];
            }
        if (traced != displacedInstancesLogged)
        {
            displacedInstancesLogged = traced;
            spdlog::info("PathTracing: {} instances trace displaced meshes, {} of them drawn this frame", traced, inView);
        }
    }
    out.skyGlow = false;
    for (const Instance* inst : submittedInstances)
        out.skyGlow = out.skyGlow || inst->skyGlow;

    // The rooms' surfaces: of each kind the textured material first by name, so the choice holds from frame to frame
    {
        const Instance* chosen[3]{};
        for (const Instance* inst : submittedInstances)
        {
            if (!inst->albedo || inst->translucent)
                continue;
            for (int k = 0; k < 3; ++k)
                if (inst->materialName.starts_with(RoomPrefixes[k]) && (!chosen[k] || inst->materialName < chosen[k]->materialName))
                    chosen[k] = inst;
        }
        out.roomTextures[3] = 0;
        std::string names;
        for (int k = 0; k < 3; ++k)
        {
            const auto slots = chosen[k] ? TextureSlots(chosen[k]->albedo) : MaterialTextureSlots{};
            out.roomTextures[k] = slots.color;
            out.roomTextures[3] |= slots.decodeSrgb ? 1u << k : 0u;
            names += (k ? ", " : "") + (chosen[k] ? chosen[k]->materialName : std::string("none"));
        }
        if (names != roomNames)
        {
            roomNames = names;
            spdlog::info("PathTracing: rooms behind windows: walls, floor, ceiling from {}", names);
        }
    }

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC desc{};
    desc.DestAccelerationStructureData = tlas.Va();
    desc.Inputs = TlasInputs(count);
    desc.ScratchAccelerationStructureData = tlasScratch.Va();
    list->BuildRaytracingAccelerationStructure(&desc, 0, nullptr);
    UavBarrier(list);

    out.tlas = tlas.Va();
    out.vertices = vertexArena.Va();
    out.indices = indexArena.Va();
    out.instances = records[Slot()].Va();
    out.lights = lightBuffers[Slot()].Va();
    AttachLightsToMovers(frame);
    out.lightCount = WriteLights(frame);
    WriteLightGrid(frame, out);
    out.instanceCount = count;

    // One summary a little after each level start, for checking what the capture delivers
    if (++buildsSinceClear == 120)
    {
        uint32_t dynamic = 0, textured = 0, masked = 0;
        for (const auto& d : frame.draws)
        {
            dynamic += d.dynamic;
            textured += d.albedo != nullptr;
            masked += d.blend == Blend::Masked;
        }
        const auto [seen, copied] = TextureCounts();
        const auto& p = frame.camera.position;
        spdlog::info("PathTracing: scene {} draws ({} dynamic, {} masked, {} with albedo), {} textures seen / {} copied, "
            "{} geometries, {} instances ({} persistent world meshes), {} lights; camera at {:.0f},{:.0f},{:.0f}",
            frame.draws.size(), dynamic, masked, textured, seen, copied, geometries.size(), count,
            worldInstances.size(), out.lightCount, p.x, p.y, p.z);
    }
    return true;
}

bool pt::bk::SceneWriteReceivers(const std::vector<Raster::ReceiverLight>* lights)
{
    if (!lights || !lightGrids[Slot()].mapped)
        return false;
    const uint32_t count = static_cast<uint32_t>(std::min<size_t>(frameLights.size(), MaxLights));
    std::vector<Float3> placed(count);
    for (uint32_t i = 0; i < count; ++i)
        placed[i] = PlacedPosition(frameLights[i]);

    // Entries grouped by receiver: count per id, then each id's first entry, then fill
    // A receiver lit by a light the tracer does not have (a character's grouped lights) keeps the light grid's lights
    std::vector<uint32_t> match(lights->size(), NoTexture), room(Raster::MaxReceivers, 0);
    std::vector<bool> unknown(Raster::MaxReceivers, false);
    uint32_t unmatched = 0;
    for (size_t e = 0; e < lights->size(); ++e)
    {
        const auto& light = (*lights)[e];
        const Float3 at{ light.position[0], light.position[1], light.position[2] };
        for (uint32_t i = 0; i < count && match[e] == NoTexture; ++i)
            if (DistSq(placed[i], at) < 4.0f)
                match[e] = i;
        if (light.receiver >= Raster::MaxReceivers)
            continue;
        if (match[e] != NoTexture)
            ++room[light.receiver];
        else if (std::max({ light.diffuse[0], light.diffuse[1], light.diffuse[2] }) > UnlitColour)
        {
            unknown[light.receiver] = true;
            ++unmatched;
        }
    }
    auto* words = reinterpret_cast<uint32_t*>(lightGrids[Slot()].mapped);
    uint32_t next = ReceiverBase + 2 * Raster::MaxReceivers;
    const uint32_t end = next + ReceiverEntryWords * MaxReceiverEntries;
    for (uint32_t id = 0; id < Raster::MaxReceivers; ++id)
    {
        room[id] = std::min(room[id], (end - next) / ReceiverEntryWords);
        words[ReceiverBase + 2 * id] = next;
        words[ReceiverBase + 2 * id + 1] = unknown[id] ? UnknownReceiver : 0;
        next += unknown[id] ? 0 : room[id] * ReceiverEntryWords;
    }
    for (size_t e = 0; e < lights->size(); ++e)
    {
        const auto& light = (*lights)[e];
        if (match[e] == NoTexture || light.receiver >= Raster::MaxReceivers || unknown[light.receiver])
            continue;
        uint32_t& filled = words[ReceiverBase + 2 * light.receiver + 1];
        if (filled == room[light.receiver])
            continue;
        uint32_t* entry = words + words[ReceiverBase + 2 * light.receiver] + filled * ReceiverEntryWords;
        entry[0] = match[e];
        std::memcpy(entry + 1, light.diffuse, sizeof(light.diffuse));
        std::memcpy(entry + 5, light.specular, sizeof(light.specular));
        std::memcpy(entry + 9, light.ramp, sizeof(light.ramp));
        ++filled;
    }
    if (unmatched != logged.unmatchedReceiverLights)
    {
        spdlog::debug("PathTracing: {} of {} lights the game lit objects with are not among the traced lights", unmatched, lights->size());
        logged.unmatchedReceiverLights = unmatched;
    }
    return true;
}

void pt::bk::SceneClear()
{
    for (auto& chunk : blasChunks)
        Release(chunk);
    blasChunks.clear();
    for (auto& pages : uploadPages)
    {
        for (auto& page : pages)
            Release(page);
        pages.clear();
    }
    uploadPage = 0;
    uploadUsed = 0;
    uploads.clear();
    blasChunkUsed = 0;
    geometries.clear();
    worldByKey.clear();
    worldInstances.clear();
    skyKeys.clear();
    lastSurvey = 0;
    lastSurveyFrame = 0;
    submittedInstances.clear();
    prevFramePoses.clear();
    curFramePoses.clear();
    lightAttachments.clear();
    frameLights.clear();
    dynamics.clear();
    pending.clear();
    staticVertexUsed = staticIndexUsed = 0;
    dynamicVertexUsed = dynamicIndexUsed = 0;
    if (reliefWorkers)
        reliefWorkers->Clear();
    for (auto& [key, copy] : reliefCopies)
        ReleaseCopy(copy);
    reliefCopies.clear();
    for (auto& retired : reliefRetired)
        retired.second.Release();
    reliefRetired.clear();
    reliefStagedBytes = 0;
    reliefFullLogged = false;
    for (auto& chunks : reliefChunks)
        chunks.clear();
    reliefLayouts.clear();
    reliefInstances.clear();
    displacements.clear();
    for (auto& reads : displaceReads)
        reads.clear();
    for (auto& chunk : displaceBlasChunks)
        Release(chunk);
    displaceBlasChunks.clear();
    displaceBlasRanges.clear();
    displaceBlasNew = {};
    displaceVertexRanges.Reset(DisplacedVertices);
    displaceIndexRanges.Reset(DisplacedIndices);
    displaceRetired.clear();
    displacedMeshes = 0;
    displacedTriangles = 0;
    displaceBlasBytes = 0;
    displaceBlasFull = false;
    displacePressure = 1.0f;
    displacePressureFrame = 0;
    displaceLogFrame = 0;
    displaceBuildsLogged = 0;
    displaceBuiltLogged = 0;
    displaceExcludedLogged.clear();
    displacedInstancesLogged = 0;
    dynamicFrame = UINT64_MAX;
    logged = {};
    buildsSinceClear = 0;
    // The arenas are rewritten from offset 0 by the next gathers
    ResetTextureCache();
}

bool pt::Raster::FindRelief(IDirect3DDevice9* device, const Draw& draw, ReliefMesh& out)
{
    if (!device || !DisplacementEnabled() || !draw.declaration)
        return false;
    const auto instance = reliefInstances.find(draw.instanceKey);
    if (instance == reliefInstances.end())
        return false;
    const auto displaced = displacements.find(instance->second);
    if (displaced == displacements.end() || displaced->second.state != DisplaceState::Ready)
        return false;
    Displacement& d = displaced->second;
    const ReliefLayout& layout = DescribeRelief(draw.declaration);
    const uint32_t gameFirst = draw.indexed ? static_cast<uint32_t>(draw.baseVertex + static_cast<INT>(draw.minIndex)) : draw.start;

    // One copy per mesh and layout the game draws it with
    uint64_t key = instance->second ^ (layout.hash * 0x9E3779B97F4A7C15ull);
    const auto mix = [&key](uint64_t v) { key = (key ^ v) * 1099511628211ull; };
    mix(gameFirst);
    for (uint32_t s = 0; s < ReliefStreams; ++s)
        if (layout.streams & (1u << s))
        {
            mix(reinterpret_cast<uintptr_t>(draw.streams[s]));
            mix(draw.strides[s]);
        }
    auto [it, fresh] = reliefCopies.try_emplace(key);
    ReliefCopy& c = it->second;
    if (fresh)
    {
        c.displaceKey = instance->second;
        c.gameFirst = gameFirst;
        c.layout = layout;
        c.unusable = !layout.usable;
        for (uint32_t s = 0; s < ReliefStreams && !c.unusable; ++s)
            if (layout.streams & (1u << s))
            {
                c.unusable = !draw.streams[s] || draw.strides[s] == 0 || draw.strides[s] % 4 != 0;
                c.strides[s] = draw.strides[s];
            }
        if (!c.unusable)
            for (uint32_t s = 0; s < ReliefStreams; ++s)
                if (layout.streams & (1u << s))
                {
                    c.sources[s] = draw.streams[s];
                    c.sources[s]->AddRef();
                }
        if (c.unusable)
            spdlog::info("PathTracing: {} is drawn with a vertex layout the relief copies do not take; the raster layers keep its flat mesh",
                d.materialName);
    }
    c.usedEpoch = reliefEpoch;
    if (c.unusable || c.vertices == 0)
    {
        d.rasterMissed = reliefEpoch;
        return false;
    }
    out = {};
    for (uint32_t s = 0; s < ReliefStreams; ++s)
        if (layout.streams & (1u << s))
        {
            out.streams[s] = c.drawn.vertices[s];
            out.strides[s] = c.strides[s];
        }
    out.indices = c.drawn.indices;
    out.vertices = c.vertices;
    out.triangles = c.triangles;
    d.rasterServed = reliefEpoch;
    return true;
}

void pt::bk::ForgetTexture(void* texture)
{
    if (!EvictTexture(texture))
        return;
    worldInstances.remove_if([&](Instance& instance)
    {
        if (instance.albedo == texture)
        {
            worldByKey.erase(instance.instanceKey);
            return true;
        }
        if (instance.specularMap == texture)
            instance.specularMap = nullptr;
        if (instance.normalMap == texture)
            instance.normalMap = nullptr;
        if (instance.emissiveMap == texture)
            instance.emissiveMap = nullptr;
        if (instance.heightMap == texture)
            instance.heightMap = nullptr;
        return false;
    });
}

bool pt::bk::SceneDescribeInstance(uint32_t instanceIndex, PickedSurface& out)
{
    if (instanceIndex >= submittedInstances.size() || !submittedInstances[instanceIndex])
        return false;
    const auto& inst = *submittedInstances[instanceIndex];
    out.materialHash = inst.materialHash;
    out.materialName = inst.materialName;
    out.hasNormal = inst.normalMap != nullptr;
    out.hasHeight = inst.heightMap != nullptr;
    out.hasSpecMask = inst.specularMap != nullptr || inst.specularMaskScale > 0.001f;
    out.hasCubemap = inst.envReflectivity > 0.01f;
    out.isMasked = inst.masked;
    out.liveHeightScale = inst.heightScale;
    out.valid = true;
    return true;
}

#include "stdafx.h"
#include "pt_backend_internal.hpp"
#include "pt_timing.hpp"
#include "pt_level_settings.hpp"
#include "pt_water.hpp"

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
        // A loose replacement mesh's part (pt_loose_assets.cpp, GatherLooseMesh): its material set (0: none) and its own
        // uvs, which the original's uv transforms and maps do not fit
        uint32_t looseMaterial = 0;
        bool     looseMesh = false;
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
        bool                   deepWater = false;
        uint32_t               specularChannel = 2;
        uint32_t               materialType = 0;
        uint32_t               receiverMask = WorldReceiver;
        bool                   masked = false;
        bool                   translucent = false;
        bool                   decal = false;
        bool                   mirror = false;
        bool                   twoSided = false; // drawn without culling, not skinned: light comes through it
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
    // The level's sky zone (Capture::LevelSky): each static mesh of it as the game last drew it, traced in every frame
    // whether or not the game draws the zone in this one (until the scene is cleared: a new level, a device reset)
    std::unordered_map<uint64_t, Instance> levelSky;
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

    D3D12_GPU_VIRTUAL_ADDRESS AllocateReliefBlas(uint64_t size);

    // Reserves the acceleration structure's memory and queues its build: its address, 0 when there is no room
    D3D12_GPU_VIRTUAL_ADDRESS QueueBuild(const D3D12_RAYTRACING_GEOMETRY_DESC& geometry, bool dynamic, bool relief,
        const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO* known, uint32_t primitives)
    {
        PendingBuild build{ geometry, dynamic, 0, 0 };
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
                spdlog::warn("PathTracing: a mesh of {} primitives needs {} bytes of build scratch, skipped", primitives, build.scratchSize);
            logged.scratch = true;
            return 0;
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
            build.dest = relief ? AllocateReliefBlas(size) : AllocateStaticBlas(size);
        }

        if (!build.dest && relief)
            return 0;
        if (!build.dest)
        {
            if (!logged.blas)
                spdlog::warn("PathTracing: {} acceleration structure memory full, further meshes are not traced", dynamic ? "dynamic" : "static");
            logged.blas = true;
            return 0;
        }
        pending.push_back(build);
        return build.dest;
    }

    // Sets g.blas, 0 when the mesh is not traced
    bool QueueBlas(Geometry& g, bool dynamic, const D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO* known = nullptr)
    {
        g.blas = QueueBuild(TriangleDesc(g), dynamic, false, known, g.indexCount / 3);
        return g.blas != 0;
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

    // A loose replacement mesh's part (pt_loose_assets.cpp) in place of the original section: its vertices are in the
    // gathered layout already (position, normal, uv, in the mesh's local space) and its indices relative to its first
    // vertex, so both are copied into the static arenas as they are
    constexpr uint64_t MaxLoosePartBytes = 16ull << 20;

    bool GatherLooseMesh(List* list, const LooseMeshPart& part, Geometry& g)
    {
        const auto vertices = static_cast<uint32_t>(part.vertices->size() / 8);
        const auto indices = static_cast<uint32_t>(part.indices->size());
        const uint64_t vertexBytes = static_cast<uint64_t>(vertices) * VertexStride;
        const uint64_t indexBytes = static_cast<uint64_t>(indices) * 4;
        if (vertices == 0 || indices < 3 || vertexBytes + indexBytes > MaxLoosePartBytes)
            return false;
        if (staticVertexUsed + vertices > StaticVertices || staticIndexUsed + indices > StaticIndices)
        {
            if (!logged.arena)
                spdlog::warn("PathTracing: static geometry arena full ({} vertices, {} indices), further meshes are not traced",
                    staticVertexUsed, staticIndexUsed);
            logged.arena = true;
            return false;
        }
        D3D12_GPU_VIRTUAL_ADDRESS vertexVa = 0, indexVa = 0;
        uint8_t* vertexCopy = UploadSpace(vertexBytes, vertexVa);
        uint8_t* indexCopy = vertexCopy ? UploadSpace(indexBytes, indexVa) : nullptr;
        if (!indexCopy)
            return false;
        std::memcpy(vertexCopy, part.vertices->data(), static_cast<size_t>(vertexBytes));
        std::memcpy(indexCopy, part.indices->data(), static_cast<size_t>(indexBytes));

        g = { staticVertexUsed, vertices, staticIndexUsed, indices, 0 };
        Transition(list, vertexArena, D3D12_RESOURCE_STATE_COPY_DEST);
        Transition(list, indexArena, D3D12_RESOURCE_STATE_COPY_DEST);
        ID3D12Resource* uploadResource = nullptr;
        // The upload pages are buffers of their own: copy from the one each range lies in
        const auto pageOf = [](D3D12_GPU_VIRTUAL_ADDRESS va, uint64_t& offset) -> ID3D12Resource*
        {
            for (const Buffer& page : uploadPages[Slot()])
                if (page.resource && va >= page.Va() && va < page.Va() + page.size)
                {
                    offset = va - page.Va();
                    return page.resource;
                }
            return nullptr;
        };
        uint64_t vertexOffset = 0, indexOffset = 0;
        uploadResource = pageOf(vertexVa, vertexOffset);
        ID3D12Resource* indexResource = pageOf(indexVa, indexOffset);
        if (!uploadResource || !indexResource)
            return false;
        list->CopyBufferRegion(vertexArena.resource, static_cast<uint64_t>(g.vertexBase) * VertexStride, uploadResource,
            vertexOffset, vertexBytes);
        list->CopyBufferRegion(indexArena.resource, static_cast<uint64_t>(g.indexBase) * 4, indexResource, indexOffset, indexBytes);
        if (!QueueBlas(g, false))
        {
            g.blas = 0;
            return false;
        }
        staticVertexUsed += vertices;
        staticIndexUsed += indices;
        return true;
    }

    // ---- Real relief (Graphics.PathTracingDisplacement, relief.hlsli, displace.hlsl)
    // A static opaque mesh whose normal map shows depth (pt_relief_map.cpp: the heights that normal map gives, or its height
    // map fitted to it) is traced as that relief. Its triangles go into an acceleration structure of boxes (procedural
    // primitives), each holding the relief over its triangle, and the rays find the relief in them on a lattice of the
    // relief map's texels, a cell per PathTracingDisplacementPixels pixels of the traced image (relief.hlsli). Per mesh,
    // once: its block in the relief region of the vertex arena (a header, the boxes, the seams, the seam lines:
    // displace.hlsl), worked out on the GPU from the mesh as gathered, and the boxes' acceleration structure. Its
    // instances trace that (INST_FLAG_RELIEF), and with mask 0x80 a stand-in of the flat mesh for the rays that look at
    // triangles only (to a light's centre, the fog's, mirrors). The raster layers draw it flat, without the game's
    // parallax (pt::Raster::HasRelief).
    constexpr uint32_t ReliefBase            = StaticVertices + DynamicVertices * FramesInFlight;   // vertex units
    constexpr uint32_t ReliefUnits           = 2 * 1024 * 1024;   // of VertexStride bytes: 64 MB of blocks
    constexpr uint32_t ReliefHeaderBytes     = 16;                // displace.hlsl HEADER_BYTES
    constexpr uint32_t ReliefBoxBytes        = 24;                // BOX_BYTES: D3D12_RAYTRACING_AABB
    constexpr uint32_t ReliefSeamBytes       = 4;
    constexpr uint32_t ReliefLineBytes       = 12;                // per corner a neighbour's seam line (CornersCS)
    constexpr uint32_t MaxReliefTriangles    = 1u << 18;          // of a mesh
    constexpr uint32_t ReliefTableEntries    = 1u << 21;          // per table at most: a power of two over 6 x MaxReliefTriangles
    constexpr uint32_t DisplaceScratchBytes  = 2 * ReliefTableEntries * 4;
    constexpr uint32_t MaxDisplaceGroups     = 65535;             // thread groups of one dispatch (DisplaceDispatch)
    constexpr uint32_t MaxReliefStandIns     = 4096;              // after the frame's instances in the TLAS
    constexpr uint64_t MaxReliefBlasBytes    = 1ull << 30;        // acceleration structures of the boxes
    constexpr uint64_t ReliefBlasChunkBytes  = 64ull << 20;       // they are placed in buffers of this size, made as needed
    constexpr uint64_t ReliefBlasUnit        = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT;
    constexpr uint32_t ReliefBuildsPerFrame  = 8;
    constexpr uint64_t ReliefBuildTriangles  = 1ull << 20;        // per frame, past it only the first mesh
    constexpr float    ReliefDepth           = 1.0f;              // of the depth the normal map shows; the level's ReliefDepth
    constexpr uint32_t ReliefLinkEntries     = 1u << 18;          // the level's open edges (displace.hlsl LinkCS), a power of two
    constexpr uint32_t ReliefLinkBytes       = 96;                // LINK_BYTES
    static_assert((ReliefBase * VertexStride + ReliefHeaderBytes) % 8 == 0, "D3D12_RAYTRACING_AABB_BYTE_ALIGNMENT");

    // Root constants of displace.hlsl
    struct DisplaceConstants
    {
        uint32_t baseVertex, baseIndex, triangles, threadBase;
        uint32_t edgeMask, cornerMask, cornerOffset, packedNormal;
        uint32_t block, texWidth, texHeight;
        float    floorHeight, depth;
        uint32_t mapSlot, linkMask, pad0;
        float    rowU[4], rowV[4];
        float    world[3][4];   // object to world rows
    };
    static_assert(sizeof(DisplaceConstants) == 36 * 4);

    // First fit over a region: a range per mesh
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

    // A mesh's acceleration structure: ReliefBlasUnit units of one of the chunks
    struct BlasRange
    {
        uint32_t chunk = 0, first = 0, count = 0;   // count 0: none
    };

    enum class ReliefState { Waiting, Ready, None };
    struct ReliefMesh
    {
        ReliefState state = ReliefState::Waiting;
        std::string materialName;
        uint32_t    triangles = 0;
        uint32_t    first = 0, units = 0;               // its block in the relief region
        ReliefMap   map;                                // the relief map it was worked out with
        D3D12_GPU_VIRTUAL_ADDRESS blas = 0;
        BlasRange   blasRange;

        uint32_t Block() const { return (ReliefBase + first) * VertexStride; }   // bytes into the vertex arena
    };
    std::unordered_map<uint64_t, ReliefMesh> reliefMeshes;
    std::unordered_set<uint64_t> reliefKeys;             // instances traced as relief by the last SceneBuild
    Buffer displaceScratch;
    Buffer reliefLinks;                                  // the level's open edges (displace.hlsl LinkCS)
    bool   reliefLinksClear = true;                      // cleared at the level's first relief build
    RangeAllocator reliefRanges;
    std::vector<Buffer> reliefBlasChunks;                // made as the relief needs them, kept to the level's end
    std::vector<RangeAllocator> reliefBlasRanges;        // per chunk, in ReliefBlasUnit
    BlasRange reliefBlasNew;                             // made by AllocateReliefBlas, taken by BuildRelief
    uint64_t reliefBlasBytes = 0;
    float reliefDepth = -1.0f;                           // the level's ReliefDepth, read at its first relief: one for all its meshes
    uint32_t reliefMeshesBuilt = 0;
    std::unordered_set<std::string> reliefStatusLogged;  // LooseLog: material|status, once each (WriteInstance)
    uint64_t reliefTrianglesBuilt = 0;
    uint32_t reliefInstancesLogged = 0;
    uint64_t reliefLogFrame = 0;
    bool     reliefFullLogged = false;
    std::unordered_set<std::string> noReliefLogged;

    void FreeReliefBlas(const BlasRange& range)
    {
        if (range.count == 0)
            return;
        reliefBlasRanges[range.chunk].Free(range.first, range.count);
        reliefBlasBytes -= static_cast<uint64_t>(range.count) * ReliefBlasUnit;
    }

    // A range of the chunks, a new chunk when none has room: creating a buffer per build stalls the frame
    D3D12_GPU_VIRTUAL_ADDRESS AllocateReliefBlas(uint64_t size)
    {
        // Left by a build that did not go ahead
        FreeReliefBlas(std::exchange(reliefBlasNew, BlasRange{}));
        const auto units = static_cast<uint32_t>((size + ReliefBlasUnit - 1) / ReliefBlasUnit);
        if (reliefBlasBytes + static_cast<uint64_t>(units) * ReliefBlasUnit > MaxReliefBlasBytes)
            return 0;
        uint32_t chunk = 0, first = 0;
        while (chunk < reliefBlasRanges.size() && !reliefBlasRanges[chunk].Allocate(units, first))
            ++chunk;
        if (chunk == reliefBlasRanges.size())
        {
            if (reliefBlasChunks.size() >= MaxReliefBlasBytes / ReliefBlasChunkBytes + 2)
                return 0;
            const uint64_t bytes = std::max(ReliefBlasChunkBytes, static_cast<uint64_t>(units) * ReliefBlasUnit);
            Buffer buffer;
            if (!CreateBuffer(buffer, bytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,
                    "relief BLAS", D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE))
                return 0;
            reliefBlasChunks.push_back(buffer);
            reliefBlasRanges.emplace_back().Reset(static_cast<uint32_t>(bytes / ReliefBlasUnit));
            reliefBlasRanges.back().Allocate(units, first);
        }
        reliefBlasNew = { chunk, first, units };
        reliefBlasBytes += static_cast<uint64_t>(units) * ReliefBlasUnit;
        return reliefBlasChunks[chunk].Va() + static_cast<uint64_t>(first) * ReliefBlasUnit;
    }

    // A lamp's glowing surface, which casts no shadow (WriteInstance). A dim unlit one (a far building the game draws
    // unlit) is no lamp.
    bool Glowing(const Instance& inst)
    {
        return (inst.emissive.x + inst.emissive.y + inst.emissive.z) > 0.05f || inst.emissiveMaskScale > 0.01f ||
            (inst.unlit && std::max({ inst.unlitColour.x, inst.unlitColour.y, inst.unlitColour.z }) >= 0.5f);
    }

    // ---- Loose assets (pt_loose_assets.cpp, docs/LooseAssetLoader.md)

    // The loose PBR set an instance is traced with in place of the game's maps: its replacement mesh's material, or the set
    // named after its base texture. Glass, water, facades and the sky zone keep the game's; mirrors too unless shaded as
    // PBR (LooseShading = pbr), which has a variant of the reflection material.
    const LooseMaterial* LooseFor(const Instance& inst)
    {
        if (inst.geometry.looseMaterial)
            return LooseById(inst.geometry.looseMaterial);
        if (!LooseTexturesOn() || inst.translucent || inst.facade || inst.sky || (inst.mirror && !LooseShading().pbr))
            return nullptr;
        return LooseByTexture(inst.albedo);
    }

    // The maps an instance's relief comes from and how its uvs place them: the game's normal and height map, or a loose
    // set's (keys that stand for them, pt_relief_map.cpp EnsureReliefMapFrom), which lie over the uvs as its base colour
    struct ReliefMaps
    {
        IDirect3DBaseTexture9* normal = nullptr;
        IDirect3DBaseTexture9* height = nullptr;
        const LooseMaterial* loose = nullptr;
        Float4 rowU{ 1, 0, 0, 0 }, rowV{ 0, 1, 0, 0 };
    };

    ReliefMaps ReliefMapsOf(const Instance& inst)
    {
        const LooseMaterial* loose = LooseFor(inst);
        if (loose && (loose->normal != NoTexture || loose->fromMesh))
        {
            // Its normal map without a height map: flat, as the game's are
            if (!LooseReliefOn() || !loose->reliefNormalKey || !loose->reliefHeightKey)
                return {};
            ReliefMaps m;
            m.normal = static_cast<IDirect3DBaseTexture9*>(const_cast<void*>(loose->reliefNormalKey));
            m.height = static_cast<IDirect3DBaseTexture9*>(const_cast<void*>(loose->reliefHeightKey));
            m.loose = loose;
            if (!inst.geometry.looseMesh)
            {
                m.rowU = inst.uvRowU;
                m.rowV = inst.uvRowV;
            }
            return m;
        }
        // A replacement mesh's uvs are not the original's; a set still loading may bring maps of its own
        if (inst.geometry.looseMesh || (!inst.translucent && LooseStateOf(inst.albedo) == LooseState::Pending))
            return {};
        return { inst.normalMap, inst.heightMap, nullptr, inst.normalUvRowU, inst.normalUvRowV };
    }

    // Why an instance with a normal map is not traced as its relief; nullptr when it can be
    const char* NoRelief(const Instance& inst)
    {
        if (inst.geometry.blas == 0 || inst.geometry.indexCount < 3)
            return "no traced mesh";
        if (inst.geometry.vertexBase >= StaticVertices)
            return "a dynamic mesh";
        if (inst.geometry.indexCount / 3 > MaxReliefTriangles)
            return "over 262144 triangles";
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
        if (inst.normalUvFromPosition && !LooseFor(inst))   // a loose set lies over the uvs
            return "its normal map placed by position";
        if (Glowing(inst))
            return "glowing";
        if (const MaterialOverride* ov = MaterialOverrides::Find(inst.materialHash))
        {
            if (ov->alphaMode == 1)
                return "alpha-tested by its override";
            if (ov->normalStrength <= 0.01f)
                return "its override flattens its normal map";
        }
        return nullptr;
    }

    // One relief mesh per mesh, normal map, height map and normal map placement
    uint64_t ReliefKey(const Instance& inst)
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
        const ReliefMaps maps = ReliefMapsOf(inst);
        mix(inst.geometry.vertexBase);
        mix(inst.geometry.indexBase);
        mix(reinterpret_cast<uintptr_t>(maps.normal));
        mix(reinterpret_cast<uintptr_t>(maps.height));
        mix(inst.vertexColour ? 1u : 0u);
        for (const Float4* row : { &maps.rowU, &maps.rowV })
        {
            mix(bits(row->x) | (static_cast<uint64_t>(bits(row->y)) << 32));
            mix(bits(row->z) | (static_cast<uint64_t>(bits(row->w)) << 32));
        }
        return h;
    }

    // The instance's relief, built, and the map it reads (the one it was built with: a texture freed and another made
    // in its place leaves it flat)
    const ReliefMesh* ReliefFor(const Instance& inst)
    {
        if (!DisplacementEnabled())
            return nullptr;
        const ReliefMaps maps = ReliefMapsOf(inst);
        if (!maps.normal || NoRelief(inst))
            return nullptr;
        const auto it = reliefMeshes.find(ReliefKey(inst));
        if (it == reliefMeshes.end() || it->second.state != ReliefState::Ready)
            return nullptr;
        const ReliefMap map = FindReliefMap(maps.normal, maps.height);
        const ReliefMap& built = it->second.map;
        return map.slot == built.slot && map.width == built.width && map.height == built.height &&
            map.floorHeight == built.floorHeight ? &it->second : nullptr;
    }

    // Why a drawn instance is or is not traced as relief, for LooseLog (WriteInstance)
    std::string ReliefStatus(const Instance& inst, bool standInsFull)
    {
        if (!DisplacementEnabled())
            return "relief off (PathTracingDisplacement = 0)";
        const ReliefMaps maps = ReliefMapsOf(inst);
        const LooseMaterial* loose = LooseFor(inst);
        if (!maps.normal || !maps.height)
            return loose ? (loose->reliefNormalKey ? "its set's relief maps are off (LooseRelief = 0)" : "its set has no normal and height files")
                : LooseStateOf(inst.albedo) == LooseState::Pending ? "its set is still loading"
                : !maps.normal ? "no set, no normal map" : "no set, the game gives no height map";
        if (const char* why = NoRelief(inst))
            return why;
        const auto it = reliefMeshes.find(ReliefKey(inst));
        if (it == reliefMeshes.end())
            return "its relief mesh is not asked for yet";
        if (it->second.state != ReliefState::Ready)
            return "its relief mesh is not built yet";
        const ReliefMap map = FindReliefMap(maps.normal, maps.height);
        if (map.slot == NoTexture)
            return "its relief map is none (see its 'relief of' line)";
        if (standInsFull)
            return "the relief stand-ins are used up";
        return ReliefFor(inst) ? "traced as relief" : "its relief map changed since its mesh was built";
    }

    // One thread per item, in slices of MaxDisplaceGroups groups: a big mesh has more edges than one dispatch reaches.
    // The slices write apart, so only the last needs the barrier.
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

    // The mesh's block and the build of its boxes' acceleration structure; false when there is no room
    bool BuildRelief(List* list, ReliefMesh& m, const Instance& inst, const ReliefMap& map)
    {
        const uint32_t triangles = inst.geometry.indexCount / 3;
        const uint64_t bytes = ReliefHeaderBytes + static_cast<uint64_t>(triangles) * (ReliefBoxBytes + ReliefSeamBytes + ReliefLineBytes);
        const auto units = static_cast<uint32_t>((bytes + VertexStride - 1) / VertexStride);
        if (!reliefRanges.Allocate(units, m.first))
            return false;
        m.units = units;
        m.triangles = triangles;
        m.map = map;

        uint32_t entries = 1024;
        while (entries < 6u * triangles)
            entries <<= 1;
        DisplaceConstants c{};
        c.baseVertex = inst.geometry.vertexBase;
        c.baseIndex = inst.geometry.indexBase;
        c.triangles = triangles;
        c.edgeMask = entries - 1;
        c.cornerMask = entries - 1;
        c.cornerOffset = entries * 4;
        c.packedNormal = inst.vertexColour ? 1u : 0u;
        c.block = m.Block();
        c.texWidth = map.width;
        c.texHeight = map.height;
        c.floorHeight = map.floorHeight;
        if (reliefDepth < 0.0f)
        {
            reliefDepth = std::clamp(LevelSettings::Float("ReliefDepth").value_or(ReliefDepth), 0.1f, 10.0f);
            spdlog::info("PathTracing: relief depth {:.2f}", reliefDepth);
        }
        c.depth = reliefDepth;
        const ReliefMaps maps = ReliefMapsOf(inst);
        c.rowU[0] = maps.rowU.x; c.rowU[1] = maps.rowU.y; c.rowU[2] = maps.rowU.z; c.rowU[3] = maps.rowU.w;
        c.rowV[0] = maps.rowV.x; c.rowV[1] = maps.rowV.y; c.rowV[2] = maps.rowV.z; c.rowV[3] = maps.rowV.w;
        c.mapSlot = map.slot;
        c.linkMask = ReliefLinkEntries - 1;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 4; ++column)
                c.world[row][column] = inst.localToWorld.m[column][row];   // row vectors: world = p * localToWorld
        // The scale first: the seams take the triangles too stretched for it out of the relief (displace.hlsl Stretched)
        list->SetPipelineState(DisplacePipeline(DisplacePass::Scale));
        list->SetComputeRoot32BitConstants(0, sizeof(c) / 4, &c, 0);
        list->Dispatch(1, 1, 1);
        UavBarrier(list);
        DisplaceDispatch(list, DisplacePass::Clear, c, 2ull * entries + triangles);
        DisplaceDispatch(list, DisplacePass::Insert, c, triangles * 3ull);
        DisplaceDispatch(list, DisplacePass::Classify, c, triangles * 3ull);
        DisplaceDispatch(list, DisplacePass::Corners, c, triangles);
        DisplaceDispatch(list, DisplacePass::Bounds, c, triangles);

        D3D12_RAYTRACING_GEOMETRY_DESC desc{};
        desc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_PROCEDURAL_PRIMITIVE_AABBS;
        desc.Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_NONE;   // opacity comes from the instance flags
        desc.AABBs.AABBCount = triangles;
        desc.AABBs.AABBs.StartAddress = vertexArena.Va() + m.Block() + ReliefHeaderBytes;
        desc.AABBs.AABBs.StrideInBytes = ReliefBoxBytes;
        m.blas = QueueBuild(desc, false, true, nullptr, triangles);
        if (!m.blas)
        {
            reliefRanges.Free(m.first, m.units);
            m.units = 0;
            return false;
        }
        m.blasRange = std::exchange(reliefBlasNew, BlasRange{});
        // Built: its open edges meet those of the meshes built before it
        DisplaceDispatch(list, DisplacePass::Link, c, triangles * 3ull);
        return true;
    }

    // The relief maps and meshes of this frame's instances and the remembered ones: those not built yet, a few a frame
    void UpdateRelief(List* list, const std::vector<Instance>& instances)
    {
        if (!DisplacementEnabled() || !displaceScratch.resource)
            return;
        std::vector<std::pair<uint64_t, const Instance*>> waiting;
        const auto visit = [&](const Instance& inst)
        {
            const ReliefMaps maps = ReliefMapsOf(inst);
            if (!maps.normal || !maps.height)
            {
                // relief only from a height map; with LooseLog, once per material, why there is none
                if (LooseLogOn() && noReliefLogged.insert(inst.materialName + "|maps").second)
                {
                    const LooseMaterial* l = LooseFor(inst);
                    const char* set = l ? (l->reliefNormalKey ? "set with relief maps, relief off" : "set without normal and height files")
                        : LooseStateOf(inst.albedo) == LooseState::Pending ? "set still loading"
                        : LooseByTexture(inst.albedo) ? "set not used here (translucent, facade, sky)" : "no set";
                    spdlog::info("PathTracing: {} has no relief maps: {}; game normal {}, game height {}, {} triangles",
                        inst.materialName, set, inst.normalMap ? "yes" : "no", inst.heightMap ? "yes" : "no",
                        inst.geometry.indexCount / 3);
                }
                return;
            }
            if (const char* why = NoRelief(inst))
            {
                if (noReliefLogged.insert(inst.materialName + '|' + why).second)
                    spdlog::info("PathTracing: {} is not traced as relief: {} ({} triangles)", inst.materialName, why,
                        inst.geometry.indexCount / 3);
                return;
            }
            if (maps.loose)
                EnsureReliefMapFrom(maps.normal, maps.height, maps.loose->reliefReader, maps.loose->name);
            else
                EnsureReliefMap(maps.normal, maps.height, inst.materialName);
            if (FindReliefMap(maps.normal, maps.height).slot == NoTexture)
                return;
            const uint64_t key = ReliefKey(inst);
            const auto [it, fresh] = reliefMeshes.try_emplace(key);
            if (fresh)
            {
                it->second.materialName = inst.materialName;
                waiting.push_back({ key, &inst });
            }
        };
        for (const auto& inst : instances)
            visit(inst);
        for (const auto& inst : worldInstances)
            visit(inst);

        bool bound = false;
        uint32_t builds = 0;
        uint64_t built = 0;
        for (const auto& [key, inst] : waiting)
        {
            const uint32_t triangles = inst->geometry.indexCount / 3;
            if (builds == ReliefBuildsPerFrame || (builds > 0 && built + triangles > ReliefBuildTriangles))
            {
                reliefMeshes.erase(key);   // next frame: seen again as new
                continue;
            }
            ReliefMesh* m = &reliefMeshes[key];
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
                list->SetComputeRootUnorderedAccessView(4, reliefLinks.Va());
                if (std::exchange(reliefLinksClear, false))
                {
                    DisplaceConstants clear{};
                    clear.linkMask = ReliefLinkEntries - 1;
                    DisplaceDispatch(list, DisplacePass::LinkClear, clear, static_cast<uint64_t>(ReliefLinkEntries) * (ReliefLinkBytes / 4));
                }
            }
            const ReliefMaps maps = ReliefMapsOf(*inst);
            if (!BuildRelief(list, *m, *inst, FindReliefMap(maps.normal, maps.height)))
            {
                m->state = ReliefState::None;
                if (!std::exchange(reliefFullLogged, true))
                    spdlog::warn("PathTracing: relief memory full ({} meshes, {} MB of acceleration structures); further meshes stay flat",
                        reliefMeshesBuilt, reliefBlasBytes >> 20);
                continue;
            }
            m->state = ReliefState::Ready;
            ++builds;
            built += triangles;
            ++reliefMeshesBuilt;
            reliefTrianglesBuilt += triangles;
        }
        // Once the meshes waiting are all built
        if (builds > 0 && builds == waiting.size())
            spdlog::info("PathTracing: relief of {} meshes, {} triangles, {} MB of blocks, {} MB of acceleration structures",
                reliefMeshesBuilt, reliefTrianglesBuilt, (static_cast<uint64_t>(reliefRanges.used) * VertexStride) >> 20,
                reliefBlasBytes >> 20);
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
        inst.deepWater = draw.deepWater;
        inst.specularChannel = draw.specularChannel;
        inst.materialType = draw.palette ? 1u : draw.materialType;
        inst.receiverMask = draw.palette ? CharacterReceiver : WorldReceiver;
        inst.masked = draw.blend == Blend::Masked;
        inst.translucent = draw.blend == Blend::Translucent;
        inst.decal = draw.blend == Blend::Decal;
        inst.mirror = draw.mirror;
        inst.twoSided = draw.twoSided && !draw.palette;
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
    // standIns: the TLAS entries after the frame's `count` instances, the flat meshes of those traced as relief
    void WriteInstance(uint32_t index, const Instance& inst, bool drawn, bool elsewhere, const GlassLayer& layer, uint32_t count,
        uint32_t& standIns)
    {
        // A mesh whose normal map shows depth traces that relief (UpdateRelief)
        const ReliefMesh* relief = standIns < MaxReliefStandIns ? ReliefFor(inst) : nullptr;
        if (drawn && LooseLogOn())
        {
            const std::string status = ReliefStatus(inst, standIns >= MaxReliefStandIns);
            if (reliefStatusLogged.insert(inst.materialName + '|' + std::to_string(inst.geometry.indexCount) + '|' + status).second)
            {
                const LooseMaterial* l = LooseFor(inst);
                spdlog::info("PathTracing: drawn {} ({}{}, {} triangles): {} [{}]", inst.materialName,
                    l ? "set " : "no set", l ? l->name : std::string{}, inst.geometry.indexCount / 3, status,
                    LooseDescribe(inst.albedo));
            }
        }
        const Geometry& geometry = inst.geometry;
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

        auto color = TextureSlots(inst.albedo);
        // A loose PBR set (pt_loose_assets.cpp): its base colour in place of the game's, unless the game's alpha cuts or
        // blends it and the set's has none
        const LooseMaterial* loose = translucent ? nullptr : LooseFor(inst);
        const bool decalLike = masked || (inst.decal && !translucent);
        if (loose && loose->albedo != NoTexture && (loose->fromMesh || !decalLike || loose->albedoAlpha))
        {
            color.color = loose->albedo;
            color.decodeSrgb = loose->albedoDecodeSrgb;
        }
        desc.InstanceID = index;
        // 3-bit ray mask:
        //   Bit 0 (0x01) = opaque/masked geometry (hit by primary 0x05, bounce/transmission 0x01, reflection 0x05)
        //   Bit 1 (0x02) = shadow-casting opaque/masked geometry (hit by shadow rays 0x02)
        //   Bit 2 (0x04) = translucent water/glass/bottles (hit by primary 0x05, reflection 0x05, & F8 picker;
        //                  skipped by shadow rays 0x02 and transmission rays 0x01 so light/refractions pass through!)
        //   Bits 3, 4 (0x08, 0x10) = bits 0 and 2 of geometry the game did not draw this frame (not hit by primary rays)
        // A glowing surface casts no shadow: a lamp's light sits inside its bulb or tube. A dim unlit one (a far building
        // the game draws unlit) is no lamp.
        const bool isEmissiveMesh = Glowing(inst);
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
        {
            desc.InstanceMask = (desc.InstanceMask & 0x02) | ((desc.InstanceMask & 0x01) << 3) | ((desc.InstanceMask & 0x04) << 2);
            // Diagnostics: PT_DIAG_NOUNDRAWN=1 leaves what the game did not draw out of the bounce and reflection rays
            // (its shadows stay)
            static const bool noUndrawn = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG_NOUNDRAWN", b, sizeof(b)) > 0 && b[0] == '1'; }();
            if (noUndrawn)
                desc.InstanceMask &= ~0x18u;
        }
        // 0x20: the sky zone, which only rays that leave the world look for (pt_shared.hlsli SkyRay); 0x40 its dome, which
        // the physical sky replaces
        if (inst.sky)
            desc.InstanceMask = desc.InstanceMask ? (inst.skyDome ? 0x40 : 0x20) : 0;
        if (layer.under || elsewhere)
            desc.InstanceMask = 0;
        desc.Flags = D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE |
            ((masked || decal) ? D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_NON_OPAQUE : D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_OPAQUE);
        desc.AccelerationStructure = relief ? relief->blas : geometry.blas;
        memcpy(instanceDescs[Slot()].mapped + static_cast<size_t>(index) * sizeof(desc), &desc, sizeof(desc));
        // Its flat mesh, for the rays that look at triangles only (pt_shared.hlsli VisibleFlat, TraceTrianglesRange)
        if (relief && desc.InstanceMask != 0)
        {
            desc.InstanceMask = 0x80;
            desc.AccelerationStructure = geometry.blas;
            memcpy(instanceDescs[Slot()].mapped + static_cast<size_t>(count + standIns++) * sizeof(desc), &desc, sizeof(desc));
            if (drawn)
                reliefKeys.insert(inst.instanceKey);
        }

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

        // The loose set's other maps. Its normal and height map lie over the uvs as its base colour does. The game's
        // specular stays as it is: where its mask and exponent come from the game's normal map's alpha, that map moves to
        // the specular slot (pt_primary.hlsl reads its alpha there for a loose instance)
        auto normalSlots = TextureSlots(inst.normalMap);
        const uint32_t gameNormalSlot = normalSlots.data;
        uint32_t heightSlot = TextureSlots(inst.heightMap).data;
        Float4 normalRowU = inst.normalUvRowU, normalRowV = inst.normalUvRowV;
        Float4 uvRowU = inst.uvRowU, uvRowV = inst.uvRowV;
        bool normalFromPosition = inst.normalUvFromPosition;
        float specularMaskScale = inst.specularMaskScale, specularExponent = inst.specularExponent;
        float specularExponentScale = inst.specularExponentScale;
        uint32_t specularTexture = TextureSlots(inst.specularMap).data;
        uint32_t pbrTextures = 0xFFFFFFFFu;
        bool looseHeight = false;
        if (geometry.looseMesh)
        {
            // Its own uvs, which none of the game's maps fit
            uvRowU = normalRowU = { 1, 0, 0, 0 };
            uvRowV = normalRowV = { 0, 1, 0, 0 };
            normalFromPosition = false;
            normalSlots = {};
            heightSlot = NoTexture;
            if (inst.specularChannel == 3)
                specularMaskScale = 0;
            else
                specularTexture = NoTexture;
            specularExponent += 0.5f * specularExponentScale;
            specularExponentScale = 0;
        }
        if (loose)
        {
            if (loose->normal != NoTexture)
            {
                normalSlots.data = loose->normal;
                normalSlots.signedNormal = loose->normalSigned;
                normalSlots.twoChannelNormal = loose->normalTwoChannel;
                normalRowU = uvRowU;
                normalRowV = uvRowV;
                normalFromPosition = false;
                heightSlot = NoTexture;   // the game's height map goes with the game's normal map
                if (loose->normalStrength >= 0)
                    normalStrength = std::clamp(loose->normalStrength, 0.0f, 2.5f);
            }
            // The set's height map only where the surface has no normal map at all: then a bump from it at its own slope
            // (INST_FLAG_LOOSE_HEIGHT). Its normal map carries that detail already, so with one the height goes only to
            // the traced relief (LooseRelief, ReliefMapsOf): no bump, parallax or darkening from it on top.
            looseHeight = loose->height != NoTexture && loose->normal == NoTexture && !inst.normalMap;
            if (looseHeight)
            {
                heightSlot = loose->height;
                heightScale = loose->heightScale >= 0 ? std::min(loose->heightScale, 0.12f)
                    : ov && ov->heightScale >= 0.0f ? heightScale : LooseHeightScale();
            }
            if (loose->roughness != NoTexture || loose->metalness != NoTexture)
                pbrTextures = (loose->roughness != NoTexture ? loose->roughness : NoSlot16) |
                    ((loose->metalness != NoTexture ? loose->metalness : NoSlot16) << 16);
            // A glTF material's factors where it has no map for them
            if (loose->roughnessFactor >= 0 && roughOv < 0)
                roughOv = std::clamp(loose->roughnessFactor, 0.01f, 1.0f);
            if (loose->metallicFactor >= 0 && metalOv < 0)
                metalOv = std::clamp(loose->metallicFactor, 0.0f, 1.0f);
        }
        // A loose set on a game mesh: the game's normal map's alpha (its specular mask with specularChannel 3, its
        // exponent) is read from the specular slot (pt_primary.hlsl), as the set's normal map has none of it
        if (loose && !geometry.looseMesh)
        {
            if (inst.specularChannel == 3)
            {
                if (gameNormalSlot != NoTexture)
                    specularTexture = gameNormalSlot;   // mask and exponent read from its alpha, as without the set
                else
                    specularExponentScale = 0;          // as the game's material without its normal map
            }
            else if (loose->normal != NoTexture)
            {
                // The exponent from the game's normal map's alpha, which the set's normal map takes the place of: its mean
                if (gameNormalSlot != NoTexture)
                    specularExponent += 0.5f * specularExponentScale;
                specularExponentScale = 0;
            }
        }
        const bool looseApplied = loose || geometry.looseMesh;
        // The PBR variant of the SCX material (INST_FLAG_PBR, LooseShading = pbr), or the game's lighting with the set's
        // maps (LooseShading = game). The debug overrides fix every loose surface's roughness or metalness.
        const LooseShadingMode shading = looseApplied ? LooseShading() : LooseShadingMode{};
        const bool pbr = looseApplied && shading.pbr;
        if (looseApplied && shading.debugRoughness >= 0.0f)
            roughOv = std::max(shading.debugRoughness, 0.01f);
        if (looseApplied && shading.debugMetallic >= 0.0f)
            metalOv = shading.debugMetallic;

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
        record.specularExponent = specularExponent;
        record.normalTexture = normalSlots.data;
        record.specularTexture = specularTexture;
        record.windowMap = !inst.facade ? NoTexture
            : WindowMapSlot(inst.specularChannel == 3 && inst.normalMap ? inst.normalMap : inst.specularMap);
        record.specularColor[0] = envColour.x;
        record.specularColor[1] = envColour.y;
        record.specularColor[2] = envColour.z;
        record.specularMaskScale = specularMaskScale;
        record.specularExponentScale = specularExponentScale;
        record.emissiveTexture = geometry.looseMesh ? NoTexture : TextureSlots(inst.emissiveMap).data;
        record.emissiveMaskScale = inst.emissiveMaskScale;
        record.envReflectivity = envRefl;
        record.wetness = std::clamp(inst.wetness, 0.f, 1.f);
        record.specularChannel = inst.specularChannel;
        record.materialType = matType;
        record.heightTexture = heightSlot;
        record.heightScale = heightScale;
        const bool isWater = translucent && inst.wetness >= 0.95f;
        record.flags = (normalSlots.signedNormal ? 1u : 0u) | (normalSlots.twoChannelNormal ? 2u : 0u) |
            (translucent ? 4u : 0u) | (isWater ? 8u : 0u) | (decal ? 16u : 0u) | (inst.mirror ? 32u : 0u) | (inst.sky ? 64u : 0u) |
            (inst.vertexColour ? 128u : 0u) | (inst.glassLighting != GlassLighting::Unknown ? 256u : 0u) |
            (inst.glassLighting == GlassLighting::GameUnlit ? 512u : 0u) | (inst.translucent && inst.layerGroup != 0 ? 1024u : 0u) |
            (inst.facade && !translucent ? 2048u : 0u) | (inst.unlit && !translucent ? 4096u : 0u) | (inst.skyDome ? 16384u : 0u) |
            (inst.skyGlow ? 32768u : 0u) | (inst.skyFog ? 65536u : 0u) | (relief ? 131072u : 0u) |
            (normalFromPosition ? 524288u : 0u) | (looseApplied ? InstLooseFlag : 0u) | (looseHeight ? InstLooseHeightFlag : 0u) |
            (geometry.looseMesh ? InstLooseMeshFlag : 0u) | (pbr ? InstPbrFlag : 0u) |
            (pbr && shading.gameAmbient ? InstPbrGameAmbientFlag : 0u) |
            (pbr && shading.lightLists ? InstPbrLightListsFlag : 0u) | (pbr && shading.gameResponse ? InstPbrGameResponseFlag : 0u) |
            (inst.twoSided && !translucent && !decal && !inst.mirror && !inst.sky ? InstTwoSidedFlag : 0u) |
            (isWater && inst.deepWater ? InstDeepWaterFlag : 0u) | (isWater && inst.deepWater && Water::On() ? InstOwnWaterFlag : 0u);
        record.pbrTextures = pbrTextures;
        record.reliefTexture = relief ? relief->map.slot : NoTexture;
        record.reliefBlock = relief ? relief->Block() : 0;
        record.reliefPixels = DisplacementPixels();
        record.nextLayer = layer.next;
        record.glassAmbient[0] = inst.glassAmbient.x;
        record.glassAmbient[1] = inst.glassAmbient.y;
        record.glassAmbient[2] = inst.glassAmbient.z;
        static_assert(sizeof(GlassVertexLights) == sizeof(float) * 40);
        memcpy(record.glassLightPosition, &inst.glassLights, sizeof(GlassVertexLights));
        record.envFresnelBias = inst.envFresnel.y;
        record.uvRowU[0] = uvRowU.x; record.uvRowU[1] = uvRowU.y;
        record.uvRowU[2] = uvRowU.z; record.uvRowU[3] = uvRowU.w;
        record.uvRowV[0] = uvRowV.x; record.uvRowV[1] = uvRowV.y;
        record.uvRowV[2] = uvRowV.z; record.uvRowV[3] = uvRowV.w;
        record.normalUvRowU[0] = normalRowU.x; record.normalUvRowU[1] = normalRowU.y;
        record.normalUvRowU[2] = normalRowU.z; record.normalUvRowU[3] = normalRowU.w;
        record.normalUvRowV[0] = normalRowV.x; record.normalUvRowV[1] = normalRowV.y;
        record.normalUvRowV[2] = normalRowV.z; record.normalUvRowV[3] = normalRowV.w;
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
            static const bool noAttach = [] { char b[8]{}; return GetEnvironmentVariableA("PT_DIAG_NOATTACH", b, sizeof(b)) > 0 && b[0] == '1'; }();
            static const bool lightDiag = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG", b, sizeof(b)) > 0 && b[0] == '1'; }();
            if (lightDiag && (DistSq(att.lastPos, light.position) > 1.0f || (light.kind == LightKind::Spot && DistSq(att.lastDir, light.direction) > 1e-4f)))
                spdlog::info("LIGHTDIAG f={} light {:.0f},{:.0f},{:.0f} r{:.0f} c{:.2f} -> {:.0f},{:.0f},{:.0f} found={} mesh {}@{:.0f},{:.0f},{:.0f}{}", frame.index,
                    light.position.x, light.position.y, light.position.z, light.radius, light.color.x + light.color.y + light.color.z,
                    att.lastPos.x, att.lastPos.y, att.lastPos.z, found != nullptr, found ? found->draw->materialName : std::string("-"),
                    att.meshAnchor.x, att.meshAnchor.y, att.meshAnchor.z, noAttach ? " (kept)" : "");
            if (noAttach)
                continue;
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
        std::unordered_set<uint64_t> skyDrawn;   // the sky zone's meshes the game drew for this frame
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
                if (it != dynamics.end() && QueueBlas(it->geometry, true, &it->prebuild))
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
                // A loose replacement mesh for the StaticMeshActor's mesh standing there (pt_loose_assets.cpp): its part for
                // this section, or nothing where it has none; while it loads the section waits untraced
                LooseMeshUse use = LooseMeshUse::Original;
                LooseMeshPart part{};
                if (LooseMeshesOn() && !draw.sky && !draw.palette && frame.env.meshZones)
                    if (const std::string* mesh = frame.env.meshZones->MeshAt({ draw.localToWorld.m[3][0], draw.localToWorld.m[3][1],
                            draw.localToWorld.m[3][2] }))
                        use = LooseMeshFor(*mesh, draw.materialName, draw.geometryKey, part);
                if (use == LooseMeshUse::Wait)
                    continue;
                if (use == LooseMeshUse::Replace && part.vertices && part.indices && GatherLooseMesh(list, part, g))
                {
                    g.looseMaterial = part.material;
                    g.looseMesh = true;
                }
                else if (use != LooseMeshUse::Drop)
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
                if (Capture::LevelSky())
                {
                    levelSky.insert_or_assign(instance.instanceKey, instance);
                    skyDrawn.insert(instance.instanceKey);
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
        // The level's sky: its meshes the game did not draw for this frame, as it last drew them (where the sky zone is
        // drawn: the normal and night views)
        if (Capture::LevelSky() && (frame.camera.vision == VisionMode::Normal || frame.camera.vision == VisionMode::Night))
            for (const auto& [key, inst] : levelSky)
                if (!skyDrawn.contains(key))
                    frameInstances.push_back(inst);
        // Diagnostics (PT_DIAG=1): how many sky meshes the level's sky holds, as it changes (the survey's and the game's
        // own draws of one mesh are one)
        {
            static const bool diag = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG", b, sizeof(b)) > 0 && b[0] == '1'; }();
            static size_t logged = SIZE_MAX;
            if (diag && levelSky.size() != logged)
            {
                logged = levelSky.size();
                spdlog::info("LEVELSKYDIAG frame {}: the level's sky holds {} meshes, {} drawn by the game this frame", frame.index,
                    levelSky.size(), skyDrawn.size());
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
    // The relief region after the dynamic ones, and the stand-ins after the instances, only with
    // Graphics.PathTracingDisplacement
    const bool relief = DisplacementEnabled();
    const uint32_t tlasEntries = MaxInstances + (relief ? MaxReliefStandIns : 0);
    if (!CreateBuffer(vertexArena, static_cast<uint64_t>(ReliefBase + (relief ? ReliefUnits : 0)) * VertexStride,
            D3D12_HEAP_TYPE_DEFAULT, uav, "vertex arena") ||
        !CreateBuffer(indexArena, static_cast<uint64_t>(StaticIndices + DynamicIndices * FramesInFlight) * 4,
            D3D12_HEAP_TYPE_DEFAULT, uav, "index arena") ||
        !CreateBuffer(scratch, ScratchSize, D3D12_HEAP_TYPE_DEFAULT, uav, "BLAS scratch", D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
        return false;

    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO info{};
    const auto inputs = TlasInputs(tlasEntries);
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
            !CreateBuffer(instanceDescs[i], tlasEntries * sizeof(D3D12_RAYTRACING_INSTANCE_DESC), D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_FLAG_NONE, "instance descs") ||
            !CreateBuffer(records[i], MaxInstances * sizeof(InstanceRecord), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "instance records") ||
            !CreateBuffer(lightBuffers[i], MaxLights * sizeof(LightRecord), D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "lights") ||
            !CreateBuffer(lightGrids[i], (MaxGridWords + ReceiverWords) * sizeof(uint32_t), D3D12_HEAP_TYPE_UPLOAD,
                D3D12_RESOURCE_FLAG_NONE, "spatial light index"))
            return false;
    }
    if (relief)
    {
        if (!CreateBuffer(displaceScratch, DisplaceScratchBytes, D3D12_HEAP_TYPE_DEFAULT, uav, "relief scratch",
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS) ||
            !CreateBuffer(reliefLinks, static_cast<uint64_t>(ReliefLinkEntries) * ReliefLinkBytes, D3D12_HEAP_TYPE_DEFAULT, uav,
                "relief links", D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            return false;
        reliefLinksClear = true;
        reliefRanges.Reset(ReliefUnits);
    }
    return true;
}

void pt::bk::SceneBeginSlot()
{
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
    // Loose PBR sets and meshes decoded since the last frame, onto the GPU (pt_loose_assets.cpp)
    LooseUpdate(list);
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
    if (DisplacementEnabled())
        UpdateReliefMaps(list);

    frameInstances.clear();
    AddFrameDraws(list, unwrapper, frame);
    FollowActors(frame);
    UpdateRelief(list, frameInstances);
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
    uint32_t standIns = 0;
    reliefKeys.clear();
    for (uint32_t i = 0; i < count; ++i)
    {
        const Instance& inst = *submittedInstances[i];
        const bool standIn = !drawn[i] && zones && !inst.sky && !inst.inWorldSpace && zones->StandIn(inst.worldAnchor);
        WriteInstance(i, inst, drawn[i], standIn, layers[i], count, standIns);
    }
    if (DisplacementEnabled() && standIns != reliefInstancesLogged && frame.index >= reliefLogFrame + 300)
    {
        reliefInstancesLogged = standIns;
        reliefLogFrame = frame.index;
        spdlog::info("PathTracing: {} instances traced as relief, {} of them drawn this frame", standIns, reliefKeys.size());
    }
    out.skyGlow = false;
    out.ownWater = false;
    for (const Instance* inst : submittedInstances)
    {
        out.skyGlow = out.skyGlow || inst->skyGlow;
        out.ownWater = out.ownWater || (inst->deepWater && inst->translucent && inst->wetness >= 0.95f && Water::On());
    }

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
    desc.Inputs = TlasInputs(count + standIns);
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
    static const bool viewDiag = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG", b, sizeof(b)) > 0 && b[0] == '1'; }();
    if (viewDiag)
    {   // TEMP diagnostic: VIEWDIAG, what the traced scene holds per frame
        uint32_t sky = 0, skinned = 0, skinnedPolys = 0, frameOnly = 0, worldDrawn = 0, world = 0, translucent = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            const Instance* inst = submittedInstances[i];
            if (inst->sky)
                ++sky;
            else if (inst->receiverMask == CharacterReceiver)
            {
                ++skinned;
                skinnedPolys += inst->geometry.indexCount / 3;
            }
            else if (i < frameInstances.size())
                ++frameOnly;
            else
            {
                ++world;
                worldDrawn += drawn[i];
            }
            translucent += inst->translucent;
        }
        double colour = 0, reach = 0;
        uint32_t shadows = 0, cookies = 0, spots = 0;
        uint64_t hash = 1469598103934665603ull;
        for (uint32_t i = 0; i < out.lightCount; ++i)
        {
            const Light& l = frameLights[i];
            colour += l.color.x + l.color.y + l.color.z;
            reach += LightReach(l);
            shadows += l.castShadows;
            cookies += l.followsActor;
            spots += l.kind == LightKind::Spot;
            const float key[4]{ l.position.x, l.position.y, l.color.x + l.color.y + l.color.z, l.radius };
            for (float k : key)
                hash = (hash ^ std::bit_cast<uint32_t>(k)) * 1099511628211ull;
        }
        static std::unordered_set<uint64_t> lastDrawn;
        std::unordered_set<uint64_t> nowDrawn;
        std::string came, went;
        for (uint32_t i = frameInstances.size(); i < count; ++i)
            if (drawn[i])
            {
                const Instance* inst = submittedInstances[i];
                nowDrawn.insert(inst->instanceKey);
                if (!lastDrawn.contains(inst->instanceKey))
                    came += fmt::format("{}{}@{:.0f},{:.0f},{:.0f} ", inst->materialName, zones && zones->StandIn(inst->worldAnchor) ? "(standin)" : "",
                        inst->worldAnchor.x, inst->worldAnchor.y, inst->worldAnchor.z);
            }
        for (uint32_t i = frameInstances.size(); i < count; ++i)
            if (!drawn[i] && lastDrawn.contains(submittedInstances[i]->instanceKey))
                went += submittedInstances[i]->materialName + " ";
        lastDrawn.swap(nowDrawn);
        // MATDIAG: a remembered instance whose material values change from one frame to the next
        struct MatState
        {
            uint64_t material;
            float spec, maskScale, expScale, env, wet;
            const void* specMap;
            const void* normalMap;
            bool operator==(const MatState&) const = default;
        };
        static std::unordered_map<uint64_t, MatState> lastMat;
        std::string matChanges;
        for (uint32_t i = frameInstances.size(); i < count; ++i)
        {
            const Instance* inst = submittedInstances[i];
            const MatState now{ inst->materialHash, inst->specularStrength, inst->specularMaskScale, inst->specularExponentScale,
                inst->envReflectivity, inst->wetness, inst->specularMap, inst->normalMap };
            auto [it, added] = lastMat.try_emplace(inst->instanceKey, now);
            if (!added && !(it->second == now))
            {
                const MatState& was = it->second;
                matChanges += fmt::format("{}@{:.0f},{:.0f},{:.0f}{}: mat {:X}->{:X} spec {:.2f}->{:.2f} mask {:.2f}->{:.2f} env {:.2f}->{:.2f} "
                    "wet {:.2f}->{:.2f} specMap {}->{} normalMap {}->{}; ", inst->materialName, inst->worldAnchor.x, inst->worldAnchor.y,
                    inst->worldAnchor.z, drawn[i] ? "" : "(undrawn)", was.material, now.material, was.spec, now.spec, was.maskScale,
                    now.maskScale, was.env, now.env, was.wet, now.wet, was.specMap, now.specMap, was.normalMap, now.normalMap);
                it->second = now;
            }
        }
        if (!matChanges.empty())
            spdlog::info("MATDIAG f={} {}", frame.index, matChanges);
        if (!came.empty() || !went.empty())
            spdlog::info("DRAWDIAG f={} standIns={} came: {}| went: {}", frame.index, standIns, came, went);
        spdlog::info("VIEWDIAG f={} skyValid={} sky={} skinned={}/{}p frameOnly={} world={} drawn={} transl={} lights={} colour={:.3f} reach={:.0f} "
            "shadows={} cookies={} spots={} hash={:016X}", frame.index,
            frame.camera.sky.valid, sky, skinned, skinnedPolys, frameOnly, world, worldDrawn, translucent, out.lightCount, colour, reach, shadows,
            cookies, spots, hash);
    }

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
    levelSky.clear();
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
    reliefMeshes.clear();
    reliefKeys.clear();
    for (auto& chunk : reliefBlasChunks)
        Release(chunk);
    reliefBlasChunks.clear();
    reliefBlasRanges.clear();
    reliefBlasNew = {};
    reliefBlasBytes = 0;
    reliefDepth = -1.0f;
    reliefLinksClear = true;
    reliefStatusLogged.clear();
    reliefRanges.Reset(DisplacementEnabled() ? ReliefUnits : 0);
    reliefMeshesBuilt = 0;
    reliefTrianglesBuilt = 0;
    reliefInstancesLogged = 0;
    reliefLogFrame = 0;
    reliefFullLogged = false;
    noReliefLogged.clear();
    dynamicFrame = UINT64_MAX;
    logged = {};
    buildsSinceClear = 0;
    // The arenas are rewritten from offset 0 by the next gathers
    ResetTextureCache();
}

bool pt::Raster::HasRelief(uint64_t instanceKey)
{
    return instanceKey != 0 && reliefKeys.contains(instanceKey);
}

void pt::bk::ForgetTexture(void* texture)
{
    LooseForget(texture);   // a texture made at its address is another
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
    // The level's sky the same way: a mesh whose colour is gone is dropped until the game draws it again
    std::erase_if(levelSky, [&](auto& entry)
    {
        Instance& instance = entry.second;
        if (instance.albedo == texture)
            return true;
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
    if (const LooseMaterial* loose = LooseFor(inst))
    {
        out.looseSet = loose->name;
        out.looseMaps = { loose->albedo != NoTexture ? 'A' : '-', loose->normal != NoTexture ? 'N' : '-',
            loose->roughness != NoTexture ? 'R' : '-', loose->height != NoTexture ? 'H' : '-',
            loose->metalness != NoTexture ? 'M' : '-' };
    }
    out.valid = true;
    return true;
}

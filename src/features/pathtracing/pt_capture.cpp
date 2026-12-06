#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_addrs.h"
#include "pathtracing.hpp"
#include "pt_raster.hpp"
#include "pt_material.hpp"
#include "pt_material_overrides.hpp"
#include "pt_scene.hpp"
#include "pt_timing.hpp"

#include <d3d9.h>
#include <chrono>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <utility>

bool EditorLaunchRequested();

static Config::Value bPtNativeWaterGlass("Graphics", "PathTracingNativeWaterGlass", true);

// Capture of the main 3D view for the path tracer.
// RenderLevel (cdecl: FSceneNode*, FRenderInterface*, int) draws one view; the sky zone is a nested call. Its opaque
// lists go through DrawOpaque (cdecl, 3 args): on the SM3 path a depth prepass (PassMode 1, colour writes off), then
// the lit pass (PassMode 0) where each object gets a base draw (ONE/ZERO or no blending, RGBA written) followed by
// additive light draws. DrawTranslucent follows. Shadow maps, projectors and glow are drawn outside DrawOpaque.
// Draws reach D3D in FD3DRenderInterface::DrawPrimitive / DrawIndexedPrimitive (vtable slots 16 / 17). The device is
// PUREDEVICE, so state is read after the draw from UD3DRenderDevice's mirrors of what it applied.

namespace
{
    namespace ri
    {
        constexpr ptrdiff_t RenderDevice = 0x1A4;
        constexpr ptrdiff_t LocalToWorld = 0x1D0;   // FMatrix
    }

    namespace dev
    {
        constexpr ptrdiff_t DynamicVertices = 0x40AC;   // FD3DDynamicVertexStream*, D3D buffer at +0x24
        constexpr ptrdiff_t DynamicIndices  = 0x40B0;
        constexpr ptrdiff_t DynamicBuffer   = 0x24;
        constexpr ptrdiff_t BackBuffer      = 0x4B8C;
        constexpr ptrdiff_t SceneColor      = 0x4BF4;   // swapped for its MSAA surface by hdr_msaa
        constexpr ptrdiff_t Direct3DDevice  = 0x4D3C;
        constexpr ptrdiff_t States          = 0x5358;   // DWORD per engine render state index
        constexpr ptrdiff_t Streams         = 0x5668;   // { VB, stride } x 4, offsets are always 0
        constexpr ptrdiff_t Indices         = 0x568C;
        constexpr ptrdiff_t Textures        = 0x5690;
        constexpr ptrdiff_t StreamCount     = 0x56D4;
        constexpr ptrdiff_t BaseVertex      = 0x56D8;
        constexpr ptrdiff_t VertexShader     = 0x56E4;
        constexpr ptrdiff_t Declaration     = 0x56EC;
    }

    // Engine render state indices into dev::States
    enum State { Cull = 1, ColorWrite = 2, DepthWrite = 4, SrcBlend = 7, DestBlend = 8,
                 AlphaTest = 9, AlphaBlend = 10, AlphaFunc = 11, AlphaRef = 12 };

    namespace node
    {
        constexpr ptrdiff_t Viewport       = 0x04;
        constexpr ptrdiff_t WorldToCamera  = 0x0C;
        constexpr ptrdiff_t CameraToScreen = 0x8C;
        constexpr ptrdiff_t ViewOrigin     = 0x1CC;
        constexpr ptrdiff_t ViewZone       = 0x228;   // 0: RenderLevel walks every zone instead of the portals from the camera's
    }

    constexpr ptrdiff_t ViewportPrecaching = 0x198;   // RenderLevel puts no frustum in the zone volumes (10AFA3CD)

    constexpr ptrdiff_t ViewportActor = 0x30;
    constexpr ptrdiff_t RendMap = 0x428;            // PlayerController.RendMap
    constexpr ptrdiff_t EngineClient = 0x44;
    constexpr ptrdiff_t ClientViewports = 0x2C;
    constexpr ptrdiff_t EngineLevel = 0x17C;
    constexpr ptrdiff_t LevelActors = 0x28;

    template <typename T>
    T Read(const void* base, ptrdiff_t offset)
    {
        T value;
        std::memcpy(&value, static_cast<const uint8_t*>(base) + offset, sizeof(T));
        return value;
    }

    struct Attributes
    {
        pt::Attribute position, normal, texcoord;
        uint64_t layoutHash = 0;
        pt::Attribute blendIndices, blendWeights;
        bool skinned = false;
    };

    struct SeenDraw
    {
        uint32_t index = 0;
        int      score = -1;
    };

    struct UvRegs
    {
        int baseReg = -1;
        int normalReg = -1;
    };

    struct
    {
        int depth = 0;
        bool main = false;        // inside the main view's RenderLevel (tracing active)
        bool mainViewport = false;// inside the main gameplay viewport (even when PT is bypassed via F6)
        bool opaque = false;      // inside its DrawOpaque
        bool translucent = false; // inside its DrawTranslucent
        bool dirty = false;       // draws captured since the last composite
        unsigned thermalPasses = 0;
        std::unordered_set<pt::VisionMode> loggedFrames;
        std::unordered_set<pt::VisionMode> loggedFailures;
        uint8_t* renderInterface = nullptr;   // the main view's
        uintptr_t level = 0, levelInfo = 0;
        const uint32_t* primitives = nullptr;   // engine primitive type -> D3DPRIMITIVETYPE
        std::unordered_map<IDirect3DVertexDeclaration9*, Attributes> declarations;
        std::unordered_map<IDirect3DResource9*, uint64_t> bufferIds;
        std::unordered_map<IDirect3DVertexShader9*, bool> skinShaders;
        std::unordered_map<IDirect3DVertexShader9*, UvRegs> uvConstRegs;
        std::shared_ptr<pt::SkinPalette> palette;
        const uint8_t* paletteOwner = nullptr;
        std::unordered_map<uint64_t, SeenDraw> seenDraws;
        std::unordered_map<uint64_t, float> depthMasks;
        // Reflective/refractive translucent surfaces (SCX_glass_material, SCX_water_material, SCX_reflection_material)
        // captured during DrawTranslucent and fed into the next frame's TLAS so they get RT reflections/refraction & F8 picking.
        std::vector<pt::DrawPacket> nextTranslucentDraws;
        std::unordered_set<uint64_t> tracedTranslucentKeys;
        std::unordered_set<uint64_t> tracedTranslucentMats;
        std::unordered_set<uint64_t> seenTranslucentThisFrame;
        // Capture diagnostics, logged once per level
        uint32_t composites = 0;
        uint64_t rejectBlend = 0, rejectNoUv = 0, rejectAdditive = 0, decalDraws = 0, texgenDraws = 0;
        // The survey: the whole level drawn unseen now and then (Survey)
        bool     survey = false;        // inside it
        int      surveyNested = 0;      // in a view it nests (the sky zone), which is never traced
        uint32_t surveys = 0;           // done in this level
        uint32_t framesToSurvey = 0;    // until the level's survey
    } s;

    // One survey a level (loading a save loads the level again), once it has settled. It stalls that frame
    // (about 100 ms on Kokubo Sosho), so it is not repeated: the tracer drops what goes away on its own.
    constexpr uint32_t SurveyFirstFrames = 30;


    SafetyHookInline shRenderLevel{}, shOpaque{}, shEmfWorld{}, shTranslucent{}, shDraw{}, shDrawIndexed{}, shSkinPalette{};

    uint8_t* RenderDevice(const uint8_t* renderInterface)
    {
        return Read<uint8_t*>(renderInterface, ri::RenderDevice);
    }

    IDirect3DDevice9* Device(const uint8_t* renderDevice)
    {
        return Read<IDirect3DDevice9*>(renderDevice, dev::Direct3DDevice);
    }

    uint64_t Hash(const void* data, size_t size, uint64_t h = 14695981039346656037ull)
    {
        for (size_t i = 0; i < size; i++)
            h = (h ^ static_cast<const uint8_t*>(data)[i]) * 1099511628211ull;
        return h;
    }

    const Attributes& Describe(IDirect3DVertexDeclaration9* declaration)
    {
        auto [it, added] = s.declarations.try_emplace(declaration);
        if (!added)
            return it->second;

        D3DVERTEXELEMENT9 elements[MAXD3DDECLLENGTH + 1];
        UINT count = 0;
        if (FAILED(declaration->GetDeclaration(elements, &count)))
            return it->second;
        it->second.layoutHash = Hash(elements, count * sizeof(*elements));
        for (UINT i = 0; i < count && elements[i].Stream != 0xFF; i++)
        {
            const auto& e = elements[i];
            if (e.Usage == D3DDECLUSAGE_BLENDWEIGHT || e.Usage == D3DDECLUSAGE_BLENDINDICES)
                it->second.skinned = true;
            pt::Attribute a{ static_cast<uint8_t>(e.Stream), e.Offset, static_cast<D3DDECLTYPE>(e.Type) };
            if (e.UsageIndex != 0 || e.Stream >= pt::MaxStreams)
                continue;
            if (e.Usage == D3DDECLUSAGE_BLENDINDICES)
                it->second.blendIndices = a;
            else if (e.Usage == D3DDECLUSAGE_BLENDWEIGHT)
                it->second.blendWeights = a;
            else if (e.Usage == D3DDECLUSAGE_POSITION)
                it->second.position = a;
            else if (e.Usage == D3DDECLUSAGE_NORMAL)
                it->second.normal = a;
            else if (e.Usage == D3DDECLUSAGE_TEXCOORD)
                it->second.texcoord = a;
        }
        return it->second;
    }

    void* DynamicBuffer(const uint8_t* renderDevice, ptrdiff_t field)
    {
        auto stream = Read<const uint8_t*>(renderDevice, field);
        return stream ? Read<void*>(stream, dev::DynamicBuffer) : nullptr;
    }

    bool IsDummyWhite(IDirect3DBaseTexture9* tex)
    {
        if (!tex || tex->GetType() != D3DRTYPE_TEXTURE)
            return false;
        D3DSURFACE_DESC desc{};
        if (FAILED(static_cast<IDirect3DTexture9*>(tex)->GetLevelDesc(0, &desc)))
            return false;
        return desc.Width <= 8 && desc.Height <= 8 &&
            (desc.Format == D3DFMT_A8R8G8B8 || desc.Format == D3DFMT_X8R8G8B8);
    }

    IDirect3DBaseTexture9* BaseTexture(const uint8_t* rd)
    {
        auto base = Read<IDirect3DBaseTexture9*>(rd, dev::Textures);
        if (!base || base->GetType() != D3DRTYPE_TEXTURE || IsDummyWhite(base))
            return nullptr;
        return base;
    }

    // Detects environment reflection cubemaps bound by non-SM3 reflective shaders (mirrors, chrome, glass, water).
    // Stage 3 is skipped because SCCT uses stage 3 for its light attenuation cubemap.
    bool HasEnvironmentCubemap(const uint8_t* rd)
    {
        for (int stage : { 0, 1, 2, 4, 5, 6, 7, 8, 9 })
        {
            auto tex = Read<IDirect3DBaseTexture9*>(rd, dev::Textures + stage * sizeof(IDirect3DBaseTexture9*));
            if (tex && tex->GetType() == D3DRTYPE_CUBETEXTURE)
                return true;
        }
        return false;
    }

    uint64_t FallbackMaterialHash(IDirect3DBaseTexture9* albedo, bool hasCube)
    {
        if (!albedo)
            return hasCube ? 0xC0BE0001ull : 0ull;
        if (albedo->GetType() != D3DRTYPE_TEXTURE)
            return 0xC0BE0002ull;
        D3DSURFACE_DESC desc{};
        if (FAILED(static_cast<IDirect3DTexture9*>(albedo)->GetLevelDesc(0, &desc)))
            return 0;
        const uint32_t key[]{ desc.Width, desc.Height, static_cast<uint32_t>(desc.Format),
            static_cast<IDirect3DTexture9*>(albedo)->GetLevelCount(), hasCube ? 1u : 0u };
        return Hash(key, sizeof(key));
    }

    float ComputeAlphaRef(uint32_t refByte, uint32_t alphaFunc)
    {
        const uint32_t r = refByte & 0xFF;
        if (alphaFunc == D3DCMP_GREATER)
            return std::clamp((r + 0.5f) / 255.0f, 0.5f / 255.0f, 1.0f);
        return std::clamp(r / 255.0f, 1.0f / 255.0f, 1.0f);
    }

    int MaterialScore(const pt::DrawPacket& p, bool isAdditivePass)
    {
        int score = 0;
        if (p.sm3Material) score += 100;
        if (p.albedo && !IsDummyWhite(p.albedo)) score += 40;
        if (p.normalMap) score += 25;
        if (p.heightMap) score += 15;
        if (p.specularMap) score += 10;
        if (p.envReflectivity > 0.01f) score += 10;
        if (p.emissiveMap) score += 8;
        if (p.blend == pt::Blend::Masked) score += 5;
        if (!isAdditivePass) score += 2;
        return score;
    }

    uint64_t BufferId(IDirect3DResource9* buffer, bool& dynamic)
    {
        if (!buffer)
            return 0;
        auto [it, inserted] = s.bufferIds.try_emplace(buffer, 0);
        if (inserted)
        {
            // COM addresses can be recycled while the level's old BLAS is still cached.
            static constexpr GUID tag{ 0xe9bcbb78, 0x5775, 0x47e6, {0xa8,0x33,0x31,0xb7,0xd4,0x24,0x8e,0x28} };
            static uint64_t nextId = 1;
            DWORD size = sizeof(uint64_t);
            uint64_t id = 0;
            if (SUCCEEDED(buffer->GetPrivateData(tag, &id, &size)) && size == sizeof(id))
                it->second = id;
            else if (SUCCEEDED(buffer->SetPrivateData(tag, &nextId, sizeof(nextId), 0)))
                it->second = nextId++;
        }
        if (!it->second)
        {
            dynamic = true;
            return reinterpret_cast<uintptr_t>(buffer);
        }
        return it->second;
    }

    void IdentifyGeometry(pt::DrawPacket& p, const uint8_t* rd, uint64_t layoutHash)
    {
        const auto dynamicVertices = DynamicBuffer(rd, dev::DynamicVertices);
        const auto dynamicIndices = DynamicBuffer(rd, dev::DynamicIndices);
        p.dynamic |= dynamicIndices && p.indexBuffer == dynamicIndices;
        const uint32_t range[]{ static_cast<uint32_t>(p.primitive), static_cast<uint32_t>(p.baseVertex), p.startIndex,
            p.primitiveCount, p.minIndex, p.numVertices, static_cast<uint32_t>(p.indexFormat) };
        p.geometryKey = Hash(range, sizeof(range), layoutHash);
        const auto indices = BufferId(p.indexBuffer, p.dynamic);
        p.geometryKey = Hash(&indices, sizeof(indices), p.geometryKey);
        uint64_t posBufId = 0;
        for (auto attribute : { p.position, p.normal, p.texcoord })
        {
            if (attribute.type == D3DDECLTYPE_UNUSED)
                continue;
            const auto& stream = p.streams[attribute.stream];
            const auto vertices = BufferId(stream.buffer, p.dynamic);
            if (attribute.stream == p.position.stream && posBufId == 0)
                posBufId = vertices;
            p.geometryKey = Hash(&vertices, sizeof(vertices), p.geometryKey);
            p.geometryKey = Hash(&stream.stride, sizeof(stream.stride), p.geometryKey);
            p.dynamic |= dynamicVertices && stream.buffer == dynamicVertices;
        }

        // Layout-independent draw identity: same VB/IB + range + quantized transform.
        // Deduplicates multi-pass draws even when ambient/depth/SM3 passes use different vertex declarations.
        uint64_t idHash = Hash(range, sizeof(range));
        idHash = Hash(&indices, sizeof(indices), idHash);
        idHash = Hash(&posBufId, sizeof(posBufId), idHash);
        int32_t qMat[16];
        for (int r = 0; r < 4; ++r)
        {
            const float scale = (r == 3) ? 100.0f : 1000.0f;
            for (int c = 0; c < 4; ++c)
                qMat[r * 4 + c] = static_cast<int32_t>(std::lround(std::clamp(p.localToWorld.m[r][c] * scale, -2e9f, 2e9f)));
        }
        p.instanceKey = Hash(qMat, sizeof(qMat), idHash);
    }

    bool ReadStreams(pt::DrawPacket& p, const uint8_t* rd)
    {
        const auto streams = std::min<uint32_t>(Read<uint32_t>(rd, dev::StreamCount), pt::MaxStreams);
        for (uint32_t i = 0; i < streams; i++)
        {
            p.streams[i].buffer = Read<IDirect3DVertexBuffer9*>(rd, dev::Streams + 8 * i);
            p.streams[i].stride = Read<uint32_t>(rd, dev::Streams + 8 * i + 4);
            D3DVERTEXBUFFER_DESC desc{};
            if (p.streams[i].buffer && SUCCEEDED(p.streams[i].buffer->GetDesc(&desc)) && (desc.Usage & D3DUSAGE_DYNAMIC))
                p.dynamic = true;
        }
        return p.position.stream < streams && p.streams[p.position.stream].buffer;
    }

    uint64_t MaterialRange(const pt::DrawPacket& draw)
    {
        const uint32_t range[]{ static_cast<uint32_t>(draw.primitive), draw.startIndex, draw.primitiveCount,
            static_cast<uint32_t>(draw.baseVertex), draw.minIndex, draw.numVertices };
        auto key = Hash(range, sizeof(range));
        key = Hash(&draw.indexBuffer, sizeof(draw.indexBuffer), key);
        const auto& position = draw.streams[draw.position.stream];
        key = Hash(&position.buffer, sizeof(position.buffer), key);
        return Hash(&draw.localToWorld, sizeof(draw.localToWorld), key);
    }

    bool ReadIndices(pt::DrawPacket& draw, const uint8_t* rd, uint32_t minIndex, uint32_t numVertices)
    {
        if (numVertices == 0)
            return true;
        draw.indexBuffer = Read<IDirect3DIndexBuffer9*>(rd, dev::Indices);
        D3DINDEXBUFFER_DESC desc{};
        if (!draw.indexBuffer || FAILED(draw.indexBuffer->GetDesc(&desc)))
            return false;
        draw.indexFormat = desc.Format;
        draw.dynamic |= (desc.Usage & D3DUSAGE_DYNAMIC) != 0;
        draw.baseVertex = Read<int32_t>(rd, dev::BaseVertex);
        draw.minIndex = minIndex;
        draw.numVertices = numVertices;
        return true;
    }

    // Detects `dp4 o0.x, v*, cN` (Base UV) and `dp4 o1.x, v*, cM` (Normal/Height UV) in a D3D9 SM3 vertex shader.
    UvRegs UvTransformRegisters(IDirect3DVertexShader9* shader)
    {
        if (!shader)
            return {};
        auto [it, added] = s.uvConstRegs.try_emplace(shader);
        if (!added)
            return it->second;

        UINT bytes = 0;
        if (FAILED(shader->GetFunction(nullptr, &bytes)) || bytes % sizeof(DWORD) || bytes > 65536 || bytes < 8)
            return {};
        std::vector<DWORD> words(bytes / sizeof(DWORD));
        if (FAILED(shader->GetFunction(words.data(), &bytes)))
            return {};

        size_t i = 1; // skip version token
        while (i < words.size())
        {
            const DWORD tok = words[i];
            const DWORD op = tok & D3DSI_OPCODE_MASK;
            if (op == D3DSIO_END)
                break;
            if (op == D3DSIO_COMMENT)
            {
                const DWORD commentLen = (tok & D3DSI_COMMENTSIZE_MASK) >> D3DSI_COMMENTSIZE_SHIFT;
                i += 1 + commentLen;
                continue;
            }
            const DWORD instLen = (tok & D3DSI_INSTLENGTH_MASK) >> D3DSI_INSTLENGTH_SHIFT;
            if (op == D3DSIO_DP4 && instLen >= 3 && i + 3 < words.size())
            {
                const DWORD dst  = words[i + 1];
                const DWORD src1 = words[i + 3];
                const DWORD dstType = ((dst & D3DSP_REGTYPE_MASK) >> D3DSP_REGTYPE_SHIFT) |
                                      ((dst & D3DSP_REGTYPE_MASK2) >> D3DSP_REGTYPE_SHIFT2);
                const DWORD dstNum  = dst & D3DSP_REGNUM_MASK;
                const DWORD dstMask = (dst >> 16) & 0xF;
                const DWORD src1Type = ((src1 & D3DSP_REGTYPE_MASK) >> D3DSP_REGTYPE_SHIFT) |
                                       ((src1 & D3DSP_REGTYPE_MASK2) >> D3DSP_REGTYPE_SHIFT2);
                const DWORD src1Num  = src1 & D3DSP_REGNUM_MASK;
                if (dstType == D3DSPR_OUTPUT && dstMask == 1 && src1Type == D3DSPR_CONST && src1Num <= 254)
                {
                    if (dstNum == 0 && it->second.baseReg < 0)
                        it->second.baseReg = static_cast<int>(src1Num);
                    else if (dstNum == 1 && it->second.normalReg < 0)
                        it->second.normalReg = static_cast<int>(src1Num);
                }
            }
            i += 1 + instLen;
        }
        return it->second;
    }

    bool RetailSkinShader(IDirect3DVertexShader9* shader)
    {
        if (!shader)
            return false;
        auto [it, added] = s.skinShaders.try_emplace(shader, false);
        if (!added)
            return it->second;

        UINT bytes = 0;
        if (FAILED(shader->GetFunction(nullptr, &bytes)) || bytes % sizeof(DWORD) || bytes > 65536)
            return false;
        std::vector<DWORD> words(bytes / sizeof(DWORD));
        if (words.empty() || FAILED(shader->GetFunction(words.data(), &bytes)))
            return false;
        size_t first = 1;
        while (first < words.size() && (words[first] & D3DSI_OPCODE_MASK) == D3DSIO_DCL)
            first += 1 + ((words[first] & D3DSI_INSTLENGTH_MASK) >> D3DSI_INSTLENGTH_SHIFT);

        // All nine retail SM2/SM3 skinned vertex shaders share the same 100 instruction DWORDs:
        // four weights times three palette rows, then dp4 of the input position with each row.
        constexpr size_t skinWords = 100;
        it->second = first <= words.size() && words.size() - first >= skinWords &&
            Hash(words.data() + first, skinWords * sizeof(DWORD)) == 0x08ed0fb70f9b9bd4ull;
        return it->second;
    }

    HRESULT __fastcall SetSkinPalette(uint8_t* self, void*, const pt::Float4* rows, uint32_t bones)
    {
        const auto hr = shSkinPalette.thiscall<HRESULT>(self, rows, bones);
        s.paletteOwner = self;
        if (FAILED(hr) || !rows || !bones || bones > pt::MaxPaletteRows / 3)
            s.palette.reset();
        else if (s.palette && s.palette.use_count() == 1)
            s.palette->assign(rows, rows + 3 * bones);
        else
            s.palette = std::make_shared<pt::SkinPalette>(rows, rows + 3 * bones);
        return hr;
    }

    bool BindSkin(pt::DrawPacket& draw, const Attributes& attributes, const uint8_t* renderInterface, const uint8_t* rd)
    {
        if (s.paletteOwner != renderInterface || !s.palette || attributes.blendIndices.type == D3DDECLTYPE_UNUSED ||
            attributes.blendWeights.type == D3DDECLTYPE_UNUSED || !RetailSkinShader(Read<IDirect3DVertexShader9*>(rd, dev::VertexShader)))
            return false;
        draw.palette = s.palette;
        draw.blendIndices = attributes.blendIndices;
        draw.blendWeights = attributes.blendWeights;
        draw.dynamic = true;
        return true;
    }

    void CaptureDraw(const uint8_t* renderInterface, int engineType, uint32_t start, uint32_t primitives,
                     uint32_t minIndex, uint32_t numVertices)
    {
        const pt::Timing::Span span(pt::Timing::Cpu_Capture);
        auto rd = RenderDevice(renderInterface);
        auto state = [rd](State i) { return Read<uint32_t>(rd, dev::States + 4 * i); };

        const bool sensor = pt::UsesSensorMaterials(pt::Capture::Current().camera.vision);
        const uint32_t alphaFunc = state(AlphaFunc);
        const uint32_t alphaRefByte = state(AlphaRef) & 0xFF;
        const bool alphaTestCuts = state(AlphaTest) &&
            ((alphaFunc == D3DCMP_GREATEREQUAL && alphaRefByte > 0) || alphaFunc == D3DCMP_GREATER);
        const bool maskPass = !sensor && alphaTestCuts && state(DepthWrite) && (state(ColorWrite) & 7) == 0;
        if (!s.opaque && !maskPass)
            return;
        if (!sensor && !maskPass && (state(ColorWrite) & 7) != 7)
            return;
        const bool isAdditivePass = state(AlphaBlend) && state(SrcBlend) == D3DBLEND_ONE && state(DestBlend) == D3DBLEND_ONE;
        // Alpha-blended decals (puddles, dirt, posters, blood) drawn over opaque geometry inside DrawOpaque. The traced
        // image replaces everything DrawOpaque wrote, so they have to be traced or they vanish.
        const bool isDecalBlend = !sensor && !maskPass && state(AlphaBlend) &&
            state(SrcBlend) == D3DBLEND_SRCALPHA && state(DestBlend) == D3DBLEND_INVSRCALPHA;
        if (!sensor && !maskPass && !isDecalBlend && state(AlphaBlend) && (state(SrcBlend) != D3DBLEND_ONE ||
            (state(DestBlend) != D3DBLEND_ZERO && state(DestBlend) != D3DBLEND_ONE)))
        {
            ++s.rejectBlend;
            return;
        }

        pt::DrawPacket p;
        // The sensor passes bind the heat/electronics lookup instead of a diffuse material.
        p.albedo = sensor ? nullptr : BaseTexture(rd);
        p.primitive = static_cast<D3DPRIMITIVETYPE>(s.primitives[engineType]);
        if (p.primitive != D3DPT_TRIANGLELIST && p.primitive != D3DPT_TRIANGLESTRIP && p.primitive != D3DPT_TRIANGLEFAN)
            return;

        auto declaration = Read<IDirect3DVertexDeclaration9*>(rd, dev::Declaration);
        if (!declaration)
            return;
        const auto& attributes = Describe(declaration);
        if (attributes.position.type == D3DDECLTYPE_UNUSED)
            return;
        auto vs = Read<IDirect3DVertexShader9*>(rd, dev::VertexShader);
        const UvRegs uvRegs = vs ? UvTransformRegisters(vs) : UvRegs{};
        // Terrain and other texgen meshes carry no TEXCOORD; their vertex shader projects the position through
        // the base UV matrix instead (dp4 o0.x, v0, cN), so the position stream doubles as the UV source.
        const bool texgenFromPosition = attributes.texcoord.type == D3DDECLTYPE_UNUSED && uvRegs.baseReg >= 0;
        if (!sensor && attributes.texcoord.type == D3DDECLTYPE_UNUSED && !texgenFromPosition)
        {
            ++s.rejectNoUv;
            return;
        }
        if (attributes.skinned && !BindSkin(p, attributes, renderInterface, rd))
            return;
        p.position = attributes.position;
        p.normal = attributes.normal;
        p.texcoord = texgenFromPosition ? attributes.position : attributes.texcoord;
        bool gotUvMatrix = false;
        bool gotNormalUvMatrix = false;
        if (vs)
        {
            auto readUvPair = [&](int reg, pt::Float4& outU, pt::Float4& outV) -> bool
            {
                if (reg < 0)
                    return false;
                float rows[8]{};
                if (FAILED(Device(rd)->GetVertexShaderConstantF(static_cast<UINT>(reg), rows, 2)))
                    return false;
                const float lenU = rows[0] * rows[0] + rows[1] * rows[1];
                const float lenV = rows[4] * rows[4] + rows[5] * rows[5];
                if (!std::isfinite(lenU) || !std::isfinite(lenV) || lenU <= 1e-12f || lenV <= 1e-12f)
                    return false;
                outU = { rows[0], rows[1], rows[2], rows[3] };
                outV = { rows[4], rows[5], rows[6], rows[7] };
                return true;
            };
            gotUvMatrix = readUvPair(uvRegs.baseReg, p.texcoordU, p.texcoordV);
            gotNormalUvMatrix = readUvPair(uvRegs.normalReg, p.normalUvU, p.normalUvV);
        }
        if (!gotUvMatrix && p.texcoord.type == D3DDECLTYPE_SHORT2)
        {
            // Static mesh UVs use signed fixed point with eleven fractional bits.
            constexpr float unit = 1.0f / 2048.0f;
            p.texcoordU = { unit, 0, 0, 0 };
            p.texcoordV = { 0, unit, 0, 0 };
        }
        if (!gotNormalUvMatrix)
        {
            p.normalUvU = p.texcoordU;
            p.normalUvV = p.texcoordV;
        }

        if (!ReadStreams(p, rd) || !ReadIndices(p, rd, minIndex, numVertices))
            return;
        p.startIndex = start;
        p.primitiveCount = primitives;
        std::memcpy(&p.localToWorld, renderInterface + ri::LocalToWorld, sizeof(p.localToWorld));

        // A lit pass can rely on the depth prepass for punch-through. Its vertex declaration
        // can differ, so match the position and index range plus transform.
        if (maskPass)
        {
            s.depthMasks[MaterialRange(p)] = ComputeAlphaRef(alphaRefByte, alphaFunc);
            return;
        }

        if (!sensor)
        {
            pt::Material::Capture(p, renderInterface);
            const auto special = pt::Material::ActiveKind(renderInterface);
            const bool isSpecial = (special == pt::Material::Kind::Glass || special == pt::Material::Kind::Water || special == pt::Material::Kind::Reflection);
            const bool hasCube = HasEnvironmentCubemap(rd);
            if (!p.albedo && !hasCube && !isSpecial)
                return;
            // Only fixed-function / SM2 reflective shaders bind an environment cube outside stage 3; the SM3 path
            // reports its real EnvBrightness through pt::Material::Capture.
            if (hasCube && !p.sm3Material && p.envReflectivity < 0.01f)
                p.envReflectivity = !p.albedo ? 0.85f : 0.45f;
            if (p.materialHash == 0)
            {
                p.materialHash = FallbackMaterialHash(p.albedo, hasCube);
                if (p.materialName.empty())
                    p.materialName = !p.albedo && hasCube ? "CUBEMAP_MIRROR" : "TEX_MATERIAL";
            }
        }

        if (alphaTestCuts)
        {
            if (sensor)
                return; // the sensor lookup cannot supply the material's cutout mask
            p.blend = pt::Blend::Masked;
            p.alphaRef = std::max(p.alphaRef, ComputeAlphaRef(alphaRefByte, alphaFunc));
        }
        else if (!sensor && p.blend != pt::Blend::Masked && !s.depthMasks.empty())
        {
            auto mask = s.depthMasks.find(MaterialRange(p));
            if (mask != s.depthMasks.end())
            {
                p.blend = pt::Blend::Masked;
                p.alphaRef = mask->second;
            }
        }
        // The engine culls CW; a two-sided material is drawn twice, CCW first, and the second draw is dropped below
        p.twoSided = state(Cull) != D3DCULL_CW;
        if (isDecalBlend)
        {
            p.blend = pt::Blend::Decal;
            p.surfaceOffset = 0.3f;
        }
        if (texgenFromPosition)
            ++s.texgenDraws;

        IdentifyGeometry(p, rd, attributes.layoutHash);
        // Geometry rebuilt every frame (particles, skinned characters) is only traced as the game draws it
        if (s.survey && (p.dynamic || p.palette))
            return;
        p.surveyed = s.survey;
        const int score = MaterialScore(p, isAdditivePass);

        // Deduplicate multi-pass draws by layout-independent instanceKey.
        // If a richer pass arrives later (e.g. DrawBasicSM3 with normals/height/env after an ambient pass),
        // upgrade the existing draw in-place rather than inserting duplicate coplanar geometry.
        if (!p.dynamic || p.palette)
        {
            auto it = s.seenDraws.find(p.instanceKey);
            if (it != s.seenDraws.end())
            {
                // A blended overlay pass of an already captured mesh never replaces its opaque surface
                if (isDecalBlend)
                    return;
                const auto& prev = pt::Capture::Current().draws[it->second.index];
                if (score > it->second.score)
                {
                    if (prev.blend == pt::Blend::Masked && p.blend != pt::Blend::Masked)
                    {
                        p.blend = pt::Blend::Masked;
                        p.alphaRef = prev.alphaRef;
                    }
                    pt::Capture::ReplaceDraw(it->second.index, p);
                    it->second.score = score;
                    if (p.dynamic)
                        pt::Backend::OnDynamicDraw(Device(rd), p, it->second.index);
                }
                else if (p.blend == pt::Blend::Masked && prev.blend != pt::Blend::Masked)
                {
                    auto upgraded = prev;
                    upgraded.blend = pt::Blend::Masked;
                    upgraded.alphaRef = p.alphaRef;
                    pt::Capture::ReplaceDraw(it->second.index, upgraded);
                }
                return;
            }
        }
        // Every lit object gets a base pass before its additive light passes. A draw whose first appearance is
        // additive has no base: light cones, glow cards, fog sheets. Tracing those as solid surfaces turns them into
        // lit blobs, and the game still draws them itself.
        if (isAdditivePass && !p.palette)
        {
            ++s.rejectAdditive;
            return;
        }
        if (isDecalBlend)
            ++s.decalDraws;

        pt::Capture::AddDraw(p);
        const uint32_t drawIndex = static_cast<uint32_t>(pt::Capture::Current().draws.size() - 1);
        if (!p.dynamic || p.palette)
            s.seenDraws.emplace(p.instanceKey, SeenDraw{ drawIndex, score });
        s.dirty = true;
        if (p.dynamic)
            pt::Backend::OnDynamicDraw(Device(rd), p, drawIndex);
    }

    // Captures SCX_glass_material (bottles, windows), SCX_water_material (pools, puddles), and SCX_reflection_material
    // AFTER shDraw/shDrawIndexed has flushed UD3DRenderDevice's stream/index/declaration mirrors.
    void CaptureTranslucentDraw(const uint8_t* renderInterface, int engineType, uint32_t start, uint32_t primitives,
                                uint32_t minIndex, uint32_t numVertices)
    {
        const pt::Timing::Span span(pt::Timing::Cpu_Capture);
        if (pt::UsesSensorMaterials(pt::Capture::Current().camera.vision))
            return;

        const auto matKind = pt::Material::ActiveKind(renderInterface);
        if (matKind != pt::Material::Kind::Glass && matKind != pt::Material::Kind::Water && matKind != pt::Material::Kind::Reflection)
            return;

        auto rd = RenderDevice(renderInterface);
        auto state = [rd](State i) { return Read<uint32_t>(rd, dev::States + 4 * i); };
        if ((state(ColorWrite) & 7) != 7)
            return;

        pt::DrawPacket p;
        p.primitive = static_cast<D3DPRIMITIVETYPE>(s.primitives[engineType]);
        if (p.primitive != D3DPT_TRIANGLELIST && p.primitive != D3DPT_TRIANGLESTRIP && p.primitive != D3DPT_TRIANGLEFAN)
            return;

        auto declaration = Read<IDirect3DVertexDeclaration9*>(rd, dev::Declaration);
        if (!declaration)
            return;
        const auto& attributes = Describe(declaration);
        if (attributes.position.type == D3DDECLTYPE_UNUSED)
            return;
        if (attributes.skinned && !BindSkin(p, attributes, renderInterface, rd))
            return;
        p.position = attributes.position;
        p.normal = attributes.normal;
        p.texcoord = attributes.texcoord;

        bool gotUvMatrix = false;
        bool gotNormalUvMatrix = false;
        if (auto vs = Read<IDirect3DVertexShader9*>(rd, dev::VertexShader))
        {
            const auto uvRegs = UvTransformRegisters(vs);
            auto readUvPair = [&](int reg, pt::Float4& outU, pt::Float4& outV) -> bool
            {
                if (reg < 0)
                    return false;
                float rows[8]{};
                if (FAILED(Device(rd)->GetVertexShaderConstantF(static_cast<UINT>(reg), rows, 2)))
                    return false;
                const float lenU = rows[0] * rows[0] + rows[1] * rows[1];
                const float lenV = rows[4] * rows[4] + rows[5] * rows[5];
                if (!std::isfinite(lenU) || !std::isfinite(lenV) || lenU <= 1e-12f || lenV <= 1e-12f)
                    return false;
                outU = { rows[0], rows[1], rows[2], rows[3] };
                outV = { rows[4], rows[5], rows[6], rows[7] };
                return true;
            };
            gotUvMatrix = readUvPair(uvRegs.baseReg, p.texcoordU, p.texcoordV);
            gotNormalUvMatrix = readUvPair(uvRegs.normalReg, p.normalUvU, p.normalUvV);
        }
        if (!gotUvMatrix && p.texcoord.type == D3DDECLTYPE_SHORT2)
        {
            constexpr float unit = 1.0f / 2048.0f;
            p.texcoordU = { unit, 0, 0, 0 };
            p.texcoordV = { 0, unit, 0, 0 };
        }
        if (!gotNormalUvMatrix)
        {
            p.normalUvU = p.texcoordU;
            p.normalUvV = p.texcoordV;
        }

        if (!ReadStreams(p, rd) || !ReadIndices(p, rd, minIndex, numVertices))
            return;
        p.startIndex = start;
        p.primitiveCount = primitives;
        std::memcpy(&p.localToWorld, renderInterface + ri::LocalToWorld, sizeof(p.localToWorld));

        // Do NOT read BaseTexture(rd) here: stage 0 often holds a stale texture from the previous
        // camera-sorted draw, causing water/glass to flicker between random textures as the camera moves.
        // pt::Material::Capture() populates draw.albedo exclusively from the material's own Base texture.
        p.albedo = nullptr;
        p.blend = (matKind == pt::Material::Kind::Reflection) ? pt::Blend::Opaque : pt::Blend::Translucent;
        p.tint = { 0.85f, 0.90f, 0.92f, 0.25f };
        p.envReflectivity = 0.72f;
        p.specularStrength = 0.88f;
        p.specularExponent = 148.0f;
        p.materialType = 2;
        pt::Material::Capture(p, renderInterface);
        if (matKind != pt::Material::Kind::Reflection)
            p.blend = pt::Blend::Translucent;
        if (p.materialHash == 0)
        {
            p.materialHash = FallbackMaterialHash(p.albedo, true);
            if (p.materialName.empty())
                p.materialName = (matKind == pt::Material::Kind::Water) ? "SCX_WATER" : "SCX_GLASS";
        }
        p.twoSided = state(Cull) != D3DCULL_CW;
        IdentifyGeometry(p, rd, attributes.layoutHash);

        // Deduplicate multi-pass translucent draws within the same frame
        if (s.seenTranslucentThisFrame.insert(p.instanceKey).second)
        {
            const uint32_t nextIndex = static_cast<uint32_t>(s.nextTranslucentDraws.size());
            s.nextTranslucentDraws.push_back(p);
            if (p.dynamic)
                pt::Backend::OnDynamicDraw(Device(rd), p, nextIndex, pt::Capture::Current().index + 1);
        }
    }

    // Repeats an opaque-pass draw of the main view into the raster layers (pt_raster.cpp)
    void RedrawRaster(const uint8_t* self, int type, pt::Raster::Draw draw)
    {
        const auto vision = pt::Capture::Current().camera.vision;
        if (!s.opaque || (vision != pt::VisionMode::Normal && vision != pt::VisionMode::Night))
            return;
        const pt::Timing::Span span(pt::Timing::Cpu_Raster);
        auto rd = RenderDevice(self);
        auto state = [rd](State i) { return Read<uint32_t>(rd, dev::States + 4 * i); };
        const uint32_t alphaFunc = state(AlphaFunc);
        draw.colourWrite = state(ColorWrite);
        draw.alphaBlend = state(AlphaBlend) != 0;
        draw.srcBlend = state(SrcBlend);
        draw.destBlend = state(DestBlend);
        draw.alphaTest = state(AlphaTest) &&
            ((alphaFunc == D3DCMP_GREATEREQUAL && (state(AlphaRef) & 0xFF) > 0) || alphaFunc == D3DCMP_GREATER);
        draw.depthWrite = state(DepthWrite) != 0;
        draw.primitive = static_cast<D3DPRIMITIVETYPE>(s.primitives[type]);
        draw.baseVertex = draw.indexed ? Read<int32_t>(rd, dev::BaseVertex) : 0;
        const uint32_t range[]{ draw.indexed, draw.start, draw.count, static_cast<uint32_t>(draw.baseVertex), draw.minIndex };
        const void* buffers[]{ Read<void*>(rd, dev::Indices), Read<void*>(rd, dev::Streams) };
        draw.geometryKey = Hash(buffers, sizeof(buffers), Hash(range, sizeof(range), Hash(self + ri::LocalToWorld, sizeof(pt::Float4x4))));
        std::memcpy(draw.localToWorld, self + ri::LocalToWorld, sizeof(draw.localToWorld));
        pt::Raster::OnDraw(Device(rd), draw);
    }

    bool LitWorldDraw(IDirect3DDevice9* device)
    {
        IDirect3DPixelShader9* ps = nullptr;
        if (FAILED(device->GetPixelShader(&ps)) || !ps)
            return false;
        const bool world = pt::Raster::LitWorldShader(ps);
        ps->Release();
        return world;
    }

    // Projected spot lights of the lit world shader (b4..b6): the texture on s5..s7 and the projection the vertex
    // shader computes from c103..c117, five registers per light (position, u, v, distance, w) in object space.
    void CaptureCookies(const uint8_t* self)
    {
        const pt::Timing::Span span(pt::Timing::Cpu_Cookies);
        constexpr UINT FirstSpot = 4, FirstSampler = 5, FirstRegister = 103, Spots = 3, RegistersPerSpot = 5;
        auto* device = Device(RenderDevice(self));
        BOOL spots[Spots]{};
        if (!LitWorldDraw(device) || FAILED(device->GetPixelShaderConstantB(FirstSpot, spots, Spots)) || !(spots[0] || spots[1] || spots[2]))
            return;
        pt::Float4 c[Spots * RegistersPerSpot];
        pt::Float4x4 toWorld, toObject;
        std::memcpy(&toWorld, self + ri::LocalToWorld, sizeof(toWorld));
        if (FAILED(device->GetVertexShaderConstantF(FirstRegister, &c[0].x, Spots * RegistersPerSpot)) ||
            !pt::InverseAffine(toWorld, toObject))
            return;
        for (UINT k = 0; k < Spots; ++k)
        {
            IDirect3DBaseTexture9* texture = nullptr;
            if (!spots[k] || FAILED(device->GetTexture(FirstSampler + k, &texture)) || !texture)
                continue;
            D3DSURFACE_DESC desc{};
            // A render target would be stale by the time the tracer copies it
            const bool usable = texture->GetType() == D3DRTYPE_TEXTURE &&
                SUCCEEDED(static_cast<IDirect3DTexture9*>(texture)->GetLevelDesc(0, &desc)) && !(desc.Usage & D3DUSAGE_RENDERTARGET);
            if (usable)
            {
                const pt::Float4* r = c + k * RegistersPerSpot;
                const auto& m = toWorld.m;
                pt::SpotCookie cookie;
                cookie.position = { r[0].x * m[0][0] + r[0].y * m[1][0] + r[0].z * m[2][0] + m[3][0],
                                    r[0].x * m[0][1] + r[0].y * m[1][1] + r[0].z * m[2][1] + m[3][1],
                                    r[0].x * m[0][2] + r[0].y * m[1][2] + r[0].z * m[2][2] + m[3][2] };
                cookie.texture = texture;
                cookie.u = pt::Pullback(toObject, r[1]);
                cookie.v = pt::Pullback(toObject, r[2]);
                cookie.w = pt::Pullback(toObject, r[4]);
                pt::Capture::AddCookie(cookie);
            }
            texture->Release();
        }
    }

    bool ShouldSuppressTranslucentDraw(const uint8_t* self)
    {
        if (pt::Capture::GameDrawsTranslucency() || !s.main || s.depth != 1 || !s.translucent || self != s.renderInterface)
            return false;
        if (pt::UsesSensorMaterials(pt::Capture::Current().camera.vision))
            return false;
        const auto kind = pt::Material::ActiveKind(self);
        return (kind == pt::Material::Kind::Glass || kind == pt::Material::Kind::Water || kind == pt::Material::Kind::Reflection) &&
               !s.tracedTranslucentKeys.empty();
    }


    // A survey draw still goes through the engine, which applies its pending state there, but writes nothing
    template <typename Draw>
    void SurveyDraw(const uint8_t* self, Draw&& draw)
    {
        auto* dev = Device(RenderDevice(self));
        static constexpr RECT emptyScissor{ 0, 0, 0, 0 };
        dev->SetScissorRect(&emptyScissor);
        dev->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
        draw();
        dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
    }

    void __fastcall DrawPrimitive(uint8_t* self, void*, int type, int firstVertex, int primitives)
    {
        if (s.survey)
        {
            SurveyDraw(self, [&] { shDraw.thiscall<void>(self, type, firstVertex, primitives); });
            if (s.surveyNested == 0 && !s.translucent && self == s.renderInterface && type >= 0 && firstVertex >= 0 && primitives > 0)
                CaptureDraw(self, type, firstVertex, primitives, 0, 0);
            return;
        }
        const bool suppress = ShouldSuppressTranslucentDraw(self);
        auto* dev = suppress ? Device(RenderDevice(self)) : nullptr;
        if (dev)
        {
            static constexpr RECT emptyScissor{ 0, 0, 0, 0 };
            dev->SetScissorRect(&emptyScissor);
            dev->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
            dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
        }
        shDraw.thiscall<void>(self, type, firstVertex, primitives);
        if (dev)
        {
            dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0Fu);
        }

        if (s.main && s.depth == 1 && self == s.renderInterface && type >= 0 && firstVertex >= 0 && primitives > 0)
        {
            RedrawRaster(self, type, { .start = static_cast<UINT>(firstVertex), .count = static_cast<UINT>(primitives) });
            if (s.translucent)
                CaptureTranslucentDraw(self, type, firstVertex, primitives, 0, 0);
            else
            {
                CaptureDraw(self, type, firstVertex, primitives, 0, 0);
                CaptureCookies(self);
            }
        }
    }

    void __fastcall DrawIndexedPrimitive(uint8_t* self, void*, int type, int firstIndex, int primitives, int minIndex, int maxIndex)
    {
        if (s.survey)
        {
            SurveyDraw(self, [&] { shDrawIndexed.thiscall<void>(self, type, firstIndex, primitives, minIndex, maxIndex); });
            if (s.surveyNested == 0 && !s.translucent && self == s.renderInterface && type >= 0 && firstIndex >= 0 &&
                primitives > 0 && minIndex >= 0 && maxIndex >= minIndex)
                CaptureDraw(self, type, firstIndex, primitives, minIndex, static_cast<uint32_t>(maxIndex) - minIndex + 1);
            return;
        }
        const bool suppress = ShouldSuppressTranslucentDraw(self);
        auto* dev = suppress ? Device(RenderDevice(self)) : nullptr;
        if (dev)
        {
            static constexpr RECT emptyScissor{ 0, 0, 0, 0 };
            dev->SetScissorRect(&emptyScissor);
            dev->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
            dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
        }
        shDrawIndexed.thiscall<void>(self, type, firstIndex, primitives, minIndex, maxIndex);
        if (dev)
        {
            dev->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            dev->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0Fu);
        }

        if (s.main && s.depth == 1 && self == s.renderInterface && type >= 0 && firstIndex >= 0 && primitives > 0 && minIndex >= 0 && maxIndex >= minIndex)
        {
            RedrawRaster(self, type, { .indexed = true, .minIndex = static_cast<UINT>(minIndex),
                .numVertices = static_cast<UINT>(maxIndex - minIndex + 1), .start = static_cast<UINT>(firstIndex),
                .count = static_cast<UINT>(primitives) });
            if (s.translucent)
                CaptureTranslucentDraw(self, type, firstIndex, primitives, minIndex, static_cast<uint32_t>(maxIndex) - minIndex + 1);
            else
            {
                CaptureDraw(self, type, firstIndex, primitives, minIndex, static_cast<uint32_t>(maxIndex) - minIndex + 1);
                CaptureCookies(self);
            }
        }
    }

    uint8_t* MainViewport()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto client = engine ? Read<uint8_t*>(engine, EngineClient) : nullptr;
        auto viewports = client && Read<int>(client, ClientViewports + sizeof(void*)) > 0
            ? Read<uint8_t**>(client, ClientViewports) : nullptr;
        return viewports ? viewports[0] : nullptr;
    }

    void CheckLevel()
    {
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto level = engine ? Read<uintptr_t>(engine, EngineLevel) : 0;
        auto levelPtr = reinterpret_cast<void*>(level);
        auto actors = levelPtr && Read<int>(levelPtr, LevelActors + sizeof(void*)) > 0
            ? Read<uintptr_t*>(levelPtr, LevelActors) : nullptr;
        auto info = actors ? actors[0] : 0;
        if (level == s.level && info == s.levelInfo)
            return;
        s.level = level;
        s.levelInfo = info;
        s.composites = 0;
        s.rejectBlend = s.rejectNoUv = s.rejectAdditive = s.decalDraws = s.texgenDraws = 0;
        s.surveys = 0;
        s.framesToSurvey = SurveyFirstFrames;
        s.nextTranslucentDraws.clear();
        s.tracedTranslucentKeys.clear();
        s.tracedTranslucentMats.clear();
        pt::Capture::LevelChanged();
        spdlog::info("PtCapture: level changed, GLevel {:08X}", level);
    }

    bool SurfaceSize(IDirect3DSurface9* surface, UINT& width, UINT& height)
    {
        D3DSURFACE_DESC desc{};
        if (!surface || FAILED(surface->GetDesc(&desc)))
            return false;
        width = desc.Width;
        height = desc.Height;
        return true;
    }

    bool GameplayView(pt::VisionMode vision)
    {
        return vision == pt::VisionMode::Normal || vision == pt::VisionMode::Thermal ||
               vision == pt::VisionMode::Night || vision == pt::VisionMode::EMF;
    }

    bool BeginMain(const uint8_t* sceneNode, const uint8_t* renderInterface)
    {
        auto viewport = Read<uint8_t*>(sceneNode, node::Viewport);
        if (!viewport || viewport != MainViewport())
            return false;
        auto actor = Read<uint8_t*>(viewport, ViewportActor);
        if (!actor)
            return false;
        const auto vision = Read<pt::VisionMode>(actor, RendMap);
        if (!GameplayView(vision))
            return false;

        auto rd = RenderDevice(renderInterface);
        IDirect3DSurface9* target = nullptr;
        if (FAILED(Device(rd)->GetRenderTarget(0, &target)) || !target)
            return false;
        UINT width = 0, height = 0, screenWidth = 0, screenHeight = 0;
        const bool sized = SurfaceSize(target, width, height) &&
                           SurfaceSize(Read<IDirect3DSurface9*>(rd, dev::BackBuffer), screenWidth, screenHeight);
        target->Release();
        if (!sized || width != screenWidth || height != screenHeight)
            return false;

        CheckLevel();
        s.mainViewport = true;
        pt::MaterialOverrides::PollInput();
        if (pt::MaterialOverrides::RendererBypassed())
        {
            s.dirty = false;
            return false;
        }
        pt::Capture::BeginFrame();
        s.declarations.clear();
        s.bufferIds.clear();
        s.skinShaders.clear();
        s.uvConstRegs.clear();
        s.seenDraws.clear();
        s.depthMasks.clear();
        s.seenTranslucentThisFrame.clear();
        s.dirty = false;
        s.thermalPasses = 0;

        // Prepend glass/water/reflection surfaces captured in the previous frame's DrawTranslucent
        // so indices match any dynamic draws already gathered into this frame's slot.
        if (!s.nextTranslucentDraws.empty())
        {
            for (const auto& td : s.nextTranslucentDraws)
            {
                const uint32_t idx = static_cast<uint32_t>(pt::Capture::Current().draws.size());
                pt::Capture::AddDraw(td);
                if (!td.dynamic || td.palette)
                    s.seenDraws.emplace(td.instanceKey, SeenDraw{ idx, 1000 });
                s.tracedTranslucentKeys.insert(td.instanceKey);
                if (td.materialHash != 0)
                    s.tracedTranslucentMats.insert(td.materialHash);
            }
            s.nextTranslucentDraws.clear();
        }

        pt::Camera camera;
        std::memcpy(&camera.worldToView, sceneNode + node::WorldToCamera, sizeof(camera.worldToView));
        std::memcpy(&camera.viewToClip, sceneNode + node::CameraToScreen, sizeof(camera.viewToClip));
        std::memcpy(&camera.position, sceneNode + node::ViewOrigin, sizeof(camera.position));
        camera.width = width;
        camera.height = height;
        camera.vision = vision;
        camera.valid = true;
        pt::Capture::SetCamera(camera);
        pt::Lights::Collect(camera);
        // The view is drawn into the scene colour surface, which is set as render target after this point
        const bool litView = vision == pt::VisionMode::Normal || vision == pt::VisionMode::Night;
        pt::Raster::BeginFrame(Device(rd), litView ? Read<IDirect3DSurface9*>(rd, dev::SceneColor) : nullptr);
        return true;
    }

    void Composite()
    {
        if (!s.main || !s.dirty)
            return;
        s.dirty = false;

        auto rd = RenderDevice(s.renderInterface);
        auto device = Device(rd);
        IDirect3DSurface9* target = nullptr;
        if (FAILED(device->GetRenderTarget(0, &target)) || !target)
            return;
        const auto& frame = pt::Capture::Current();
        const bool traced = pt::Backend::RenderAndComposite(device, frame, target, true, pt::Raster::Resolve(device));

        if (++s.composites == 300)
            spdlog::info("PtCapture: level capture stats: {} decal draws traced, {} texgen (terrain) draws traced, "
                "skipped {} additive-only effect draws, {} unsupported blend draws, {} draws without UVs",
                s.decalDraws, s.texgenDraws, s.rejectAdditive, s.rejectBlend, s.rejectNoUv);

        auto& logged = traced ? s.loggedFrames : s.loggedFailures;
        if (logged.insert(frame.camera.vision).second)
        {
            size_t dynamic = 0, skinned = 0, normals = 0, specular = 0;
            for (const auto& draw : frame.draws)
            {
                dynamic += draw.dynamic;
                skinned += draw.palette != nullptr;
                normals += draw.normalMap != nullptr;
                specular += draw.specularStrength > 0 || draw.specularMaskScale > 0;
            }
            D3DSURFACE_DESC desc{};
            target->GetDesc(&desc);
            spdlog::info("PtCapture: first frame {} draws ({} dynamic, {} skinned, {} normal-mapped, {} specular, {} depth mask ranges), {} lights, target {}x{} format {} scene colour {}, traced {}, render map {}",
                frame.draws.size(), dynamic, skinned, normals, specular, s.depthMasks.size(), frame.lights.size(), desc.Width, desc.Height, static_cast<int>(desc.Format),
                Read<IDirect3DSurface9*>(rd, dev::SceneColor) == target ? "yes" : "no", traced, static_cast<uint32_t>(frame.camera.vision));
        }
        target->Release();
    }

    void DumpFinal()
    {
        auto device = Device(RenderDevice(s.renderInterface));
        IDirect3DSurface9* target = nullptr;
        if (FAILED(device->GetRenderTarget(0, &target)) || !target)
            return;
        pt::Backend::DumpFinal(device, target);
        target->Release();
    }

    // The engine draws only what the camera can see: the zones whose portals it looks through, the objects in the view
    // frustum. Geometry it skips casts no shadow and shows in no reflection or bounce. The survey draws the whole level
    // the way the engine's precache render does (viewport precaching, view zone 0: every zone, no frustum, no portals,
    // no backface skip), out of sight. Its draws are traced as geometry the game did not draw this frame, which camera
    // rays pass by. Hidden actors stay out, as in the precache render.
    void Survey(uint8_t* sceneNode, uint8_t* renderInterface, int flags)
    {
        const auto vision = pt::Capture::Current().camera.vision;
        if (s.surveys > 0 || (vision != pt::VisionMode::Normal && vision != pt::VisionMode::Night) || s.framesToSurvey-- > 0)
            return;
        auto viewport = Read<uint8_t*>(sceneNode, node::Viewport);
        auto* precaching = reinterpret_cast<int*>(viewport + ViewportPrecaching);
        auto* viewZone = reinterpret_cast<int*>(sceneNode + node::ViewZone);
        const int savedPrecaching = *precaching, savedZone = *viewZone;
        // The translucent surfaces already added this frame
        const auto seen = s.seenDraws;
        const bool dirty = s.dirty;
        const size_t before = pt::Capture::Current().draws.size();
        const auto start = std::chrono::steady_clock::now();

        *precaching = 1;
        *viewZone = 0;
        s.survey = true;
        shRenderLevel.ccall<int>(sceneNode, renderInterface, flags);
        s.survey = false;
        *precaching = savedPrecaching;
        *viewZone = savedZone;
        // The view's own draws are added again, as drawn. Its first nested view (the sky zone, drawn before the world)
        // composites what was captured so far: the survey alone is nothing to composite.
        s.seenDraws = seen;
        s.dirty = dirty;
        pt::Capture::SetSurvey(++s.surveys);

        spdlog::info("PtCapture: survey of the level: {} draws in {:.1f} ms", pt::Capture::Current().draws.size() - before,
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }

    int __cdecl RenderLevel(uint8_t* sceneNode, uint8_t* renderInterface, int flags)
    {
        if (s.survey)
        {
            ++s.surveyNested;
            const int result = shRenderLevel.ccall<int>(sceneNode, renderInterface, flags);
            --s.surveyNested;
            return result;
        }
        if (s.depth == 0 && !PathTracing_Enabled())
            return shRenderLevel.ccall<int>(sceneNode, renderInterface, flags);

        if (++s.depth == 1)
        {
            s.renderInterface = renderInterface;
            s.mainViewport = false;
            s.main = BeginMain(sceneNode, renderInterface);
            if (s.main)
                Survey(sceneNode, renderInterface, flags);
        }
        else
            Composite();   // a nested view (the sky zone) starts after the opaque world

        const int result = shRenderLevel.ccall<int>(sceneNode, renderInterface, flags);

        if (s.depth-- == 1)
        {
            Composite();
            if (s.main)
                DumpFinal();
            if (s.mainViewport && s.renderInterface)
                pt::MaterialOverrides::DrawOverlay(Device(RenderDevice(s.renderInterface)));
            if (s.main)
                pt::Capture::EndFrame();
            s.main = false;
            s.mainViewport = false;
        }
        return result;
    }

    void __cdecl DrawOpaque(void* list, int a, int b)
    {
        if (!s.main || s.depth != 1)
            return shOpaque.ccall<void>(list, a, b);
        s.opaque = true;
        shOpaque.ccall<void>(list, a, b);
        s.opaque = false;
        // Thermal draws the opaque lists in modes 3 and 4, then maps the heat signal to its palette.
        if (pt::Capture::Current().camera.vision == pt::VisionMode::Thermal && ++s.thermalPasses == 2)
            Composite();
    }

    void __cdecl DrawEmfWorld(void* list, void* renderInterface, int flags)
    {
        if (!s.main || s.depth != 1 || pt::Capture::Current().camera.vision != pt::VisionMode::EMF)
            return shEmfWorld.ccall<void>(list, renderInterface, flags);
        s.opaque = true;
        shEmfWorld.ccall<void>(list, renderInterface, flags);
        s.opaque = false;
        Composite();
    }

    void __cdecl DrawTranslucent(void* list, int a, int b)
    {
        if (s.survey)
        {
            const bool translucent = std::exchange(s.translucent, true);
            shTranslucent.ccall<void>(list, a, b);
            s.translucent = translucent;
            return;
        }
        if (s.main && s.depth == 1)
        {
            Composite();
            s.translucent = true;
            shTranslucent.ccall<void>(list, a, b);
            s.translucent = false;
            return;
        }
        shTranslucent.ccall<void>(list, a, b);
    }
}

bool pt::Capture::GameDrawsTranslucency()
{
    return bPtNativeWaterGlass != 0;
}

void pt::Capture::OnDeviceReset()
{
    s.declarations.clear();
    s.bufferIds.clear();
    s.skinShaders.clear();
    s.uvConstRegs.clear();
    s.palette.reset();
    s.paletteOwner = nullptr;
    s.seenDraws.clear();
    s.depthMasks.clear();
    s.nextTranslucentDraws.clear();
    s.tracedTranslucentKeys.clear();
    s.tracedTranslucentMats.clear();
    s.seenTranslucentThisFrame.clear();
    s.dirty = false;
    pt::Raster::Release();
}

FEATURE(PreInit, PtCapture)
{
    if (!PathTracing_Setting() || EditorLaunchRequested())
        return;
    auto renderInterface = hook::pattern("C7 06 ? ? ? ? 33 DB 8D 8E B8 01 00 00");
    auto renderLevel = hook::pattern("81 EC E4 03 00 00 53 55 56 8B B4 24 F4 03 00 00 8B 86 1C 02 00 00");
    auto drawOpaque = hook::pattern("83 EC 30 53 55 56 8B 74 24 40 8B 1E 33 C9 57");
    auto drawTranslucent = hook::pattern("83 EC 20 8A 4C 24 2C 53 55 56 57 8B 7C 24 34");
    auto drawEmfWorld = hook::pattern("83 EC 30 53 8B 5C 24 3C 8B 03 55 56 57 68 00 00 80 3F 33 F6");
    if (renderInterface.size() != 1 || renderLevel.size() != 1 || drawOpaque.size() != 1 || drawTranslucent.size() != 1)
    {
        spdlog::error("PtCapture: patterns ri {} level {} opaque {} translucent {}, not installed", renderInterface.size(),
            renderLevel.size(), drawOpaque.size(), drawTranslucent.size());
        return;
    }

    auto vtable = *renderInterface.get_first<const uintptr_t*>(2);
    // DrawIndexedPrimitive starts mov eax, [esp+4]; push edi; mov edi, [eax*4 + primitive table]
    auto drawIndexed = reinterpret_cast<const uint8_t*>(vtable[17]);
    if (std::memcmp(drawIndexed + 5, "\x8B\x3C\x85", 3) != 0)
    {
        spdlog::error("PtCapture: DrawIndexedPrimitive not recognised, not installed");
        return;
    }
    s.primitives = Read<const uint32_t*>(drawIndexed, 8);

    shDraw = safetyhook::create_inline(reinterpret_cast<void*>(vtable[16]), DrawPrimitive);
    shDrawIndexed = safetyhook::create_inline(reinterpret_cast<void*>(vtable[17]), DrawIndexedPrimitive);
    shRenderLevel = safetyhook::create_inline(renderLevel.get_first(), RenderLevel);
    shOpaque = safetyhook::create_inline(drawOpaque.get_first(), DrawOpaque);
    shTranslucent = safetyhook::create_inline(drawTranslucent.get_first(), DrawTranslucent);
    if (!shDraw || !shDrawIndexed || !shRenderLevel || !shOpaque || !shTranslucent)
    {
        spdlog::error("PtCapture: hooks draw {} indexed {} level {} opaque {} translucent {}", !!shDraw, !!shDrawIndexed,
            !!shRenderLevel, !!shOpaque, !!shTranslucent);
        shDraw = {};
        shDrawIndexed = {};
        shRenderLevel = {};
        shOpaque = {};
        shTranslucent = {};
        return;
    }
    auto setSkinPalette = hook::pattern("8B 89 A4 01 00 00 8B 81 3C 4D 00 00 8B 4C 24 08 8B 10 8D 0C 49 51 8B 4C 24 08 51 6A 24 50 FF 92 78 01 00 00");
    if (setSkinPalette.size() == 1)
        shSkinPalette = safetyhook::create_inline(setSkinPalette.get_first(), SetSkinPalette);
    if (!shSkinPalette)
        spdlog::warn("PtCapture: bone palette unavailable, skinned characters use game rendering");
    if (drawEmfWorld.size() == 1)
        shEmfWorld = safetyhook::create_inline(drawEmfWorld.get_first(), DrawEmfWorld);
    if (!shEmfWorld)
        spdlog::warn("PtCapture: EMF world pass unavailable, EMF uses game rendering");
    pt::Material::Install(vtable);
    spdlog::info("PtCapture: installed");
}

#pragma once

// Shared between the backend's source files (pt_backend*.cpp) and pt_device.cpp. Layouts of the GPU structures
// must match tools/pathtracing/common.hlsli.

#include "pt_scene.hpp"
#include "pt_material_overrides.hpp"
#include "pt_raster.hpp"

#include <d3d12.h>
#include <d3d9on12.h>

namespace pt::bk
{
    constexpr uint32_t NoTexture      = 0xFFFFFFFF;
    constexpr uint32_t FramesInFlight = 3;

    // Shader-visible CBV/SRV/UAV heap: screen UAVs/SRVs first (0..13 shared with 64-bit reconstructor,
    // 14..16 local G-buffer, 17..24 the reflection buffer's, 25 native SceneColor copy SRV, 26..38 raster layer SRVs,
    // 39..41 the fog's UAVs, 42 the physical sky's view, 43..44 the fog's sources' cells, 45..50 the water's UAVs, 51..53 the
    // ocean's coast map and its seeds, 54..68 its waves' FFT, 69..72 its surf: the shore's simulation, its shown surface
    // and the foam's pattern), then the bindless texture table
    constexpr uint32_t ScreenCount    = 73;
    constexpr uint32_t TextureBase    = 73;
    constexpr uint32_t MaxTextures    = 8192;
    // The last bindless slots are the water's ripples (pt_water.hlsli RippleField), its flow (WaterFlowField) and the
    // ripples' slope last frame (RippleSlopePrev), never handed out (AllocateTextureSlot stops at WaterFirstSlot).
    // WaterFlowSlot is WaterSurfaceSlot - 1 in the shaders, WaterPrevSlot WaterSurfaceSlot - 2.
    constexpr uint32_t WaterSurfaceSlot = MaxTextures - 1;
    constexpr uint32_t WaterFlowSlot  = MaxTextures - 2;
    constexpr uint32_t WaterPrevSlot  = MaxTextures - 3;
    // ...and before them the ocean's coast map (pt_ocean.hlsl), for the passes that read it, and before that its waves
    // (pt_ocean_fft.hlsl: the cascades' displacement, then their derivatives), and between the two the surf's shown surface
    // (pt_ocean_surf.hlsl ResolveCS): the eight together, in that order, are the grid's table (pt_ocean_grid.hlsl). Before
    // them the foam's pattern (PatternCS) and the surf's two states (read by its own passes only)
    constexpr uint32_t OceanCoastSlot = MaxTextures - 4;
    constexpr uint32_t OceanShowSlot  = OceanCoastSlot - 1;
    constexpr uint32_t OceanCascades  = 3;
    constexpr uint32_t OceanWaveSlot  = OceanShowSlot - 2 * OceanCascades;
    constexpr uint32_t OceanPatternSlot = OceanWaveSlot - 1;
    constexpr uint32_t OceanSurfSlot  = OceanPatternSlot - 2;
    constexpr uint32_t WaterFirstSlot = OceanSurfSlot;   // the first slot never handed out
    constexpr uint32_t HeapSize       = TextureBase + MaxTextures;

    constexpr uint32_t MaxInstances   = 16384;
    constexpr uint32_t MaxDynamic     = 2048;   // instances reserved for this frame's dynamic draws
    constexpr uint32_t MaxLights      = 512;

    // Matches S_* in common.hlsli and pt::ipc::SharedTexture (0..12)
    enum Screen : uint32_t
    {
        S_LinearDepth = 0,
        S_DeviceDepth,
        S_MotionVectors,
        S_NormalsOctRoughMat,
        S_WorldNormalsRough,
        S_DiffuseAlbedo,
        S_SpecularAlbedo,
        S_Emissive,
        S_NoisyDirectDiffuse,
        S_NoisyDirectSpecular,
        S_NoisyIndirectDiffuse,
        S_NoisyIndirectSpecular,
        S_OutputHdr,
        S_FogScreen,         // pt_fog.hlsl ScreenCS: the fog in front of each render pixel (pt::ipc::Tex_Fog)
        // Local 32-bit pass intermediates (not shared with 64-bit reconstructor)
        S_HitPos,
        S_FaceNorm,
        S_F0,
        S_ReflOrigin,         // the reflection buffer (pt_reflection.hlsl, common.hlsli S_REFL_*): the mirror ray the
        S_ReflDir,            // primary pass leaves, its weight, the trace's light, colour and emission, and two
        S_ReflWeight,         // histories, alternate frames writing one. In the tracing passes' table after S_F0
        S_ReflLight,
        S_ReflBase,
        S_ReflEmit,
        S_ReflHistoryA,
        S_ReflHistoryB,
        S_SceneColorCopy,
        S_RasterAlbedo,       // pt::Raster layers, one table in this order: the tracing passes read all twelve, the
        S_RasterReflection,   // composite the first four
        S_RasterEffects,
        S_RasterUnlit,
        S_RasterNormal,
        S_RasterSpecular,
        S_RasterAmbient,
        S_RasterReceiver,
        S_RasterVertexNormal,
        S_RasterOmniFalloff,
        S_RasterGameSpecular,
        S_RasterRainNormal,
        S_RasterReflectionNormal,
        S_Fog,               // pt_fog.hlsl: its output, then its two alternating histories
        S_FogHistoryA,
        S_FogHistoryB,
        S_SkyView,            // pt_sky.hlsl ViewCS: the physical sky where the camera sees it, the game's gamma space
        S_FogMedia,           // pt_fog.hlsl: the fog's sources' extinction in its cells (MediaCS), R32_UINT, after S_SkyView in
                              // the fog's table,
        S_FogMediaCoarse,     // and of its spheres too big for those, in cells 8x8 of them across and 4 deep (pt_fog.hlsl)
        S_WaterHeightA,       // pt_water.hlsl: the ripples' heights, alternate steps writing one and reading the other,
        S_WaterHeightB,
        S_WaterMask,          // what stands in the water at each cell,
        S_WaterSurface,       // and each cell's height and slope (also a texture: WaterSurfaceSlot),
        S_WaterFlow,          // and how the water there moves and how far it has moved (also a texture: WaterFlowSlot),
        S_WaterSurfacePrev,   // and each cell's slope last frame (also a texture: WaterPrevSlot)
        S_OceanCoast,         // pt_ocean.hlsl: the coast map (also a texture: OceanCoastSlot),
        S_OceanSeedA,         // and the nearest land texel of each, alternate steps of the jump flood
        S_OceanSeedB,
        S_OceanFft,           // pt_ocean_fft.hlsl: per cascade its spectrum at time 0, the two packed fields of the FFT,
                              // the displacement and the derivatives (5 x OceanCascades)
        S_OceanFftEnd = S_OceanFft + 5 * OceanCascades,
        S_OceanSurfA = S_OceanFftEnd,   // pt_ocean_surf.hlsl: the shore's simulation, its two states (also textures:
        S_OceanSurfB,                   // OceanSurfSlot),
        S_OceanShow,                    // the surface shown of it (also a texture: OceanShowSlot)
        S_OceanPattern,                 // and the foam's pattern (also a texture: OceanPatternSlot)
        S_OceanEnd,
    };
    static_assert(S_OceanEnd == ScreenCount && ScreenCount <= TextureBase, "the screens end where the textures begin");

    enum DebugView : uint32_t
    {
        Debug_Final    = 0,
        Debug_Albedo   = 1,
        Debug_Normals  = 2,
        Debug_Direct   = 3,
        Debug_Indirect = 4,
        Debug_Split    = 5,
        Debug_Material = 6,
        Debug_Wireframe = 7,   // the triangles the camera meets, their edges over the albedo (diced relief green)
        Debug_ReliefDepth = 8, // diced relief: how far below its triangle the camera meets it (green none, red to yellow
                               // down to its floor, blue above)
        Debug_Caustics = 9,    // own water's caustics, how far each pixel gets (pt_direct.hlsl CausticCS), unlit
    };

    struct InstanceRecord
    {
        uint32_t vertexBase;
        uint32_t indexBase;
        uint32_t texture;
        uint32_t decodeSrgb;
        float    tint[4];
        float    emissive[3];
        float    alphaRef;
        float    uvRowU[4];
        float    uvRowV[4];
        float    specularStrength;
        float    specularExponent;
        uint32_t receiverMask;
        uint32_t normalTexture;
        uint32_t specularTexture;
        float    specularColor[3];
        float    specularMaskScale;
        float    specularExponentScale;
        uint32_t emissiveTexture;
        float    emissiveMaskScale;
        float    envReflectivity;
        float    wetness;
        uint32_t specularChannel;
        uint32_t materialType;
        uint32_t heightTexture;
        float    heightScale;
        uint32_t flags;         // bit 0: signed normal map, bit 1: 2-channel normal map (reconstruct Z)
        float    envFresnelBias;    // glass: the game's environment pass Fresnel, sat((1 - N.V)^5 * scale + bias)
        float    normalUvRowU[4];
        float    normalUvRowV[4];
        float    roughnessOverride; // <0 = auto, else 0.01..1.0
        float    metallicOverride;  // <0 = auto, else 0.0..1.0
        float    normalStrength;    // 0.0..2.5 (default 1.35)
        float    envFresnelScale;
        float    prevObjRow0[4];
        float    prevObjRow1[4];
        float    prevObjRow2[4];
        uint32_t nextLayer;         // glass: the record of the layer the game drew under this one on the same surface, or ~0
        float    glassAmbient[3];   // glass: its base pass's ambient (VS c28), with flag 256
        // glass: the four lights its base pass adds (pt_scene.hpp GlassVertexLights), with flag 256
        float    glassLightPosition[4][4];
        float    glassLightColour[4][4];
        float    glassLightFalloff[4];
        float    glassLightShape[4];
        uint32_t windowMap;         // a building wall: the windows in its mask (pt_window_map.cpp), or NoTexture
        // Real relief (relief.hlsli), with flag 131072: its relief map (pt_relief_map.cpp), the byte offset of its mesh's
        // block in the vertex arena (displace.hlsl), the screen pixels a cell of its lattice spans
        uint32_t reliefTexture;
        uint32_t reliefBlock;
        float    reliefPixels;
        // A loose PBR set (pt_loose_assets.cpp), with flag 8192 (INST_FLAG_LOOSE): its roughness map's slot in the low 16
        // bits, its metalness map's in the high 16, NoSlot16 where it has none (pt_shared.hlsli LooseSpecular)
        uint32_t pbrTextures;
        // A light of the emissive lighting, with flag INST_FLAG_GLOW: glowTexture's texel (decoded as a colour) times
        // glowColour (linear) is the light it gives, over the light of its unlit surface (pt_emitters.hlsl)
        float    glowColour[3];
        uint32_t glowTexture;
        uint32_t glowTriangle;      // ...its first triangle in the emitters' (pt_emitters.hlsli), NoEmitter without any
        uint32_t glowBase;          // ...1 for a glow over a lit surface: its light is the surface's with the glow over it
        // A mesh the game rebuilds each frame (a swinging cloth): its vertices of the last frame in the vertex arena, where
        // they still are; NoPrevVertices without (pt_primary.hlsl MotionVector: it moves as they did, not only as a whole)
        uint32_t prevVertexBase;
        uint32_t materialIndex;  // 0: preserve the game's and loose-set material path
    };
    constexpr uint32_t NoPrevVertices = 0xFFFFFFFFu;
    static_assert(sizeof(InstanceRecord) == 484);

    // Kept in lockstep with PtMaterialRecord in common.hlsli. Texture indices refer to the bindless heap.
    struct PtMaterialRecord
    {
        uint32_t type;
        uint32_t flags;
        uint32_t albedoTexture, normalTexture, heightTexture, roughnessTexture;
        uint32_t metallicTexture, opacityTexture, emissiveTexture, customFunction;
        float albedo[4];
        float factors[4];   // roughness, metallic, opacity, alphaRef
        float effects[4];   // normalStrength, heightScale, transmission, specular
        float uvScaleOffset[4];
        float emissive[4];
        float params[8][4];
    };
    static_assert(sizeof(PtMaterialRecord) == 248);
    static_assert(MaxTextures + TextureBase < 0xFFFF, "a texture slot fits pbrTextures' 16 bits");
    constexpr uint32_t NoSlot16 = 0xFFFF;
    constexpr uint32_t InstLooseFlag = 8192;   // INST_FLAG_LOOSE in common.hlsli
    constexpr uint32_t InstLooseMeshFlag = 1048576;   // INST_FLAG_LOOSE_MESH
    constexpr uint32_t InstPbrFlag = 2097152;         // INST_FLAG_PBR
    constexpr uint32_t InstPbrGameAmbientFlag = 4194304;   // INST_FLAG_PBR_GAME_AMBIENT
    constexpr uint32_t InstPbrLightListsFlag = 8388608;    // INST_FLAG_PBR_LIGHT_LISTS
    constexpr uint32_t InstLooseHeightFlag = 262144;       // INST_FLAG_LOOSE_HEIGHT
    constexpr uint32_t InstPbrGameResponseFlag = 16777216; // INST_FLAG_PBR_GAME_RESPONSE
    constexpr uint32_t InstTwoSidedFlag = 33554432;        // INST_FLAG_TWO_SIDED
    constexpr uint32_t InstDeepWaterFlag = 67108864;       // INST_FLAG_DEEP_WATER
    constexpr uint32_t InstOwnWaterFlag = 134217728;       // INST_FLAG_OWN_WATER
    constexpr uint32_t InstGlowFlag = 268435456;           // INST_FLAG_GLOW
    constexpr uint32_t InstGlowSideFadeFlag = 536870912;   // INST_FLAG_GLOW_SIDE_FADE
    constexpr uint32_t InstGlowSrgbFlag = 1073741824;      // INST_FLAG_GLOW_SRGB
    constexpr uint32_t InstGlowParticleFlag = 2147483648u; // INST_FLAG_GLOW_PARTICLE

    // The emissive lighting's lights (pt_emitters.hlsli: these match its MAX_* and EMIT_* values)
    constexpr uint32_t MaxEmitMeshes = 4096;
    constexpr uint32_t MaxEmitTriangles = 65536;
    constexpr uint32_t MaxEmitters = 65536;
    constexpr uint32_t MaxEmitClusters = 2048;
    constexpr uint32_t EmitGridSide = 16;
    constexpr uint32_t EmitGridCells = EmitGridSide * EmitGridSide * EmitGridSide;
    constexpr uint32_t NoEmitter = 0xFFFFFFFF;
    // The scene's table: per glowing mesh its record, first triangle, triangles, unused, its object-to-world rows
    struct EmitMesh
    {
        uint32_t record, firstTriangle, triangles, unused;
        float    rows[3][4];
    };
    static_assert(sizeof(EmitMesh) == 64);
    constexpr uint32_t EmitTableBytes = MaxEmitMeshes * sizeof(EmitMesh);
    // The fog's sources (pt_fog_media.hlsl: FOG_SOURCE_BYTES): per hidden fog draw its record, first triangle,
    // triangles, density (extinction per unit), thickness (units), its object-to-world rows
    struct FogSourceMesh
    {
        uint32_t record, firstTriangle, triangles;
        float    density, thickness, unused[3];
        float    rows[3][4];
    };
    static_assert(sizeof(FogSourceMesh) == 80);
    constexpr uint32_t MaxFogSources = 2048;
    constexpr uint32_t MaxFogSourceTriangles = 65536;
    // The GPU's: header, triangles, emitters, their running sums, their clusters, clusters, cells (EMIT_HEADER..EMIT_BYTES)
    constexpr uint32_t EmitHeaderBytes = 64;
    constexpr uint64_t EmitClustersOffset = EmitHeaderBytes + uint64_t(MaxEmitTriangles) * 16 + uint64_t(MaxEmitters) * 64 +
        uint64_t(MaxEmitters) * 4 * 2;
    // ...then each glowing mesh's parts (EMIT_SUMMARY, pt_emitters.hlsl SummaryCS): EmitMeshBins of EmitBin each
    constexpr uint64_t EmitSummaryOffset = EmitClustersOffset + uint64_t(MaxEmitClusters) * 48 + uint64_t(EmitGridCells) * MaxEmitClusters * 4;
    constexpr uint32_t EmitMeshBins = 16;
    struct EmitBin
    {
        float    centre[3];     // where its light comes from (world)
        float    power;         // its light: luminance times area
        float    facing[3];     // its emitters' mean facing by their light; its length: how much they face one way
        float    extent;        // how far they lie from its centre (rms)
        float    colour[3];     // its light's colour, luminance 1
        float    area;
        float    lamps;         // the mesh's parts that are lamps of their own
        uint32_t emitters;
        float    lamp;          // of its light, what is a lamp's (pt_emitters.hlsl LampShare)
        uint32_t unused;
    };
    static_assert(sizeof(EmitBin) == 64);
    constexpr uint32_t EmitSummaryMeshBytes = EmitMeshBins * sizeof(EmitBin);
    constexpr uint64_t EmitBytes = EmitSummaryOffset + uint64_t(MaxEmitMeshes) * EmitSummaryMeshBytes;
    // A cell of the grid around the camera (units): 16 of them span 4096 units
    constexpr float EmitCellSize = 256.0f;

    struct LightRecord
    {
        float    position[3];
        float    radius;
        float    direction[3];
        float    cosInner;
        float    color[3];
        float    cosOuter;
        uint32_t kind;
        uint32_t castShadows;
        uint32_t receiverMask;
        uint32_t enableSpecular;
        float    specularColor[3];
        float    specularRadius;
        float    sourceRadius;
        uint32_t cookieTexture;
        float    fogScale;       // times its light in the volumetric fog (pt_fog.hlsl InjectCS), after FogLightMax
        float    pad;
        float    cookieU[4];
        float    cookieV[4];
        float    cookieW[4];
    };
    static_assert(sizeof(LightRecord) == 144);

    struct Settings
    {
        uint32_t bounces        = 2;
        uint32_t samples        = 1;
        uint32_t debugView      = 0;
        bool     denoise        = true;
        float    exposure       = 1.0f;
        uint32_t upscalerMode   = 0;   // pt::ipc::UpscalerMode
        uint32_t upscaleQuality = 1;   // pt::ipc::QualityMode (default Quality)
        float    sharpness      = 0.25f;
        bool     sky            = false;   // the physical sky in place of the game's sky dome (pt_sky.hlsl)
    };

    struct Buffer
    {
        ID3D12Resource*       resource = nullptr;
        uint64_t              size     = 0;
        D3D12_RESOURCE_STATES state    = D3D12_RESOURCE_STATE_COMMON;
        uint8_t*              mapped   = nullptr;

        D3D12_GPU_VIRTUAL_ADDRESS Va() const { return resource ? resource->GetGPUVirtualAddress() : 0; }
    };

    using List = ID3D12GraphicsCommandList4;

    // pt_backend.cpp: device objects, submission, resource lifetime
    ID3D12Device5* Dev();
    uint32_t Slot();                         // ring index of the frame being recorded
    bool Fail(HRESULT hr, const char* what); // true on failure; the first one is logged and disables the tracer
    bool CreateBuffer(Buffer& buffer, uint64_t size, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_FLAGS flags, const char* name,
        D3D12_RESOURCE_STATES initial = D3D12_RESOURCE_STATE_COMMON);   // initial: default heap only
    void DeferRelease(IUnknown* object, uint32_t freedTextureSlot = NoTexture);
    void Release(Buffer& buffer);
    void Transition(List* list, ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);
    void Transition(List* list, Buffer& buffer, D3D12_RESOURCE_STATES after);
    void UavBarrier(List* list);
    D3D12_CPU_DESCRIPTOR_HANDLE CpuHandle(uint32_t index);
    D3D12_GPU_DESCRIPTOR_HANDLE GpuHandle(uint32_t index);
    ID3D12DescriptorHeap* Heap();
    void WaitIdle();
    bool WaitForSubmissions();
    template <typename T>
    void Drop(T*& object)
    {
        if (object)
            object->Release();
        object = nullptr;
    }

    // D3D9 resources borrowed for one submission: unwrapped once each, back in COMMON and returned with the
    // submission's fence
    class Unwrapper
    {
    public:
        explicit Unwrapper(IDirect3DDevice9On12* on12) : on12(on12) {}
        ~Unwrapper();

        // The D3D12 resource, transitioned to `state` (upload-heap resources stay GENERIC_READ). Null on failure.
        ID3D12Resource* Get(List* list, IDirect3DResource9* resource, D3D12_RESOURCE_STATES state);
        void Restore(List* list);                // back to COMMON, before the list closes
        void Return(uint64_t fenceValue);        // 0: nothing of ours to wait for

    private:
        struct Item
        {
            IDirect3DResource9*   d3d9;
            ID3D12Resource*       d3d12;
            D3D12_RESOURCE_STATES state;
            bool                  upload;
        };
        IDirect3DDevice9On12* on12;
        std::vector<Item> items;
    };

    struct MaterialTextureSlots
    {
        uint32_t color = NoTexture;
        uint32_t data = NoTexture;
        bool decodeSrgb = false;
        bool signedNormal = false;
        bool twoChannelNormal = false;
    };
    void EnsureTexture(List* list, Unwrapper& unwrapper, IDirect3DBaseTexture9* texture, uint32_t& budget, bool data = false,
        bool rendered = false);
    void NextTextureFrame();   // before a frame's EnsureTexture calls: rendered textures are copied again once a frame
    MaterialTextureSlots TextureSlots(IDirect3DBaseTexture9* texture);
    std::pair<size_t, size_t> TextureCounts();
    bool EvictTexture(void* texture);
    void ResetTextureCache();
    uint32_t AllocateTextureSlot();   // a bindless slot of the texture range, NoTexture when full; freed with DeferRelease

    // pt_window_map.cpp: one channel (0..3: r, g, b, a) of a locked level, as the tracer's data view of its format reads it
    bool DecodeChannel(D3DFORMAT format, const D3DLOCKED_RECT& lr, uint32_t width, uint32_t height, uint32_t channel,
        std::vector<float>& out);

    // pt_relief_map.cpp: real relief's maps (relief.hlsli), one per normal map and height map: heights in texels that
    // agree with the normal map, with the bounds of each lattice cell in their mips. Built away from the frame.
    struct ReliefMap
    {
        uint32_t slot = NoTexture;    // NoTexture: not built yet, or no relief (flat, unreadable)
        uint32_t width = 0, height = 0;
        float    floorHeight = 0;     // the lowest height, texels (0 at the top)
    };
    // Starts the map the first time (the normal map's data copy must be in: EnsureTexture); a few a frame
    void EnsureReliefMap(IDirect3DBaseTexture9* normalMap, IDirect3DBaseTexture9* heightMap, const std::string& material);
    void UpdateReliefMaps(List* list);   // once a frame, before the scene: uploads the maps built since
    ReliefMap FindReliefMap(IDirect3DBaseTexture9* normalMap, IDirect3DBaseTexture9* heightMap);
    void ForgetReliefMaps(void* texture);   // the maps made from a texture going away
    void ResetReliefMaps();
    uint32_t ReliefMapsPending();   // maps asked and not uploaded yet (the level's preparation, Backend::Preparing)
    // The level's ReliefSmooth (texels, EnhancedSCCT_PathTracing.ini): relief grain narrower than this is smoothed out of
    // the maps (edges kept), and VG dices a patch no finer than a triangle this many texels across; 0: the maps as given
    float ReliefSmooth();
    // Maps that are not the game's textures (a loose PBR set, pt_loose_assets.cpp), read on the relief worker's thread:
    // normals (-1..1, +y along +v, z out of the surface) and heights (0..1, 1 at the top) on one grid
    struct ReliefSource
    {
        uint32_t width = 0, height = 0;
        std::vector<float> nx, ny, nz, heights;
        std::string heightFormat;   // for the log
        // >= 0: the maps are traced as given (a loose set): white the top, this the depth from white to black as a share
        // of the map's size (the geometric mean of its sides), whatever the maps look like; depthFrom says where it came from
        float depth = -1.0f;
        std::string depthFrom;
    };
    using ReliefReader = std::function<bool(ReliefSource&)>;
    // As EnsureReliefMap for maps `read` gives: the two keys stand for the normal and the height map (FindReliefMap,
    // ForgetReliefMaps) and are never dereferenced
    void EnsureReliefMapFrom(const void* normalKey, const void* heightKey, const ReliefReader& read, const std::string& material);

    // pt_loose_assets.cpp: PBR materials and meshes from loose files beside the game (docs/LooseAssetLoader.md). Off
    // (Loose* = 0 in EnhancedSCCT_PathTracing.ini, or no folder), none of these find anything.
    struct LooseMaterial
    {
        uint32_t albedo = NoTexture;          // colour view (sRGB where the format has one)
        bool     albedoDecodeSrgb = false;    // a format without an sRGB view: InstanceRecord::decodeSrgb
        bool     albedoAlpha = false;         // its alpha varies: the original's cut-outs and blending
        uint32_t normal = NoTexture;          // data view; DirectX convention (+y along +v), as the tracer reads normal maps
        bool     normalSigned = false;
        bool     normalTwoChannel = false;
        uint32_t height = NoTexture;          // data view, r: 0..1 with 0.5 the reference plane
        float    heightScale = -1.0f;         // its own (.pbr.json height_scale); <0: the material's or LooseHeightScale
        float    normalStrength = -1.0f;      // its own (.pbr.json normal_strength); <0: the tracer's
        uint32_t roughness = NoTexture;       // data views, r
        uint32_t metalness = NoTexture;
        // Its _emissive map, a colour: the light the surface gives off, shown as it is; in the emissive lighting the
        // surface is a lamp by it (its strength as any lamp's: Emit.<Material>, the editor). Only where the set has the
        // file: nothing is made a light by how bright its albedo is
        uint32_t emissive = NoTexture;
        bool     emissiveDecodeSrgb = false;
        float    roughnessFactor = -1.0f;     // glTF without a roughness/metalness map: its constants; <0 none
        float    metallicFactor = -1.0f;
        bool     fromMesh = false;            // a glTF material: the original's own maps do not fit the mesh's UVs
        // Relief from its normal and height map (EnsureReliefMapFrom), when it has both
        const void*  reliefNormalKey = nullptr;
        const void*  reliefHeightKey = nullptr;
        ReliefReader reliefReader;
        std::string  name;
    };
    enum class LooseState { None, Pending, Ready };
    uint32_t LoosePending();   // sets and meshes asked of the loader's workers and not taken yet
    void LooseUpdate(List* list);   // once a frame before the scene: settings, then the uploads of what was decoded since
    void MaterialLibraryUpdate(List* list);
    uint32_t MaterialByName(std::string_view name);
    uint32_t MaterialTypeOf(uint32_t index);
    // A material's glow colour (its emissive times its strength, before any emissive map): the camera and bounces read it
    // from the instance record's emissive, which WriteInstance adds it to (in the shader it spilled pt_primary.hlsl)
    bool MaterialGlowOf(uint32_t index, float glow[3]);
    uint32_t MaterialForGameName(std::string_view name);
    // A glTF mesh's material ("<file>:<material>"): the library's material of that name, else the level's
    // Material.<name> binding, as a game material's (the remake names its meshes' materials Remake_Cliff, ...)
    uint32_t MaterialForMeshName(std::string_view name);
    bool MaterialReliefInfo(uint32_t index, const void*& normalKey, const void*& heightKey, ReliefReader& reader,
        std::string& materialName);
    void ValidateMaterialBindings(uint64_t frameIndex);
    void CopyMaterialRecords(PtMaterialRecord* destination, uint32_t capacity, uint32_t& count);
    // The set that replaces a material's base texture (the game's D3D9 texture), once it is on the GPU
    LooseState LooseStateOf(IDirect3DBaseTexture9* baseTexture);
    const LooseMaterial* LooseByTexture(IDirect3DBaseTexture9* baseTexture);
    const LooseMaterial* LooseById(uint32_t id);   // 0: none
    bool LooseTexturesOn();
    bool LooseReliefOn();
    bool LooseLogOn();
    std::string LooseDescribe(IDirect3DBaseTexture9* baseTexture);   // for the log: the set a texture is mapped to, its state             // LooseLog: also log what was looked for and not found
    float LooseHeightScale();       // LooseHeightScale: the parallax depth of a set whose material had no height map
    void LooseReset();              // with the texture cache: all of it off the GPU, loaded again as the level asks
    void LooseForget(const void* texture);   // a D3D9 texture freed or replaced at its address
    // A replacement mesh's part for one of the original mesh's sections (by the section's material name)
    struct LooseMeshPart
    {
        const std::vector<float>*    vertices = nullptr;   // 8 floats a vertex: position, normal, uv (gather.hlsl's layout)
        const std::vector<uint32_t>* indices = nullptr;    // triangle list
        uint32_t material = 0;                             // LooseById
    };
    struct RemakePart
    {
        const std::vector<float>* vertices = nullptr;
        const std::vector<uint32_t>* indices = nullptr;
        uint32_t material = 0;
        std::string materialName;
        std::string source;
        uint32_t partIndex = 0;
        bool twoSided = false;
        bool masked = false;
    };
    std::vector<RemakePart> RemakeParts();
    const std::vector<std::string>& RemakeHideRules();
    bool RemakeOn();
    enum class LooseMeshUse { Original, Wait, Replace, Drop };
    // How a static mesh draw is traced: its own geometry, not yet (its replacement loads), a replacement part, or not at all
    // (its mesh is replaced by parts for other sections)
    LooseMeshUse LooseMeshFor(const std::string& meshName, const std::string& materialName, uint64_t geometryKey,
        LooseMeshPart& out);
    bool LooseMeshesOn();
    // How loose sets are shaded (LooseShading, LooseAmbient, LooseLightLists, LooseLightResponse, LooseDebugRoughness,
    // LooseDebugMetallic)
    struct LooseShadingMode
    {
        bool  pbr = true;              // the PBR variant of the SCX materials (INST_FLAG_PBR); false: the game's lighting
        bool  gameAmbient = false;     // ...with the game's ambient layer (INST_FLAG_PBR_GAME_AMBIENT)
        bool  lightLists = false;      // ...lit by the object's own light list where the game drew it (INST_FLAG_PBR_LIGHT_LISTS)
        bool  gameResponse = true;     // ...its diffuse light as the game's lights deliver it (INST_FLAG_PBR_GAME_RESPONSE)
        float debugRoughness = -1.0f;  // >= 0: every loose surface's roughness
        float debugMetallic = -1.0f;
    };
    LooseShadingMode LooseShading();

    // pt_window_map.cpp: the windows in a building wall's mask (channel 0..3 of it), for the rooms behind them
    struct WindowMap
    {
        uint32_t width = 0, height = 0;   // of the map texture
        uint32_t mip = 0, panes = 0;
        std::vector<float> texels;        // RGBA32F
    };
    bool BuildWindowMap(IDirect3DTexture9* texture, uint32_t channel, WindowMap& out);
    // pt_material_textures.cpp: the map of a mask texture, built and uploaded once; NoTexture without one
    void EnsureWindowMap(List* list, IDirect3DBaseTexture9* mask, uint32_t channel, const std::string& material);
    uint32_t WindowMapSlot(IDirect3DBaseTexture9* mask);

    // pt_backend_scene.cpp: geometry, acceleration structures, textures, lights
    struct SceneBindings
    {
        // markerTlas: the flat markers of relief ReliefPassed traces (pt_primary.hlsl): their own, or the scene's
        D3D12_GPU_VIRTUAL_ADDRESS tlas = 0, markerTlas = 0, vertices = 0, indices = 0, instances = 0, lights = 0, lightGrid = 0;
        D3D12_GPU_VIRTUAL_ADDRESS materials = 0;
        Float3 lightGridOrigin{}, lightGridScale{};
        uint32_t lightCount = 0;
        uint32_t instanceCount = 0;
        // Rooms behind windows (pt_primary.hlsl InteriorRoom): wall, floor and ceiling texture slots, sRGB bits in [3]
        uint32_t roomTextures[4]{ NoTexture, NoTexture, NoTexture, 0 };
        bool skyGlow = false;   // the sky zone has a moon glow painted on its own card (pt_capture.cpp SkyGlow)
        bool ownWater = false;  // the scene has the tracer's own water (INST_FLAG_OWN_WATER): its ripples run (pt_water.hlsl)
        bool gameWater = false; // the scene has water that is no puddle: a sheet of it may cast caustics (pt_direct.hlsl SheetCaustic)
        bool boxRelief = false; // relief traced in its boxes (relief.hlsli), not as virtual geometry: ReliefCrossing meets it
        float reliefDepth = 1.0f; // the level's ReliefDepth its relief was made with (1 before its first relief)
        // The emissive lighting (pt_emitters.hlsli): the table of glowing meshes (PlanEmitters), the meshes and their
        // triangles; none without it
        D3D12_GPU_VIRTUAL_ADDRESS emitTable = 0;
        uint32_t emitMeshes = 0, emitTriangles = 0;
        // The fog's sources (PlanFogSources, pt_fog_media.hlsl): their table, count and triangles; none without them
        D3D12_GPU_VIRTUAL_ADDRESS fogSourceTable = 0;
        uint32_t fogSources = 0, fogSourceTriangles = 0;
        // The emissive lighting is on this frame (Lights::EmissiveLighting): the glowing surfaces are the only lights, no
        // placed light is traced, the game's ambient is left out, the light is linear (EMIT_LIGHTING)
        bool emitLighting = false;
        // ...and the glowing surfaces are lights of the light list (Lights::EmissiveSurfaceLights, SurfaceLights), made
        // of the meshes' parts the GPU summed up a ring of frames ago (SceneEmitSummary); otherwise each pixel picks
        // points on them (EMIT_ON)
        bool emitSurfaceLights = false;
        // The level's extent: where its meshes stand (their anchors), min x, min y, max x, max y, and how many meshes that
        // is (the ocean's coast map waits until it stops growing)
        float levelBounds[4]{};
        uint32_t placedInstances = 0;
        uint32_t oceanRecord = ~0u;   // the ocean's mesh (pt_backend_ocean.cpp): its instance record, ~0u none this frame
    };
    // The glowing meshes' parts of the frame recorded in this slot a ring of frames ago, read back (meshes: as that
    // frame's emitMeshes): what the scene's surface lights are made of from now on
    void SceneEmitSummary(uint32_t slot, uint64_t recorded, const EmitBin* bins, uint32_t meshes);
    bool SceneInit();
    void SceneBeginSlot();
    void SceneDynamicDraw(List* list, Unwrapper& unwrapper, const DrawPacket& draw, uint32_t drawIndex, uint64_t frameIndex);
    bool SceneBuild(List* list, Unwrapper& unwrapper, const Frame& frame, SceneBindings& out, IDirect3DDevice9* d3d9);
    // After SceneBuild: the lights the game lit each object in the raster receiver layer with, as the light buffer's
    // indices with the game's colours for that object (pt_shared.hlsli ReceiverLights). False when there are none.
    bool SceneWriteReceivers(const std::vector<Raster::ReceiverLight>* lights);
    void SceneClear();
    void SceneFreeTextureSlot(uint32_t slot);   // a deferred release reached its fence
    void ForgetTexture(void* texture);
    bool SceneDescribeInstance(uint32_t instanceIndex, PickedSurface& out);
    // PathTracingDev.PickAt = "x y" (fractions of the screen): the material pick reads that pixel, and what it meets is
    // logged (SceneLogPick) while it changes; for tests of what a pixel shows
    bool PickAtPoint(float& x, float& y);
    bool PickAtLogging();
    void SceneLogPick(uint32_t instanceIndex, const float hit[4]);   // hit: where the ray met it, [3] != 0 when known
    // pt_backend_render.cpp: 3-pass ray tracing, 64-bit FSR/DLSS reconstruction, composite
    struct Rect { uint32_t x, y, width, height; };
    bool RenderInit();
    void LogAddressSpace(const char* when);   // the process's address space, for out-of-memory failures (32-bit)
    // pt::Raster layers read by the tracing passes, in NON_PIXEL_SHADER_RESOURCE state, or null
    struct RasterSurface
    {
        ID3D12Resource* albedo = nullptr;
        ID3D12Resource* reflection = nullptr;
        ID3D12Resource* normal = nullptr;
        ID3D12Resource* specular = nullptr;
        ID3D12Resource* ambient = nullptr;
        ID3D12Resource* receiver = nullptr;   // bound only with the receivers' lights written
        ID3D12Resource* vertexNormal = nullptr;
        ID3D12Resource* omniFalloff = nullptr;
        ID3D12Resource* gameSpecular = nullptr;
        ID3D12Resource* rainNormal = nullptr;
        ID3D12Resource* reflectionNormal = nullptr;
    };
    bool RenderTrace(List* list, const Frame& frame, const SceneBindings& scene, const Settings& settings, const Rect& rect,
        bool historyReset, const RasterSurface& raster);
    bool RenderReconstruct(ID3D12CommandQueue* queue);
    // PathTracingDev.RasterThroughSidecar: the game's frame (colour: NON_PIXEL_SHADER_RESOURCE, depth: DEPTH_READ) into the
    // reconstructor's inputs, and its frame parameters, in place of RenderTrace
    bool RenderRasterInput(List* list, const Frame& frame, const Settings& settings, const Rect& rect, ID3D12Resource* color,
        ID3D12Resource* depth, const Float4& depthProjection, bool historyReset);
    // What the composite reads besides the traced image
    struct CompositeSources
    {
        ID3D12Resource* depth = nullptr;     // the scene depth buffer in DEPTH_READ state, or null
        Float4          depthProjection{ 0, 0, 0, 1 };
        // pt::Raster layers in PIXEL_SHADER_RESOURCE state, or null
        ID3D12Resource* albedo = nullptr;
        ID3D12Resource* effects = nullptr;
        ID3D12Resource* unlit = nullptr;
    };
    // glassOverSky: only the pixels where traced glass or water stands in front of the sky, over the target as it is now
    bool Composite(List* list, ID3D12Resource* target, DXGI_FORMAT format, const Rect& rect, const Settings& settings,
        const CompositeSources& sources, const Frame& frame, bool glassOverSky = false);
    void RenderReleaseScreen();
    // The volumetric fog fogged the last frame: the sky zone, drawn after it, needs the pass after it too
    bool FogActive();
    void RenderShutdown();

    // pt_backend_timing.cpp: GPU time per pass when PathTracingDev.Timing is on (logged every few seconds, 2: shown on screen)
    enum Stamp : uint32_t { Stamp_Begin, Stamp_Scene, Stamp_Emitters, Stamp_Water, Stamp_Primary, Stamp_Direct, Stamp_Caustics, Stamp_IndirectDiffuse,
                            Stamp_IndirectSpecular, Stamp_Reflection, Stamp_Fog, Stamp_CompositeBegin, Stamp_CompositeEnd,
                            Stamp_VgBegin, Stamp_VgDiced, Stamp_VgBuilt, Stamp_Count };
    void TimeStamp(List* list, Stamp stamp);
    void TimingResolve(List* list);   // the frame's last list, before it closes
    void TimingCollect();             // once the slot's previous frame has completed
    void TimingShutdown();
    ID3D12PipelineState* GatherPipeline();
    ID3D12RootSignature* GatherRootSignature();
    // displace.hlsl's passes (PathTracing.Relief)
    enum class DisplacePass { Clear, Insert, Classify, Corners, Scale, Bounds, Link, LinkClear, Count };
    ID3D12PipelineState* DisplacePipeline(DisplacePass pass);
    ID3D12RootSignature* DisplaceRootSignature();
    bool DisplacementEnabled();   // pt_backend.cpp: PathTracing.Relief, read once
    // vg.hlsl's passes (PathTracing.Relief = triangles, pt_vg.hpp)
    ID3D12PipelineState* VgPipeline(bool triangles);
    ID3D12RootSignature* VgRootSignature();
    bool     VirtualGeometryEnabled();    // pt_backend.cpp: PathTracing.Relief = triangles (with displacement), read once
    float    VirtualGeometryPixels();     // ...Pixels: screen pixels a diced triangle spans (at most one a texel)
    bool     VirtualGeometrySmooth();     // ...Smooth: PN triangles where the normals are smooth
    bool     GameLightLists();            // PathTracing.PlacedLightsFromGameLists: the game's per-object light lists (pt_direct.hlsl)
    bool     VirtualGeometryJoin();       // ...Join: a seam another relief meets becomes a joining strip (vg.hlsl Partner)
    bool     VirtualGeometryJoinFaces();  // PathTracingDev.ReliefJoinFaces: ...also where the seam lies on another relief's face
    bool     VirtualGeometryCorners();    // ...Corners: outside corners trimmed by each other's relief (vg.hlsl Trim)
    bool     VirtualGeometryOutOfViewCoarse();   // ...OutOfViewCoarse: seen patches out of the cone diced coarser (VgOutPatch)
    bool     VirtualGeometryNoBoxPasses();    // ...NoBoxPasses: the passes' variants without box relief, where none is traced
    bool     VirtualGeometryOwnMarkers();     // ...OwnMarkers: its flat markers in their own acceleration structure
    bool     VirtualGeometrySkipCrossing();   // ...SkipCrossing: no ReliefCrossing ray where all relief is virtual geometry
    uint32_t VirtualGeometryProbe();      // ...Probe: test bits that turn VG costs off, for measuring (pt_backend.cpp)
    uint32_t VirtualGeometrySectionPatches();   // ...SectionPatches: patches a section at the bake
    uint32_t VirtualGeometryTriangles();  // ...Triangles (millions): diced triangles the scene holds at most, read once
    // pt_backend_scene.cpp: a first bake of the level's virtual geometry is under way, the game held for it (pt_capture.cpp);
    // its progress 0..1 and what it is on
    bool VirtualGeometryHolding(float& progress, std::string& status);
    // The level's virtual geometry not ready yet: relief being read, baked, uploaded, or sections in view not diced
    bool VirtualGeometryPreparing(float& progress, std::string& status);
    // pt_backend_render.cpp: the ocean's coast map of the level not made yet (its one-off CPU fill drops a frame: the
    // loading screen holds the game over it)
    bool OceanPreparing(float& progress, std::string& status);
    // ...the coast map once it is made: its corner (world), a texel's side
    bool OceanCoastMade(float corner[2], float& texel);
    // ...of a ship at sea (OceanVessel), once made: its bow and stern on its middle line (world xy), half its beam
    bool OceanVesselHull(float bow[2], float stern[2], float& halfBeam);

    // pt_backend_ocean.cpp: the ocean's waves (pt_ocean_fft.hlsl) and its surface's mesh (pt_ocean_grid.hlsl), made each
    // frame while it is on, recorded in the scene's build (pt_backend_scene.cpp) before its acceleration structures
    constexpr uint32_t OceanGridHalf     = 48;   // OCEAN_HALF
    constexpr uint32_t OceanGridSide     = 2 * OceanGridHalf + 1;
    constexpr uint32_t OceanGridLevels   = 11;
    constexpr uint32_t OceanGridVertices = OceanGridSide * OceanGridSide * OceanGridLevels;
    constexpr uint32_t OceanGridIndices  = 4 * OceanGridHalf * OceanGridHalf * 6 * OceanGridLevels;
    // The ocean's seabed (pt_ocean_grid.hlsl SeabedCS): a grid over the coast map and a ring out to the horizon
    constexpr uint32_t OceanSeabedCells    = 512;   // SEABED_CELLS
    constexpr uint32_t OceanSeabedSide     = OceanSeabedCells + 3;
    constexpr uint32_t OceanSeabedVertices = OceanSeabedSide * OceanSeabedSide;
    constexpr uint32_t OceanSeabedIndices  = (OceanSeabedSide - 1) * (OceanSeabedSide - 1) * 6;
    bool OceanInit();
    void OceanRelease();
    // The seabed's vertices and indices (the arenas' bytes from vertexByte, indexByte), once the coast map is made: corner
    // and texel the map's it was made from. The arenas in UAV state. False: not made (nothing recorded)
    bool OceanSeabed(List* list, D3D12_GPU_VIRTUAL_ADDRESS vertexArena, uint32_t vertexByte, D3D12_GPU_VIRTUAL_ADDRESS indexArena,
        uint32_t indexByte, float corner[2], float& texel);
    // The waves at this frame's time and the grid's vertices (the arena's bytes from vertexByte, 32 a vertex); its indices
    // too (from indexByte) with writeIndices. The arenas in UAV state. False: no ocean this frame (nothing recorded)
    bool OceanSurface(List* list, D3D12_GPU_VIRTUAL_ADDRESS vertexArena, uint32_t vertexByte, D3D12_GPU_VIRTUAL_ADDRESS indexArena,
        uint32_t indexByte, bool writeIndices, const float camera[3]);
    // The tracing passes' constants of the ocean (FrameConstants oceanInfo ..)
    // surf: the shore's simulation as the tracing passes read it: its first cell's corner (xy, world), a cell's side (0: none)
    // (drift: how far the sea has moved past the level, units: a ship under way)
    void OceanConstants(uint32_t record, uint32_t info[4], float lengths[4], float longest[4], float coast[4], float shape[4],
        float foam[4], float surf[3], float drift[4]);
    // The sections the camera saw (pt_shared.hlsli VG_SEEN): in the pick buffer past the sky's maps, a word per section
    // entry of the frame, its index + 1 where a primary ray met it. Read back a few frames later into VgSeen
    constexpr uint32_t VgSeenOffset = 256 + 128 * 64 * 16 + 32 * 16 * 16;
    constexpr uint32_t VgSeenWords  = 16384;
    // Per mesh the game did not draw (or per zone: WholeLevelHideScope) the last frame the camera saw the back of one of
    // its one-sided faces (pt_primary.hlsl ZONE_OUTSIDE): it is seen from outside, and the camera sees none of it
    constexpr uint32_t ZoneOutsideOffset = VgSeenOffset + VgSeenWords * 4;
    constexpr uint32_t ZoneOutsideWords  = 8192;
    void VgSeen(const uint32_t* words, uint64_t frame);   // pt_backend_scene.cpp: frame's words, as the primary rays left them
    bool  ReliefSeamFade();       // pt_backend.cpp: PathTracingDev.ReliefSeamFade, the relief faded at seams (off)
    bool  ReliefCarve();          // pt_backend.cpp: PathTracingDev.ReliefCarve, faces hanging from relief carved by it (off)
    bool  ReliefSeamProbe();      // pt_backend.cpp: PathTracingDev.ReliefSeamProbe, a log of what unjoined relief seams lie beside (off)
    bool  GlassShadows();         // pt_backend.cpp: PathTracing.ShadowsThroughGlass, light through glass and water (on)
    float DisplacementPixels();   // pt_backend.cpp: PathTracing.ReliefStepPixels, screen pixels a cell of relief spans
    uint32_t RenderHeight();      // pt_backend_render.cpp: the traced image's height in pixels, 0 before the first frame

    // pt_reconstruct_client.cpp: 64-bit FSR Ray Regeneration + FSR 4 / DLSS-RR + DLSS companion bridge
    struct ReconstructFrameParams
    {
        uint32_t frameIndex = 0;
        bool     resetHistory = false;
        uint32_t debugView = 0;
        bool     fogBaked = false;   // the fog's screen (S_FogScreen) is this frame's: the reconstructor lays it over the image
        bool     linearLight = false;   // the emissive lighting: the traced light is linear, the albedo laid on in linear
        Float4x4 worldToView{};
        Float4x4 viewToClip{};
        Float4x4 prevWorldToView{};
        Float4x4 prevViewToClip{};
        Float3   cameraPos{};
        Float3   cameraPosDelta{};
        Float3   cameraFwd{};
        Float3   cameraUp{};
        Float3   cameraRight{};
        float    cameraNear = 1.0f;
        float    cameraFar = 50000.0f;
        float    cameraFovY = 1.0472f;
        float    frameTimeMs = 16.67f;
        float    exposure = 1.0f;
        float    jitterX = 0.0f;
        float    jitterY = 0.0f;
        float    sharpness = 0.25f;
    };
    bool ReconstructInit();
    bool ReconstructEnsure(uint32_t displayW, uint32_t displayH, const Settings& settings,
        uint32_t& outRenderW, uint32_t& outRenderH, ID3D12Resource* outTextures[14]);
    bool ReconstructDispatch(ID3D12CommandQueue* queue, const ReconstructFrameParams& params);
    void ReconstructReleaseResources();
    void ReconstructShutdown();

    // pt_selftest.cpp: PathTracingDev.SelfTest, a synthetic scene traced at Present
    void SelfTestInstall(IDirect3DDevice9* device);
}

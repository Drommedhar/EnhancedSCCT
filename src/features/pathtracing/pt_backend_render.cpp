#include "stdafx.h"
#include "config.hpp"
#include "pt_backend_internal.hpp"
#include "pt_emit_editor.hpp"
#include "pt_level_settings.hpp"
#include "pt_light_level.hpp"
#include "pt_raster.hpp"
#include "pt_storm_sky.hpp"
#include "pt_volume_fog.hpp"
#include "pt_zones.hpp"
#include "pt_water.hpp"
#include "pt_ocean.hpp"
#include "pt_material_runtime.hpp"
#include "common.hpp"

#include "pt_shaders.h"

// Screen-space side of the backend: 3-pass PBR path tracer (primary G-buffer, direct RIS + soft shadows,
// decoupled multi-bounce indirect diffuse GI + GGX VNDF reflections), 64-bit FSR Ray Regeneration + FSR 4 /
// DLSS-RR + DLSS reconstruction bridge, and final HDR/vision-mode composite into SCCT's scene colour target.

namespace
{
    using namespace pt;
    using namespace pt::bk;

    // The material pick's bytes read back (pt_primary.hlsl, pt_shared.hlsli PICK_*): the surface, then up to PICK_DIRECT's
    constexpr uint32_t PickReadBytes = 256;

    // PathTracingDev.PickAt behind glass and water (pt_shared.hlsli PICK_BEHIND*, PICK_DIRECT), about twice a second: the
    // surface the camera's ray shaded behind them at the pick pixel, what they let through, and the direct light there (the
    // direct pass's of the frame before)
    void LogPickBehindGlass(const uint32_t (&words)[PickReadBytes / 4])
    {
        static uint32_t calls = 0;
        if (++calls % 30 != 0)
            return;
        const auto f = [&words](uint32_t byte) { float v; std::memcpy(&v, &words[byte / 4], sizeof(v)); return v; };
        const uint32_t instance = words[224 / 4];
        std::string behind = "nothing behind glass";
        if (instance != 0xFFFFFFFFu)
        {
            PickedSurface surf{};
            const uint32_t flags = words[232 / 4];
            behind = fmt::format("behind glass instance {} {} at {:.1f},{:.1f},{:.1f}, {:.1f} past the last layer, glass lets through {:.3f}{}{}{}{}{}{}",
                instance, SceneDescribeInstance(instance, surf) ? surf.materialName : std::string("?"), f(208), f(212), f(216),
                f(236), f(228), flags & 1 ? ", water above" : "", flags & 2 ? " (a puddle)" : "", flags & 4 ? ", refracted" : "",
                flags & 8 ? ", the game's surface" : "", flags & 16 ? ", own water above" : "", flags & 32 ? ", PBR" : "");
        }
        const std::string direct = words[240 / 4] == 0xFFFFFFFFu ? std::string("no direct light (nothing lit there)")
            : fmt::format("direct: {} lights in its cell, strongest {:.4f} before shadows, tail {:.4f}, light after shadows {:.4f}",
                words[240 / 4], f(244), f(252), f(248));
        spdlog::info("PathTracing: PickAt {}; {}", behind, direct);
    }

    // Matches FrameConstants in common.hlsli
    struct FrameConstants
    {
        Float4x4 viewToWorld;
        Float4x4 worldToView;
        Float4x4 viewToClip;
        Float4x4 prevWorldToView;
        Float4x4 prevViewToClip;
        float    proj[4];
        float    cameraPos[3];
        uint32_t frameIndex;
        uint32_t renderSize[2];
        uint32_t displaySize[2];
        float    jitter[2];
        uint32_t lightCount;
        uint32_t bounces;
        uint32_t samples;
        uint32_t debugView;
        uint32_t historyValid;
        float    pixelSpread;
        float    ambient[3];
        float    exposure;
        float    skyZenith[3];
        uint32_t interiorZone;
        float    skyHorizon[3];
        float    fogDensity;
        float    fogColor[3];
        float    fogStart;
        Float3   lightGridOrigin;
        float    fogEnd;
        Float3   lightGridScale;
        uint32_t lightGridSide;
        float    skyOrigin[3];       // the sky zone's camera (Camera::sky); skyValid 0 without one
        uint32_t skyValid;
        float    skyDirX[4], skyDirY[4], skyDirZ[4];   // a direction of the main view to the sky camera's: dot with each
        uint32_t roomTextures[4];    // SceneBindings::roomTextures
        float    fogPlane[4];        // unused
        float    fogScale;
        float    fogBias;
        uint32_t fogMode;
        uint32_t reflectionMode;     // ReflOn.. bits (common.hlsli REFL_*): the reflection buffer, pt_reflection.hlsl
        uint32_t skyMode;            // 1: the physical sky (pt_sky.hlsli), PathTracing.PhysicalSky; | 2: a painted moon glow
        float    skyTime;            // seconds, the clouds' drift
        float    skyLight;           // how much of the sky's light a diffuse bounce gathers, the level's SkyLight
        float    reliefShadow;       // the relief's own shadow rays steeper by this (ReliefDepth / ReliefShadowDepth, 1: as made)
        float    skyWeather;         // 0..1, the authored storm amount
        float    stormFlash;         // the captured cloud flash's fading strength
        float    stormPadding[2]{};
        float    stormFlashPosition[3]{};
        float    stormFlashPositionPad{};
        float    skyFogShape[4];     // SkyCamera::fog: distance's weight, u at the sky camera, scale, bias
        float    skyFogColour[4];    // its colour (gamma), w = 1 with fog
        // The volumetric fog (pt_fog.hlsl), pt::VolumeFog::Values
        float    volumeShape[4];     // extinction per unit, height falloff per unit, base height, anisotropy
        float    volumeLight[4];     // the light reaching the fog from everywhere (linear), the lights' scale
        float    volumeRange[4];     // nearest and farthest view depth of the cells, log(far / near), one light's light at most
        uint32_t volumeSize[4];      // cells across, down, in depth; w bit 0: last frame's cells are valid
        float    volumeNoise[4];     // the density's variation: amount, 1 / patch size, drift (units a second); the lights' falloff distance
        // The tracer's own water (pt_water.hlsli), pt::Water::Values
        float    waterWave[4];       // the waves' height, longest wavelength, wind angle (radians), seconds
        float    waterGrid[4];       // the ripples' grid: a cell's size, cells across, the ripples' speed, damping
        int32_t  waterOrigin[4];     // the grid's first cell, this frame's and last frame's
        float    waterBody[4];       // the hue deep water keeps (r < 0: its base texture's), the depth for it
        uint32_t waterInfo[4];       // WATER_* bits, the ripples' texture slot, splashes, steps
        float    waterSim[4];        // a step's seconds, the push of a thing moving in, the ripples' largest height, caustics
        float    waterSplash[8][4];  // the game's splashes: world position, strength
        float    waterAbsorb[4];     // what the water absorbs per unit, given (1) or from its colour and depth (0)
        float    waterVolume[4];     // what it scatters per unit, its particles' chance in a cell, radius, cell side
        float    waterPrev[4];       // last frame's surface: the seconds since, the ripples' kept (1); the reflected light's scale
        // The emissive lighting (pt_emitters.hlsli)
        float    emitGrid[4];        // the emitters' grid: its first corner (world), a cell's side
        uint32_t emitInfo[4];        // the glowing meshes, their triangles, the clusters, EMIT_ON bits
        float    emitLight[4];       // the level's EmissiveScale, unused
        uint32_t fogSourceInfo[4];   // the fog's sources (pt_fog.hlsl MediaCS): their draws, their triangles
        uint32_t pickInfo[4];        // the material pick's pixel (x | y << 16), 0xFFFFFFFF the middle
        // The ocean (pt_water.hlsli Ocean*)
        uint32_t oceanInfo[4];       // its mesh's record (~0: none), its waves' first texture slot, the coast map's
        float    oceanLengths[4];    // the cascades' squares (units), the sea level
        float    oceanLongest[4];    // each cascade's longest wave (units), the depth the waves die away over
        float    oceanCoast[4];      // the coast map's corner, a texel's side, 1 once it is made
        float    oceanShape[4];      // how high the waves reach (units)
        float    oceanFoam[4];       // its foam (pt_water.hlsli OceanFoam)
        float    oceanSpray[4];      // its spray (pt_water.hlsli OceanSpray)
        float    oceanDrift[4];      // how far the sea has moved past the level (a ship under way), units
    };
    static_assert(sizeof(FrameConstants) == 1248);
    constexpr uint64_t ConstantsStride = 1280;

    constexpr uint32_t LocalScreenCount = 11; // S_HitPos, S_FaceNorm, S_F0, then the reflection buffer's
    constexpr DXGI_FORMAT LocalScreenFormats[LocalScreenCount] =
    {
        DXGI_FORMAT_R32G32B32A32_FLOAT,   // S_HitPos
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_FaceNorm
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_F0
        DXGI_FORMAT_R32G32B32A32_FLOAT,   // S_ReflOrigin
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflDir
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflWeight
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflLight
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflBase
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflEmit
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflHistoryA
        DXGI_FORMAT_R16G16B16A16_FLOAT,   // S_ReflHistoryB
    };
    static_assert(S_HitPos + LocalScreenCount == S_SceneColorCopy, "the local screens lie together");

    // The reflection buffer (pt_reflection.hlsl): the mirror rays of the glass, mirrors and water in front of a pixel
    // traced as the scene is and gathered over frames; 0: each lit where the primary pass meets it (MirrorRadiance:
    // the game's ambient and a hard shadow ray to each light of the cell, no light from around)
    Config::Value bPtReflectionBuffer("PathTracingDev", "ReflectionBuffer", 1);
    constexpr uint32_t ReflOn = 1u, ReflHistory = 2u, ReflWriteSecond = 4u;   // common.hlsli REFL_*
    ID3D12PipelineState* reflectionTracePSO = nullptr;
    ID3D12PipelineState* reflectionResolvePSO = nullptr;
    bool reflectionHistory = false;   // the history the next frame reads holds a frame's (the last one ran the pass)
    bool reflectionSecond = false;    // the next frame writes the second history

    // The composite's use of the game's depth: Test it (less-equal, not written); None: the physical sky's pass
    // (TransferPhysicalSky), over the sky zone, whose depth would hide the sky; Write it, not tested (TransferReliefDepth);
    // WriteSky: that and the stencil cleared, as where the game drew nothing (its sky zone draws only where the world left
    // stencil bits 0 and 2 clear); WriteOcean: the traced ocean's depth where it lies before the game's (tested less,
    // written) and stencil bit 0 set, as where the world drew, so the sky zone does not draw over the far ocean
    // (TransferOceanDepth)
    enum class CompositeDepth { Test, None, Write, WriteSky, WriteOcean };

    struct GraphicsPipeline
    {
        DXGI_FORMAT          format;
        DXGI_FORMAT          depthFormat;
        DXGI_SAMPLE_DESC     samples;
        bool                 modulateSensor;
        CompositeDepth       depthMode;
        ID3D12PipelineState* pso;
    };

    ID3D12RootSignature* gatherRS = nullptr;
    ID3D12RootSignature* ptRS = nullptr;
    ID3D12RootSignature* compositeRS = nullptr;
    ID3D12RootSignature* fogRS = nullptr;
    ID3D12PipelineState* fogPSO = nullptr;
    // pt_sky.hlsl, with the fog's root signature: the game's sky measured, the sky map for rays, the camera's view of it
    ID3D12PipelineState* skyGameMapPSO = nullptr;
    ID3D12PipelineState* skyStatsPSO = nullptr;
    ID3D12PipelineState* skyMapPSO = nullptr;
    ID3D12PipelineState* skyViewPSO = nullptr;
    ID3D12PipelineState* stormSkyMapPSO = nullptr;
    ID3D12PipelineState* stormSkyViewPSO = nullptr;
    ID3D12PipelineState* stormFlashPSO = nullptr;
    // pt_emitters.hlsl: the emissive lighting's lights, built each frame (TrianglesCS, ScanCS, WriteCS, ClustersCS, GridCS),
    // and their header read back for the log
    ID3D12RootSignature* emitRS = nullptr;
    ID3D12PipelineState* emitPSO[6]{};
    Buffer emitGpu, emitReadback[FramesInFlight];
    bool emitReadbackValid[FramesInFlight]{};
    // The glowing meshes whose parts a slot's read back holds after its header (the surface lights: SceneEmitSummary)
    uint32_t emitReadbackMeshes[FramesInFlight]{};
    uint64_t emitReadbackFrame[FramesInFlight]{};   // the frame each was recorded in: its plan's (SceneEmitSummary)
    struct EmitGpuLogged
    {
        uint32_t emitters = 0, clusters = 0, left = 0, run = 0;
        std::chrono::steady_clock::time_point when{};
        bool     any = false;
    } emitGpuLogged;
    bool skyActive = false;   // this frame's: the physical sky replaces the game's (skyMode), the composite shows S_SkyView
    bool stormSkyActive = false;
    bool skyMeasured = false; // this frame's: the game's sky is measured (pt_sky.hlsl StatsCS): for the physical sky, or the
                              // ocean's foam, which its mean lights (pt_primary.hlsl)
    LARGE_INTEGER skyEpoch{};
    ID3D12PipelineState* gatherPSO = nullptr;
    // displace.hlsl (PathTracing.Relief): its passes in DisplacePass order
    ID3D12RootSignature* displaceRS = nullptr;
    ID3D12PipelineState* displacePSO[static_cast<size_t>(pt::bk::DisplacePass::Count)]{};
    // vg.hlsl (PathTracing.Relief = triangles): its vertex and triangle passes
    ID3D12RootSignature* vgRS = nullptr;
    ID3D12PipelineState* vgVerticesPSO = nullptr;
    ID3D12PipelineState* vgTrianglesPSO = nullptr;
    ID3D12PipelineState* primaryPSO = nullptr;
    ID3D12PipelineState* directPSO = nullptr;
    ID3D12PipelineState* directCausticPSO = nullptr;   // own water's caustics on the direct light (pt_direct.hlsl CausticCS)
    // The emissive lighting's point on the glowing surfaces per pixel, before the direct pass (pt_direct.hlsl EmitPickCS),
    // run where the constants say the emitters light the scene (EMIT_LIGHTING and EMIT_ON: emitPickRun, WriteConstants)
    ID3D12PipelineState* directEmitPickPSO = nullptr;
    bool emitPickRun = false;
    // The direct pass for the emissive lighting alone (pt_direct.hlsl PT_EMIT_LIGHTING): its shadow rays search only the
    // relief of the surface they leave, any other met flat (pt_shared.hlsli Visible). Where it is missing, the direct
    // pass searches all of it
    ID3D12PipelineState* directEmitPSO = nullptr;
    // The direct pass for the emissive lighting's surface lights (PT_EMIT_SURFACE_LIGHTS), as directPSO is the one for
    // the game's placed lights (PT_PLACED_LIGHTING): one pass that reads the mode at run time spills registers on RDNA4
    // (288 bytes of scratch, 2026-12-12)
    ID3D12PipelineState* directEmitSurfacePSO = nullptr;
    // Their variants without the boxes' search (PT_NO_BOX_RELIEF): virtual geometry with no relief in its boxes
    ID3D12PipelineState* primaryNoBoxPSO = nullptr;
    ID3D12PipelineState* directNoBoxPSO = nullptr;
    ID3D12PipelineState* directCausticNoBoxPSO = nullptr;
    ID3D12PipelineState* indirectDiffPSO = nullptr;
    ID3D12PipelineState* indirectSpecPSO = nullptr;
    std::vector<GraphicsPipeline> compositePSOs;
    ID3D12DescriptorHeap* rtvHeap = nullptr;
    ID3D12DescriptorHeap* dsvHeap = nullptr;

    ID3D12Resource* sharedScreen[S_FogScreen + 1]{};   // pt::ipc::SharedTexture order
    ID3D12Resource* localScreen[LocalScreenCount]{};
    // pt_fog.hlsl's volumes, cells of 8 x 8 render pixels by FogSlices of depth: the summed fog (S_Fog) and the cells,
    // alternate frames writing one (S_FogHistoryA, S_FogHistoryB); then pt_sky.hlsl's view (S_SkyView), render size
    constexpr uint32_t FogScreenCount = 4, FogVolumes = 3, FogTile = 8, FogSlices = 128;   // FogTile: FOG_TILE in pt_fog.hlsl and composite.hlsl
    ID3D12Resource* fogScreen[FogScreenCount]{};
    ID3D12Resource* fogMedia = nullptr;   // S_FogMedia: the fog's sources (pt_fog.hlsl MediaCS), the cells' size
    ID3D12Resource* fogMediaCoarse = nullptr;   // S_FogMediaCoarse: their spheres too big for those, coarse (MEDIA_COARSE_*)
    uint32_t fogCoarseCells[3]{};
    constexpr uint32_t FogCoarseXY = 8, FogCoarseZ = 4;   // MEDIA_COARSE_XY, MEDIA_COARSE_Z in pt_fog.hlsl
    uint32_t fogCells[3]{};   // the volumes' size
    bool fogRan = false;   // the fog pass ran last frame: its cells hold that frame
    bool fogActive = false;   // this frame's: the fog pass runs and the composite fogs the image with it
    bool oceanTraced = false; // the last traced frame had the ocean's mesh (pt_backend_ocean.cpp)
    float fogRange[2]{};      // the cells' nearest view depth, log(farthest / nearest)
    ID3D12PipelineState* fogIntegratePSO = nullptr;
    ID3D12PipelineState* fogScreenPSO = nullptr;
    ID3D12PipelineState* fogMediaPSO = nullptr;   // pt_fog.hlsl MediaCS: the fog's sources; none, they add nothing
    ID3D12PipelineState* fogMediaClearPSO = nullptr;   // pt_fog.hlsl MediaClearCS: the coarse cells cleared before them
    // pt_water.hlsl: the ripples of the tracer's own water, on a grid of WaterCells x WaterCells cells that follows the
    // camera. Its heights (two, alternate steps writing one), the mask of what stands in the water, the surface the
    // tracing passes read (a texture in WaterSurfaceSlot, NON_PIXEL_SHADER_RESOURCE while they run)
    // A cell is a unit (some 2 cm): rings as short as a few cells are steep enough to show and to gather light (the
    // caustics grow with their curvature); the window still reaches 512 units around the camera.
    constexpr uint32_t WaterCells = 1024;           // WATER_CELLS in pt_water.hlsl
    constexpr float    WaterCellSize = 1.0f;        // units
    constexpr double   WaterStep = 1.0 / 240.0;     // seconds a step of the ripples: speed * step / cell below 0.67
    constexpr uint32_t WaterMaxSteps = 8;           // a frame's at most; a longer one drops the rest
    constexpr float    WaterParticleCell = 3.0f;    // units: the side of the cells the water's particles are hashed in
    ID3D12RootSignature* waterRS = nullptr;
    ID3D12PipelineState* waterPlanePSO = nullptr;
    ID3D12PipelineState* waterMaskPSO = nullptr;
    ID3D12PipelineState* waterSimPSO = nullptr;
    ID3D12PipelineState* waterSurfacePSO = nullptr;
    ID3D12PipelineState* waterFlowPSO = nullptr;
    ID3D12Resource* waterTextures[6]{};             // S_WaterHeightA.. S_WaterSurfacePrev
    D3D12_RESOURCE_STATES waterSurfaceState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    bool     waterSurfaceValid = false;   // the surface holds the ripples of a step
    bool     waterActive = false;         // this frame's: the scene has own water, the grid steps
    uint32_t waterSteps = 0;              // this frame's steps
    uint32_t waterRead = 0;               // the heights the next step reads (the last one written)
    int32_t  waterOrigin[2]{};            // the grid's first cell, as of the last step
    // pt_ocean.hlsl: the ocean's coast map (docs/PathTracing_Ocean_Plan.md step 1), once per level, over the frames after
    // its meshes stop coming in: rows of rays down (ColumnCS); the seeds read back and filled on the CPU from the map's edge
    // through the water, the water it does not reach (shut off from the sea) sent back as land (SealCS); how open the water
    // is (ShelterCS); then the jump flood and the shore's distance in one frame
    constexpr uint32_t OceanCoastSize = 2048;     // OCEAN_COAST in pt_ocean.hlsl
    constexpr uint32_t OceanColumnRows = 64;      // rows a frame
    constexpr uint32_t OceanShelterRows = 16;
    constexpr float    OceanMargin = 4000.0f;     // units around the level's meshes
    ID3D12RootSignature* oceanRS = nullptr;
    ID3D12PipelineState* oceanColumnPSO = nullptr;
    ID3D12PipelineState* oceanSealPSO = nullptr;
    ID3D12PipelineState* oceanShelterPSO = nullptr;
    ID3D12PipelineState* oceanJumpPSO = nullptr;
    ID3D12PipelineState* oceanShorePSO = nullptr;
    ID3D12Resource* oceanTextures[3]{};           // S_OceanCoast, S_OceanSeedA, S_OceanSeedB
    struct OceanCoastBuild
    {
        std::string map;              // the level it is of
        uint32_t generation = ~0u;    // of the level's settings it was made with
        uint32_t placed = 0;          // the level's meshes when last looked at, and the frames since that changed
        uint32_t steady = 0;
        int      phase = -1;          // -1 waiting for the level, 0 columns, 1 the fill (read back), 2 shelter, 3 the shore,
                                      // 4 done
        uint32_t row = 0;
        uint32_t builtPlaced = 0;     // the meshes it was made with: a level that gets more than 2% more makes it again
        float    corner[2]{}, texel = 0.0f, level = 0.0f, seabed = 0.0f, slope = 0.0f;
        // A ship at sea (OceanVessel; pt_ocean.hlsl): the way its bow points when the map was made, and from the fill
        // its bow and stern on its middle line (world) and half its beam
        bool     vessel = false;
        float    heading = 0.0f;
        float    bow[2]{}, stern[2]{}, halfBeam = 0.0f;
        // ...and its outline at the water's line, a bit a texel (the fill's: 1 inside the ship), for the camera
        std::vector<uint8_t> inside;
        uint64_t started = 0;
        uint64_t readFrame = 0;       // the frame the seeds' copy for the fill was recorded in
    } oceanCoast;
    // Whether a world point lies inside a ship's outline at the water's line (the coast map's fill); false without one
    bool OceanVesselInside(float x, float y)
    {
        const OceanCoastBuild& b = oceanCoast;
        if (b.phase != 4 || !b.vessel || b.inside.empty() || !(b.texel > 0.0f))
            return false;
        const float u = (x - b.corner[0]) / b.texel, v = (y - b.corner[1]) / b.texel;
        if (u < 0.0f || v < 0.0f || u >= static_cast<float>(OceanCoastSize) || v >= static_cast<float>(OceanCoastSize))
            return false;
        const size_t i = static_cast<size_t>(v) * OceanCoastSize + static_cast<size_t>(u);
        return (b.inside[i >> 3] >> (i & 7)) & 1u;
    }
    Buffer   oceanFillRead;           // the seeds after the columns, for the fill
    bool     oceanCoastFailed = false; // its textures could not be made (logged): no coast map, nothing waits for one
    // The map's state: written (UAV) while it is made, read by the ocean's passes once it is (pt_ocean_grid.hlsl,
    // pt_water.hlsli)
    D3D12_RESOURCE_STATES oceanCoastState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    Config::Value bOceanCoastDump("PathTracingDev", "OceanCoastDump", 0);
    Buffer   oceanDump;               // PathTracingDev.OceanCoastDump: the map read back into plugins\pt_ocean_coast.bin
    uint64_t oceanDumpFrame = 0;      // the frame its copy was recorded in; 0 none waiting
    bool     waterOriginValid = false;
    double   waterClock = 0.0;            // seconds not yet stepped
    LARGE_INTEGER waterLast{};
    std::vector<Water::Splash> waterSplashes;   // waiting for a frame with a step
    ID3D12Resource* sceneColorCopy = nullptr;
    bool rasterLogged = false;
    uint32_t sceneCopyW = 0, sceneCopyH = 0;
    DXGI_FORMAT sceneCopyFormat = DXGI_FORMAT_UNKNOWN;
    uint32_t renderWidth = 0, renderHeight = 0;
    uint32_t displayWidth = 0, displayHeight = 0;
    Buffer constants;
    // The fog's zones by place (pt_fog.hlsl ZoneFog), a part per frame in flight: a header (zones, BSP nodes), the zones'
    // rows (pt::VolumeFog::ZoneRow), the level's BSP nodes (plane, back, front, the zones behind and in front)
    Buffer zoneFog;
    // Test: the fog's cells coloured by the zone each is in, an even thin fog (pt_fog.hlsl InjectCS)
    Config::Value fogZoneView("PathTracingDev", "FogZoneView", 0);
    constexpr uint64_t ZoneFogRowsOffset = 16, ZoneFogMaxZones = 256, ZoneFogRowBytes = 64, ZoneFogNodeBytes = 32;
    constexpr uint64_t ZoneFogNodesOffset = ZoneFogRowsOffset + ZoneFogMaxZones * ZoneFogRowBytes, ZoneFogMaxNodes = 16384;
    constexpr uint64_t ZoneFogStride = ZoneFogNodesOffset + ZoneFogMaxNodes * ZoneFogNodeBytes;
    uint32_t zoneFogNodesWritten[FramesInFlight]{};   // the zones' generation each part's nodes are of

    // This frame's part: the rows Resolve made, the BSP where its part does not hold the level's yet; no zones where
    // there are no rows (the camera's values stand everywhere)
    void WriteZoneFog()
    {
        if (!zoneFog.mapped)
            return;
        uint8_t* part = zoneFog.mapped + Slot() * ZoneFogStride;
        const auto& rows = VolumeFog::ZoneRows();
        const auto& nodes = Zones::Nodes();
        uint32_t header[4]{};
        static bool toldTooMany = false;
        if (!rows.empty() && rows.size() <= ZoneFogMaxZones && nodes.size() <= ZoneFogMaxNodes)
        {
            header[0] = static_cast<uint32_t>(rows.size());
            header[1] = static_cast<uint32_t>(nodes.size());
            // The zones blend where their rows differ (and in the zone view, which shows where they would)
            header[2] = VolumeFog::ZoneRowsDiffer() || fogZoneView != 0 ? 1u : 0u;
            std::memcpy(part + ZoneFogRowsOffset, rows.data(), rows.size() * ZoneFogRowBytes);
            if (zoneFogNodesWritten[Slot()] != Zones::Generation())
            {
                zoneFogNodesWritten[Slot()] = Zones::Generation();
                for (size_t i = 0; i < nodes.size(); ++i)
                {
                    uint8_t* n = part + ZoneFogNodesOffset + i * ZoneFogNodeBytes;
                    const uint32_t zones = nodes[i].zone[0] | (uint32_t(nodes[i].zone[1]) << 8);
                    std::memcpy(n, nodes[i].plane, 16);
                    std::memcpy(n + 16, &nodes[i].back, 4);
                    std::memcpy(n + 20, &nodes[i].front, 4);
                    std::memcpy(n + 24, &zones, 4);
                }
            }
        }
        else if (!rows.empty() && !std::exchange(toldTooMany, true))
            spdlog::warn("PathTracing: the fog's zones by place are off: {} zones (at most {}), {} BSP nodes (at most {})", rows.size(),
                ZoneFogMaxZones, nodes.size(), ZoneFogMaxNodes);
        std::memcpy(part, header, sizeof(header));
    }
    Buffer pickGpu, pickReadback[FramesInFlight];
    Buffer vgSeenReadback[FramesInFlight];     // the pick buffer's VG_SEEN words, a frame each
    uint64_t vgSeenFrame[FramesInFlight]{};
    bool vgSeenValid[FramesInFlight]{};
    bool   pickValid[FramesInFlight]{};
    Buffer lightProbeReadback[FramesInFlight];   // pt_light_level.cpp: the box Sam covers, a frame each
    pt::LightLevel::Probe lightProbe[FramesInFlight]{};
    bool   lightProbeValid[FramesInFlight]{};

    // raster_input.hlsl (PathTracingDev.RasterThroughSidecar): the game's own frame as the reconstructor's input
    ID3D12RootSignature* rasterInputRS = nullptr;
    ID3D12PipelineState* rasterInputPSO = nullptr;
    ID3D12Resource* rasterDepthCopy = nullptr;   // the game's depth, where its own format has no shader view (kept readable)
    uint32_t rasterInputCleared[2]{};             // the size the inputs the pass leaves alone were last cleared at
    bool rasterInputFrame = false;                // this frame's input is the game's (the composite leaves the depth alone)

    Float4x4 prevWorldToView{};
    Float4x4 prevViewToClip{};
    Float3   prevCameraPos{};
    bool     historyValid = false;
    bool     lastDenoise = true;
    uint32_t lastDebugView = 0;
    VisionMode lastVision = VisionMode::Normal;
    uint32_t jitterIndex = 0;

    LARGE_INTEGER qpcFreq{};
    LARGE_INTEGER qpcPrev{};
    bool compositeLogged = false;
    bool cameraLogged = false;

    ReconstructFrameParams pendingReconstruct{};
    Float4x4 pendingWorldToView{};
    Float4x4 pendingViewToClip{};
    Float3   pendingCameraPos{};
    bool     pendingValid = false;

    float Halton(uint32_t index, uint32_t base)
    {
        float f = 1.0f;
        float r = 0.0f;
        while (index > 0)
        {
            f /= static_cast<float>(base);
            r += f * static_cast<float>(index % base);
            index /= base;
        }
        return r;
    }

    template <size_t N>
    ID3D12RootSignature* RootSignature(const unsigned char (&code)[N], const char* name)
    {
        ID3D12RootSignature* rs = nullptr;
        if (Fail(Dev()->CreateRootSignature(0, code, N, __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&rs)), name))
            return nullptr;
        return rs;
    }

    template <size_t N>
    ID3D12PipelineState* ComputePipeline(ID3D12RootSignature* rs, const unsigned char (&code)[N], const char* name)
    {
        D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature = rs;
        desc.CS = { code, N };
        ID3D12PipelineState* pso = nullptr;
        const HRESULT hr = Dev()->CreateComputePipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso));
        if (FAILED(hr))
        {
            MEMORYSTATUSEX ms{ sizeof(ms) };
            GlobalMemoryStatusEx(&ms);
            spdlog::error("PathTracing: {} failed ({:08X}), availVA={}MB", name, static_cast<uint32_t>(hr),
                ms.ullAvailVirtual >> 20);
            LogAddressSpace("at the failure");
            Fail(hr, name);
            return nullptr;
        }
        return pso;
    }

    // The last custom material set's passes, made at startup in place of the built-in ones (PtMaterialRuntimeStartupSet)
    std::vector<PtCustomShaderBlob> startupBlobs;
    uint32_t startupMade = 0;
    constexpr size_t CustomPassCount = 14;   // pt_material_runtime.cpp Passes

    template <size_t N>
    ID3D12PipelineState* PassPipeline(ID3D12RootSignature* rs, const unsigned char (&code)[N], const char* pass, const char* name)
    {
        for (const PtCustomShaderBlob& blob : startupBlobs)
        {
            if (blob.name != pass)
                continue;
            D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
            desc.pRootSignature = rs;
            desc.CS = { blob.bytes.data(), blob.bytes.size() };
            ID3D12PipelineState* pso = nullptr;
            if (SUCCEEDED(Dev()->CreateComputePipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso))))
            {
                ++startupMade;
                return pso;
            }
            spdlog::warn("PathTracing: {} from the last custom material set failed; the built-in one instead", name);
            break;
        }
        return ComputePipeline(rs, code, name);
    }

    DXGI_FORMAT DepthFormat(DXGI_FORMAT format)
    {
        switch (format)
        {
        case DXGI_FORMAT_R16_TYPELESS:
        case DXGI_FORMAT_D16_UNORM: return DXGI_FORMAT_D16_UNORM;
        case DXGI_FORMAT_R32_TYPELESS:
        case DXGI_FORMAT_D32_FLOAT: return DXGI_FORMAT_D32_FLOAT;
        case DXGI_FORMAT_R24G8_TYPELESS:
        case DXGI_FORMAT_D24_UNORM_S8_UINT: return DXGI_FORMAT_D24_UNORM_S8_UINT;
        case DXGI_FORMAT_R32G8X24_TYPELESS:
        case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
        default: return DXGI_FORMAT_UNKNOWN;
        }
    }

    ID3D12PipelineState* CompositePipeline(DXGI_FORMAT format, DXGI_FORMAT depthFormat, DXGI_SAMPLE_DESC samples, bool modulateSensor,
        CompositeDepth depthMode = CompositeDepth::Test)
    {
        for (auto& p : compositePSOs)
            if (p.format == format && p.depthFormat == depthFormat && p.samples.Count == samples.Count &&
                p.samples.Quality == samples.Quality && p.modulateSensor == modulateSensor && p.depthMode == depthMode)
                return p.pso;

        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature = compositeRS;
        desc.VS = { PtCompositeVS, sizeof(PtCompositeVS) };
        desc.PS = { PtCompositePS, sizeof(PtCompositePS) };
        auto& blend = desc.BlendState.RenderTarget[0];
        blend.BlendEnable = TRUE;
        blend.SrcBlend = modulateSensor ? D3D12_BLEND_ZERO : D3D12_BLEND_SRC_ALPHA;
        blend.DestBlend = modulateSensor ? D3D12_BLEND_SRC_COLOR : D3D12_BLEND_INV_SRC_ALPHA;
        blend.BlendOp = D3D12_BLEND_OP_ADD;
        blend.SrcBlendAlpha = D3D12_BLEND_ONE;
        blend.DestBlendAlpha = D3D12_BLEND_ZERO;
        blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        blend.LogicOp = D3D12_LOGIC_OP_NOOP;
        blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
        desc.SampleMask = UINT_MAX;
        desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        desc.RasterizerState.DepthClipEnable = TRUE;
        desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        desc.NumRenderTargets = 1;
        desc.RTVFormats[0] = format;
        desc.SampleDesc = samples;
        desc.DSVFormat = depthFormat;
        const bool write = depthMode == CompositeDepth::Write || depthMode == CompositeDepth::WriteSky;
        const bool ocean = depthMode == CompositeDepth::WriteOcean;
        desc.DepthStencilState.DepthEnable = depthFormat != DXGI_FORMAT_UNKNOWN && depthMode != CompositeDepth::None;
        desc.DepthStencilState.DepthFunc = write ? D3D12_COMPARISON_FUNC_ALWAYS
                                         : ocean ? D3D12_COMPARISON_FUNC_LESS : D3D12_COMPARISON_FUNC_LESS_EQUAL;
        desc.DepthStencilState.DepthWriteMask = write || ocean ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        if (depthMode == CompositeDepth::WriteSky &&
            (depthFormat == DXGI_FORMAT_D24_UNORM_S8_UINT || depthFormat == DXGI_FORMAT_D32_FLOAT_S8X24_UINT))
        {
            auto& stencil = desc.DepthStencilState;
            stencil.StencilEnable = TRUE;
            stencil.StencilReadMask = 0xFF;
            stencil.StencilWriteMask = 0xFF;
            stencil.FrontFace = { D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_ZERO, D3D12_COMPARISON_FUNC_ALWAYS };
            stencil.BackFace = stencil.FrontFace;
        }
        // The ocean's: bit 0 set (the reference, OMSetStencilRef 1), the others kept
        if (ocean && (depthFormat == DXGI_FORMAT_D24_UNORM_S8_UINT || depthFormat == DXGI_FORMAT_D32_FLOAT_S8X24_UINT))
        {
            auto& stencil = desc.DepthStencilState;
            stencil.StencilEnable = TRUE;
            stencil.StencilReadMask = 0xFF;
            stencil.StencilWriteMask = 0x01;
            stencil.FrontFace = { D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_REPLACE, D3D12_COMPARISON_FUNC_ALWAYS };
            stencil.BackFace = stencil.FrontFace;
        }

        ID3D12PipelineState* pso = nullptr;
        const HRESULT hr = Dev()->CreateGraphicsPipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso));
        if (FAILED(hr))
        {
            spdlog::error("PathTracing: composite pipeline for DXGI format {} x{} failed ({:08X})", static_cast<int>(format), samples.Count,
                static_cast<uint32_t>(hr));
            pso = nullptr;
        }
        compositePSOs.push_back({ format, depthFormat, samples, modulateSensor, depthMode, pso });
        return pso;
    }

    bool EnsureLocalScreen(uint32_t rw, uint32_t rh)
    {
        if (localScreen[0] && rw == renderWidth && rh == renderHeight)
            return true;

        if (localScreen[0] && !WaitForSubmissions())
            return false;
        for (auto& tex : localScreen)
        {
            DeferRelease(tex);
            tex = nullptr;
        }
        for (auto& tex : fogScreen)
        {
            DeferRelease(tex);
            tex = nullptr;
        }
        DeferRelease(fogMedia);
        fogMedia = nullptr;
        DeferRelease(fogMediaCoarse);
        fogMediaCoarse = nullptr;
        fogRan = false;

        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        for (uint32_t i = 0; i < LocalScreenCount; ++i)
        {
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width = rw;
            desc.Height = rh;
            desc.DepthOrArraySize = 1;
            desc.MipLevels = 1;
            desc.Format = LocalScreenFormats[i];
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&localScreen[i])), "local G-buffer target"))
                return false;

            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = LocalScreenFormats[i];
            uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            Dev()->CreateUnorderedAccessView(localScreen[i], nullptr, &uav, CpuHandle(S_HitPos + i));
        }
        reflectionHistory = false;
        fogCells[0] = (rw + FogTile - 1) / FogTile;
        fogCells[1] = (rh + FogTile - 1) / FogTile;
        fogCells[2] = FogSlices;
        for (uint32_t i = 0; i < FogScreenCount; ++i)
        {
            const bool volume = i < FogVolumes;
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = volume ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width = volume ? fogCells[0] : rw;
            desc.Height = volume ? fogCells[1] : rh;
            desc.DepthOrArraySize = static_cast<UINT16>(volume ? fogCells[2] : 1);
            desc.MipLevels = 1;
            desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&fogScreen[i])), "fog target"))
                return false;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = desc.Format;
            if (volume)
            {
                uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
                uav.Texture3D.WSize = fogCells[2];
            }
            else
                uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            Dev()->CreateUnorderedAccessView(fogScreen[i], nullptr, &uav, CpuHandle(S_Fog + i));
        }
        static_assert(S_FogMedia == S_Fog + FogScreenCount, "the fog's table: its screens, then the sources' cells");
        {
            // Created zeroed; InjectCS clears each cell after reading it
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
            desc.Width = fogCells[0];
            desc.Height = fogCells[1];
            desc.DepthOrArraySize = static_cast<UINT16>(fogCells[2]);
            desc.MipLevels = 1;
            desc.Format = DXGI_FORMAT_R32_UINT;
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&fogMedia)), "fog sources' cells"))
                return false;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = desc.Format;
            uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
            uav.Texture3D.WSize = fogCells[2];
            Dev()->CreateUnorderedAccessView(fogMedia, nullptr, &uav, CpuHandle(S_FogMedia));
            // The coarse cells, cleared by MediaClearCS each frame that has sources
            fogCoarseCells[0] = (fogCells[0] + FogCoarseXY - 1) / FogCoarseXY;
            fogCoarseCells[1] = (fogCells[1] + FogCoarseXY - 1) / FogCoarseXY;
            fogCoarseCells[2] = (fogCells[2] + FogCoarseZ - 1) / FogCoarseZ;
            desc.Width = fogCoarseCells[0];
            desc.Height = fogCoarseCells[1];
            desc.DepthOrArraySize = static_cast<UINT16>(fogCoarseCells[2]);
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&fogMediaCoarse)), "fog sources' coarse cells"))
                return false;
            uav.Texture3D.WSize = fogCoarseCells[2];
            Dev()->CreateUnorderedAccessView(fogMediaCoarse, nullptr, &uav, CpuHandle(S_FogMediaCoarse));
        }
        renderWidth = rw;
        renderHeight = rh;
        return true;
    }

    bool EnsureSceneColorCopy(uint32_t w, uint32_t h, DXGI_FORMAT format)
    {
        if (sceneColorCopy && w == sceneCopyW && h == sceneCopyH && format == sceneCopyFormat)
            return true;
        if (sceneColorCopy)
        {
            DeferRelease(sceneColorCopy);
            sceneColorCopy = nullptr;
        }
        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        desc.Width = w;
        desc.Height = h;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.Flags = D3D12_RESOURCE_FLAG_NONE;
        if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&sceneColorCopy)), "scene color copy"))
            return false;

        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = format;
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        Dev()->CreateShaderResourceView(sceneColorCopy, &srv, CpuHandle(S_SceneColorCopy));
        sceneCopyW = w;
        sceneCopyH = h;
        sceneCopyFormat = format;
        return true;
    }

    // The water's grid (pt_water.hlsl), once: its textures start as still water (committed resources are zeroed)
    bool EnsureWater()
    {
        if (waterTextures[0])
            return true;
        constexpr DXGI_FORMAT formats[6]{ DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_R32G32_FLOAT, DXGI_FORMAT_R8G8_UNORM,
                                          DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT,
                                          DXGI_FORMAT_R16G16_FLOAT };
        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        for (uint32_t i = 0; i < 6; ++i)
        {
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width = WaterCells;
            desc.Height = WaterCells;
            desc.DepthOrArraySize = 1;
            desc.MipLevels = 1;
            desc.Format = formats[i];
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&waterTextures[i])), "water grid"))
                return false;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = formats[i];
            uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            Dev()->CreateUnorderedAccessView(waterTextures[i], nullptr, &uav, CpuHandle(S_WaterHeightA + i));
        }
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = formats[3];
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        Dev()->CreateShaderResourceView(waterTextures[3], &srv, CpuHandle(TextureBase + WaterSurfaceSlot));
        srv.Format = formats[4];
        Dev()->CreateShaderResourceView(waterTextures[4], &srv, CpuHandle(TextureBase + WaterFlowSlot));
        srv.Format = formats[5];
        Dev()->CreateShaderResourceView(waterTextures[5], &srv, CpuHandle(TextureBase + WaterPrevSlot));
        waterSurfaceState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        waterSurfaceValid = false;
        spdlog::info("PathTracing: the water's ripples: a grid of {} x {} cells of {} units", WaterCells, WaterCells, WaterCellSize);
        return true;
    }

    // The ocean's coast map and its seeds (pt_ocean.hlsl), once
    bool EnsureOceanCoast()
    {
        if (oceanTextures[0])
            return true;
        constexpr DXGI_FORMAT formats[3]{ DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R32_UINT, DXGI_FORMAT_R32_UINT };
        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        for (uint32_t i = 0; i < 3; ++i)
        {
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width = OceanCoastSize;
            desc.Height = OceanCoastSize;
            desc.DepthOrArraySize = 1;
            desc.MipLevels = 1;
            desc.Format = formats[i];
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&oceanTextures[i])), "ocean coast map"))
                return false;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = formats[i];
            uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            Dev()->CreateUnorderedAccessView(oceanTextures[i], nullptr, &uav, CpuHandle(S_OceanCoast + i));
        }
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = formats[0];
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        Dev()->CreateShaderResourceView(oceanTextures[0], &srv, CpuHandle(TextureBase + OceanCoastSlot));
        oceanCoast = {};
        oceanCoastState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        return true;
    }

    void OceanCoastTo(List* list, D3D12_RESOURCE_STATES state)
    {
        if (oceanCoastState != state && oceanTextures[0])
            Transition(list, oceanTextures[0], oceanCoastState, state);
        oceanCoastState = state;
    }

    // The coast map's work this frame (pt_ocean.hlsl), with the scene bound as the water's passes have it
    void OceanCoastStep(List* list, const Frame& frame, const SceneBindings& scene, D3D12_GPU_VIRTUAL_ADDRESS cb)
    {
        // A dump whose copy has finished: the map into plugins\pt_ocean_coast.bin (a header of 8 floats: corner x, y, a
        // texel's side, the sea level, the size, then RGBA16F rows)
        if (oceanDumpFrame != 0 && frame.index >= oceanDumpFrame + FramesInFlight && oceanDump.resource)
        {
            void* mapped = nullptr;
            D3D12_RANGE range{ 0, static_cast<SIZE_T>(oceanDump.size) };
            if (SUCCEEDED(oceanDump.resource->Map(0, &range, &mapped)) && mapped)
            {
                const auto path = sAsiPath / "pt_ocean_coast.bin";
                if (FILE* f = _wfopen(path.c_str(), L"wb"))
                {
                    const float header[8]{ oceanCoast.corner[0], oceanCoast.corner[1], oceanCoast.texel, oceanCoast.level,
                                           static_cast<float>(OceanCoastSize), 0, 0, 0 };
                    fwrite(header, sizeof(header), 1, f);
                    fwrite(mapped, 1, static_cast<size_t>(oceanDump.size), f);
                    fclose(f);
                    spdlog::info("PtOcean: the coast map written to {}", path.string());
                }
                D3D12_RANGE empty{ 0, 0 };
                oceanDump.resource->Unmap(0, &empty);
            }
            oceanDumpFrame = 0;
            Release(oceanDump);
        }
        if (!Ocean::On() || !oceanRS || !oceanColumnPSO || oceanCoastFailed)
            return;
        if (!EnsureOceanCoast())
        {
            oceanCoastFailed = true;
            return;
        }
        const Ocean::Values& values = Ocean::Level();
        OceanCoastBuild& b = oceanCoast;
        // A new level, new values, or a level whose meshes grew past the ones the map was made of: it starts over
        const uint32_t placed = scene.placedInstances;
        const bool grown = b.phase == 4 && placed > b.builtPlaced + b.builtPlaced / 50;
        // (or the sea level or the seabed changed: the editor's values, pt_ocean_editor.cpp)
        const bool moved = b.phase >= 0 && (b.level != (values.levelGiven ? values.level : 0.0f) || b.seabed != values.seabedDepth ||
            b.slope != values.shelfSlope || b.vessel != values.vessel || (values.vessel && b.heading != values.shipHeading));
        if (b.map != LevelSettings::Map() || b.generation != LevelSettings::Generation() || grown || moved)
        {
            if (grown)
                spdlog::info("PtOcean: the level has {} meshes now, the coast map was made of {}: it is made again", placed, b.builtPlaced);
            b = {};
            Release(oceanFillRead);
            b.map = LevelSettings::Map();
            b.generation = LevelSettings::Generation();
        }
        b.steady = placed == b.placed ? b.steady + 1 : 0;
        b.placed = placed;
        if (b.phase == 4)
            return;
        if (b.phase < 0)
        {
            // The level's meshes have stopped coming in (90 frames without a new one)
            if (b.steady < 90 || placed == 0 || scene.levelBounds[0] > scene.levelBounds[2])
                return;
            const float w = scene.levelBounds[2] - scene.levelBounds[0], h = scene.levelBounds[3] - scene.levelBounds[1];
            const float side = std::max(w, h) + 2.0f * OceanMargin;
            b.texel = side / OceanCoastSize;
            b.corner[0] = 0.5f * (scene.levelBounds[0] + scene.levelBounds[2]) - 0.5f * side;
            b.corner[1] = 0.5f * (scene.levelBounds[1] + scene.levelBounds[3]) - 0.5f * side;
            b.level = values.levelGiven ? values.level : 0.0f;
            b.seabed = values.seabedDepth;
            b.slope = values.shelfSlope;
            b.vessel = values.vessel;
            b.heading = values.shipHeading;
            b.builtPlaced = placed;
            b.phase = 0;
            b.row = 0;
            b.started = frame.index;
            spdlog::info("PtOcean: the coast map of {}: {:.0f} units square from {:.0f} {:.0f}, {:.1f} units a texel, sea level {:.1f}, "
                "{} meshes", b.map, side, b.corner[0], b.corner[1], b.texel, b.level, placed);
        }
        OceanCoastTo(list, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        list->SetComputeRootSignature(oceanRS);
        list->SetComputeRootConstantBufferView(0, cb);
        list->SetComputeRootShaderResourceView(1, scene.tlas);
        list->SetComputeRootShaderResourceView(2, scene.vertices);
        list->SetComputeRootShaderResourceView(3, scene.indices);
        list->SetComputeRootShaderResourceView(4, scene.instances);
        list->SetComputeRootShaderResourceView(5, scene.lights);
        list->SetComputeRootShaderResourceView(6, scene.lightGrid);
        list->SetComputeRootDescriptorTable(7, GpuHandle(0));
        list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
        list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
        list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
        list->SetComputeRootShaderResourceView(11, scene.materials);
        list->SetComputeRootDescriptorTable(12, GpuHandle(S_OceanCoast));
        const auto constants = [&](uint32_t x, uint32_t y)
        {
            uint32_t v[8];
            std::memcpy(&v[0], &b.corner[0], 4);
            std::memcpy(&v[1], &b.corner[1], 4);
            std::memcpy(&v[2], &b.texel, 4);
            std::memcpy(&v[3], &b.level, 4);
            v[4] = x;
            v[5] = y;
            v[6] = static_cast<uint32_t>(b.seabed) | (b.vessel ? 0x80000000u : 0u);   // VESSEL_BIT
            std::memcpy(&v[7], &b.slope, 4);
            list->SetComputeRoot32BitConstants(13, 8, v, 0);
        };
        constexpr uint32_t groups = OceanCoastSize / 8;
        constexpr uint64_t seedRowBytes = OceanCoastSize * 4;   // R32_UINT, a multiple of 256
        const D3D12_PLACED_SUBRESOURCE_FOOTPRINT seedFootprint{ 0, { DXGI_FORMAT_R32_UINT, OceanCoastSize, OceanCoastSize, 1,
                                                                     static_cast<UINT>(seedRowBytes) } };
        if (b.phase == 0 || b.phase == 2)
        {
            const uint32_t rows = b.phase == 0 ? OceanColumnRows : OceanShelterRows;
            constants(b.row, rows);
            list->SetPipelineState(b.phase == 0 ? oceanColumnPSO : oceanShelterPSO);
            list->Dispatch(groups, (rows + 7) / 8, 1);
            UavBarrier(list);
            b.row += rows;
            if (b.row < OceanCoastSize)
                return;
            b.row = 0;
            ++b.phase;
            if (b.phase == 1)
            {
                // The seeds to the CPU for the fill
                if (!CreateBuffer(oceanFillRead, seedRowBytes * OceanCoastSize, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE,
                        "ocean fill readback"))
                {
                    b.phase = 2;   // logged; the map keeps water shut off from the sea
                    return;
                }
                Transition(list, oceanTextures[1], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
                D3D12_TEXTURE_COPY_LOCATION dst{ oceanFillRead.resource, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                dst.PlacedFootprint = seedFootprint;
                D3D12_TEXTURE_COPY_LOCATION src{ oceanTextures[1], D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                src.SubresourceIndex = 0;
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
                Transition(list, oceanTextures[1], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                b.readFrame = frame.index;
            }
            return;
        }
        if (b.phase == 1)
        {
            // The fill: from the map's edge through the water (4 neighbours); water it does not reach is land
            if (frame.index < b.readFrame + FramesInFlight)
                return;
            LARGE_INTEGER t0{}, t1{}, freq{};
            QueryPerformanceCounter(&t0);
            constexpr uint32_t n = OceanCoastSize;
            constexpr uint32_t noSeed = 0xFFFFFFFFu;
            std::vector<uint32_t> seeds(size_t(n) * n);
            void* mapped = nullptr;
            D3D12_RANGE range{ 0, static_cast<SIZE_T>(oceanFillRead.size) };
            if (FAILED(oceanFillRead.resource->Map(0, &range, &mapped)) || !mapped)
            {
                spdlog::warn("PtOcean: the seeds for the coast map's fill cannot be read: water shut off from the sea stays water");
                Release(oceanFillRead);
                b.phase = 2;
                return;
            }
            std::memcpy(seeds.data(), mapped, seeds.size() * 4);
            D3D12_RANGE empty{ 0, 0 };
            oceanFillRead.resource->Unmap(0, &empty);
            Release(oceanFillRead);

            // (a ship's water texels: VESSEL_WATER | 1 a wall to the texel east, | 2 north; the fill does not cross them)
            constexpr uint32_t vesselWater = 0xFFFFFFF0u;
            const auto water = [&](size_t i) { return seeds[i] >= vesselWater; };
            const auto walls = [&](size_t i) { return seeds[i] == noSeed ? 0u : seeds[i] & 3u; };
            std::vector<uint8_t> reached(seeds.size(), 0);
            std::vector<uint32_t> open;
            open.reserve(size_t(n) * 4);
            const auto reach = [&](uint32_t x, uint32_t y)
            {
                const size_t i = size_t(y) * n + x;
                if (reached[i] || !water(i))
                    return;
                reached[i] = 1;
                open.push_back(x | (y << 16));
            };
            for (uint32_t i = 0; i < n; ++i)
            {
                reach(i, 0);
                reach(i, n - 1);
                reach(0, i);
                reach(n - 1, i);
            }
            while (!open.empty())
            {
                const uint32_t at = open.back();
                open.pop_back();
                const uint32_t x = at & 0xFFFFu, y = at >> 16;
                const size_t i = size_t(y) * n + x;
                if (x > 0 && !(walls(i - 1) & 1u)) reach(x - 1, y);
                if (x + 1 < n && !(walls(i) & 1u)) reach(x + 1, y);
                if (y > 0 && !(walls(i - n) & 2u)) reach(x, y - 1);
                if (y + 1 < n && !(walls(i) & 2u)) reach(x, y + 1);
            }
            // A ship: water with the ship on both sides of it across the map and along it is inside the ship, though the
            // sea reaches it (the cargo ship is blocks of rooms with open gaps between them, no hull round them: the gaps
            // were channels of sea through the ship). A bay open to one side stays sea; a gap of up to Slit texels
            // between two parts of the ship does not, wherever it leads (the joints between the blocks)
            if (b.vessel)
            {
                constexpr uint32_t Slit = 6;
                const auto ship = [&](uint32_t x, uint32_t y) { const size_t i = size_t(y) * n + x; return !water(i) || !reached[i]; };
                std::vector<uint8_t> joint(seeds.size(), 0);
                for (uint32_t pass = 0; pass < 2; ++pass)
                    for (uint32_t u = 0; u < n; ++u)
                    {
                        uint32_t last = n;   // the last texel of ship along this line
                        for (uint32_t v = 0; v < n; ++v)
                        {
                            if (!(pass == 0 ? ship(v, u) : ship(u, v)))
                                continue;
                            if (last < n && v - last > 1 && v - last <= Slit + 1)
                                for (uint32_t k = last + 1; k < v; ++k)
                                    joint[pass == 0 ? size_t(u) * n + k : size_t(k) * n + u] = 1;
                            last = v;
                        }
                    }
                for (size_t i = 0; i < joint.size(); ++i)
                    if (joint[i])
                        reached[i] = 0;
                std::vector<uint32_t> rowMin(n, n), rowMax(n, 0), colMin(n, n), colMax(n, 0);
                for (uint32_t y = 0; y < n; ++y)
                    for (uint32_t x = 0; x < n; ++x)
                    {
                        if (!ship(x, y))
                            continue;
                        rowMin[y] = std::min(rowMin[y], x);
                        rowMax[y] = std::max(rowMax[y], x);
                        colMin[x] = std::min(colMin[x], y);
                        colMax[x] = std::max(colMax[x], y);
                    }
                for (uint32_t y = 0; y < n; ++y)
                    for (uint32_t x = rowMin[y]; x < rowMax[y]; ++x)
                        if (y > colMin[x] && y < colMax[x])
                            reached[size_t(y) * n + x] = 0;
            }
            size_t land = 0, sea = 0, shut = 0;
            // A ship: its ends along its heading and its sides across it
            constexpr float Degrees = 3.14159265f / 180.0f;
            const float ahead[2]{ std::cos(b.heading * Degrees), std::sin(b.heading * Degrees) };
            float along[2]{ 1e30f, -1e30f }, across[2]{ 1e30f, -1e30f };
            for (uint32_t y = 0; y < n; ++y)
                for (uint32_t x = 0; x < n; ++x)
                {
                    const size_t i = size_t(y) * n + x;
                    if (!water(i))
                        ++land;
                    else if (reached[i])
                    {
                        seeds[i] = noSeed;
                        ++sea;
                        continue;
                    }
                    else
                    {
                        seeds[i] = x | (y << 16);
                        ++shut;
                    }
                    if (b.vessel)
                    {
                        const float px = b.corner[0] + (x + 0.5f) * b.texel, py = b.corner[1] + (y + 0.5f) * b.texel;
                        const float s = px * ahead[0] + py * ahead[1], l = py * ahead[0] - px * ahead[1];
                        along[0] = std::min(along[0], s);
                        along[1] = std::max(along[1], s);
                        across[0] = std::min(across[0], l);
                        across[1] = std::max(across[1], l);
                    }
                }
            b.inside.clear();
            if (b.vessel)
            {
                b.inside.assign((seeds.size() + 7) / 8, 0);
                for (size_t i = 0; i < seeds.size(); ++i)
                    if (seeds[i] != noSeed)
                        b.inside[i >> 3] |= static_cast<uint8_t>(1u << (i & 7));
            }
            if (b.vessel && along[0] <= along[1])
            {
                const float mid = 0.5f * (across[0] + across[1]);
                b.bow[0] = along[1] * ahead[0] - mid * ahead[1];
                b.bow[1] = along[1] * ahead[1] + mid * ahead[0];
                b.stern[0] = along[0] * ahead[0] - mid * ahead[1];
                b.stern[1] = along[0] * ahead[1] + mid * ahead[0];
                b.halfBeam = 0.5f * (across[1] - across[0]);
                spdlog::info("PtOcean: the ship of {}: {:.0f} units long, {:.0f} wide at the water's line, its bow at {:.0f} {:.0f}, "
                    "its stern at {:.0f} {:.0f}", b.map, along[1] - along[0], 2.0f * b.halfBeam, b.bow[0], b.bow[1], b.stern[0], b.stern[1]);
            }
            if (shut != 0 || b.vessel)
            {
                Buffer upload;
                if (CreateBuffer(upload, seedRowBytes * n, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "ocean fill upload")
                    && SUCCEEDED(upload.resource->Map(0, &empty, &mapped)) && mapped)
                {
                    std::memcpy(mapped, seeds.data(), seeds.size() * 4);
                    upload.resource->Unmap(0, nullptr);
                    Transition(list, oceanTextures[1], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_DEST);
                    D3D12_TEXTURE_COPY_LOCATION dst{ oceanTextures[1], D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                    dst.SubresourceIndex = 0;
                    D3D12_TEXTURE_COPY_LOCATION src{ upload.resource, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                    src.PlacedFootprint = seedFootprint;
                    list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
                    Transition(list, oceanTextures[1], D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                    constants(0, 0);
                    list->SetPipelineState(oceanSealPSO);
                    list->Dispatch(groups, groups, 1);
                    UavBarrier(list);
                }
                else
                    spdlog::warn("PtOcean: the coast map's fill cannot be sent back: water shut off from the sea stays water");
                Release(upload);
            }
            QueryPerformanceCounter(&t1);
            QueryPerformanceFrequency(&freq);
            spdlog::info("PtOcean: the coast map's fill: {} texels land, {} open sea, {} water shut off from it{} made land ({:.1f} ms)",
                land, sea, shut, b.vessel ? " or inside the ship" : "", 1000.0 * double(t1.QuadPart - t0.QuadPart) / double(freq.QuadPart));
            b.phase = 2;
            return;
        }
        // The jump flood (steps 1024 .. 1), then the shore
        uint32_t read = 0;
        list->SetPipelineState(oceanJumpPSO);
        for (uint32_t step = OceanCoastSize / 2; step >= 1; step /= 2)
        {
            constants(step, read);
            list->Dispatch(groups, groups, 1);
            UavBarrier(list);
            read ^= 1u;
        }
        constants(0, read);
        list->SetPipelineState(oceanShorePSO);
        list->Dispatch(groups, groups, 1);
        UavBarrier(list);
        b.phase = 4;
        spdlog::info("PtOcean: the coast map of {} is made ({} frames)", b.map, frame.index - b.started);
        if (bOceanCoastDump != 0 && oceanDumpFrame == 0)
        {
            constexpr uint64_t rowBytes = OceanCoastSize * 8;   // RGBA16F, a multiple of 256
            if (CreateBuffer(oceanDump, rowBytes * OceanCoastSize, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, "ocean coast dump"))
            {
                Transition(list, oceanTextures[0], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
                D3D12_TEXTURE_COPY_LOCATION dst{ oceanDump.resource, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R16G16B16A16_FLOAT, OceanCoastSize, OceanCoastSize, 1, static_cast<UINT>(rowBytes) };
                D3D12_TEXTURE_COPY_LOCATION src{ oceanTextures[0], D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                src.SubresourceIndex = 0;
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
                Transition(list, oceanTextures[0], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                oceanDumpFrame = frame.index;
            }
        }
        OceanCoastTo(list, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }

    // This frame's water: whether the grid steps and how often, where it lies, the level's values and the splashes
    void WriteWaterConstants(FrameConstants& c, const SceneBindings& scene, const Settings& settings)
    {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const double elapsed = waterLast.QuadPart && qpcFreq.QuadPart > 0
            ? static_cast<double>(now.QuadPart - waterLast.QuadPart) / static_cast<double>(qpcFreq.QuadPart) : 0.0;
        waterLast = now;
        waterActive = Water::On() && scene.ownWater && waterRS && settings.debugView != Debug_Material && EnsureWater();
        waterSteps = 0;
        if (waterActive)
        {
            waterClock = std::min(waterClock + std::clamp(elapsed, 0.0, 0.25), WaterStep * WaterMaxSteps);
            waterSteps = static_cast<uint32_t>(waterClock / WaterStep);
            waterClock -= waterSteps * WaterStep;
        }
        else
            waterClock = 0.0;
        // The grid's window around the camera, moved at a step (the surface the tracing passes read is the last step's)
        int32_t previous[2]{ waterOrigin[0], waterOrigin[1] };
        if (waterSteps > 0)
        {
            waterOrigin[0] = static_cast<int32_t>(std::floor(c.cameraPos[0] / WaterCellSize)) - static_cast<int32_t>(WaterCells / 2);
            waterOrigin[1] = static_cast<int32_t>(std::floor(c.cameraPos[1] / WaterCellSize)) - static_cast<int32_t>(WaterCells / 2);
            if (!waterOriginValid)
            {
                previous[0] = waterOrigin[0] + static_cast<int32_t>(WaterCells) * 4;   // all of it new
                previous[1] = waterOrigin[1];
            }
            waterOriginValid = true;
        }
        const Water::Values& level = Water::Level();
        static LARGE_INTEGER epoch = now;
        const double seconds = qpcFreq.QuadPart > 0 ? static_cast<double>(now.QuadPart - epoch.QuadPart) / static_cast<double>(qpcFreq.QuadPart) : 0.0;
        const float wave[4]{ level.waveHeight, level.waveLength, level.wind * 3.14159265f / 180.0f, static_cast<float>(std::fmod(seconds, 3600.0)) };
        const float grid[4]{ WaterCellSize, static_cast<float>(WaterCells), level.rippleSpeed, level.rippleDamping };
        const float body[4]{ level.colourGiven ? level.colour.x : -1.0f, level.colour.y, level.colour.z, level.depth };
        const float sim[4]{ static_cast<float>(WaterStep), level.ripplePush, level.rippleMax, level.caustics };
        std::memcpy(c.waterWave, wave, sizeof(wave));
        std::memcpy(c.waterGrid, grid, sizeof(grid));
        std::memcpy(c.waterBody, body, sizeof(body));
        std::memcpy(c.waterSim, sim, sizeof(sim));
        // The volume under the surface (pt_primary.hlsl WaterVolume): the level's values are per 100 units, particles
        // per 1000 cubic units; one particle at most in a cell of WaterParticleCell units
        const float cell = WaterParticleCell;
        const float absorb[4]{ level.absorption.x * 0.01f, level.absorption.y * 0.01f, level.absorption.z * 0.01f,
                               level.absorptionGiven ? 1.0f : 0.0f };
        const float volume[4]{ level.turbidity * 0.01f, std::min(level.particles * cell * cell * cell * 0.001f, 1.0f),
                               level.particleSize, cell };
        std::memcpy(c.waterAbsorb, absorb, sizeof(absorb));
        std::memcpy(c.waterVolume, volume, sizeof(volume));
        // Last frame's surface, for the motion of what is seen through it (pt_primary.hlsl): the waves at the time then,
        // the ripples' slope SurfaceCS kept (there is one once it has run). z: the light the water reflects onto what stands
        // over it, times (pt_direct.hlsl ReflectedCaustic; 0, none, unless PathTracing.WaterReflectedCaustics). w: the
        // caustics of standing sheets of the game's water, times (pt_direct.hlsl SheetCaustic; 0 none: without
        // PathTracing.WaterCaustics, or with no water in the scene that is not a puddle)
        const float prev[4]{ static_cast<float>(std::clamp(elapsed, 0.0, 0.25)), waterActive && waterSurfaceValid ? 1.0f : 0.0f,
                             Water::ReflectionOn() ? level.reflection : 0.0f,
                             Water::CausticsOn() && scene.gameWater ? level.sheetCaustics : 0.0f };
        std::memcpy(c.waterPrev, prev, sizeof(prev));
        c.waterOrigin[0] = waterOrigin[0];
        c.waterOrigin[1] = waterOrigin[1];
        c.waterOrigin[2] = previous[0];
        c.waterOrigin[3] = previous[1];
        // The game's splashes since the last step (a frame without one keeps them for the next)
        auto fresh = Water::TakeSplashes();
        if (waterActive)
            waterSplashes.insert(waterSplashes.end(), fresh.begin(), fresh.end());
        uint32_t splashes = 0;
        if (waterSteps > 0)
        {
            for (const auto& splash : waterSplashes)
            {
                if (splashes == std::size(c.waterSplash))
                    break;
                const float row[4]{ splash.position.x, splash.position.y, splash.position.z, splash.strength * level.splash };
                std::memcpy(c.waterSplash[splashes++], row, sizeof(row));
            }
            waterSplashes.clear();
        }
        if (!waterActive)
            waterSplashes.clear();
        // WATER_OWN, WATER_CAUSTICS, WATER_RIPPLES (pt_water.hlsli)
        const bool ripples = waterActive && (waterSurfaceValid || waterSteps > 0);
        c.waterInfo[0] = (Water::On() ? 1u : 0u) | (Water::CausticsOn() ? 2u : 0u) | (ripples ? 4u : 0u);
        c.waterInfo[1] = WaterSurfaceSlot;
        c.waterInfo[2] = splashes;
        c.waterInfo[3] = waterSteps;
        static int logged = -1;
        if (std::exchange(logged, waterActive ? 1 : 0) != (waterActive ? 1 : 0))
            spdlog::info("PathTracing: own water {} (setting {}, in the scene {})", waterActive ? "on" : "off", Water::On(), scene.ownWater);
    }

    bool EnsureTargets(uint32_t dw, uint32_t dh, const Settings& settings)
    {
        uint32_t rw = dw, rh = dh;
        if (!ReconstructEnsure(dw, dh, settings, rw, rh, sharedScreen))
            return false;
        const bool resized = (rw != renderWidth || rh != renderHeight || dw != displayWidth || dh != displayHeight);
        if (!EnsureLocalScreen(rw, rh))
            return false;
        displayWidth = dw;
        displayHeight = dh;
        if (resized)
        {
            historyValid = false;
            jitterIndex = 0;
        }
        return true;
    }

    Float4x4 Inverse(const Float4x4& matrix)
    {
        float m[16];
        memcpy(m, matrix.m, sizeof(m));
        float inv[16];
        inv[0]  =  m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
        inv[4]  = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
        inv[8]  =  m[4] * m[9]  * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
        inv[12] = -m[4] * m[9]  * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
        inv[1]  = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
        inv[5]  =  m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
        inv[9]  = -m[0] * m[9]  * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
        inv[13] =  m[0] * m[9]  * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
        inv[2]  =  m[1] * m[6]  * m[15] - m[1] * m[7]  * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7]  - m[13] * m[3] * m[6];
        inv[6]  = -m[0] * m[6]  * m[15] + m[0] * m[7]  * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7]  + m[12] * m[3] * m[6];
        inv[10] =  m[0] * m[5]  * m[15] - m[0] * m[7]  * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7]  - m[12] * m[3] * m[5];
        inv[14] = -m[0] * m[5]  * m[14] + m[0] * m[6]  * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6]  + m[12] * m[2] * m[5];
        inv[3]  = -m[1] * m[6]  * m[11] + m[1] * m[7]  * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9]  * m[2] * m[7]  + m[9]  * m[3] * m[6];
        inv[7]  =  m[0] * m[6]  * m[11] - m[0] * m[7]  * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8]  * m[2] * m[7]  - m[8]  * m[3] * m[6];
        inv[11] = -m[0] * m[5]  * m[11] + m[0] * m[7]  * m[9]  + m[4] * m[1] * m[11] - m[4] * m[3] * m[9]  - m[8]  * m[1] * m[7]  + m[8]  * m[3] * m[5];
        inv[15] =  m[0] * m[5]  * m[10] - m[0] * m[6]  * m[9]  - m[4] * m[1] * m[10] + m[4] * m[2] * m[9]  + m[8]  * m[1] * m[6]  - m[8]  * m[2] * m[5];

        Float4x4 r{};
        const float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
        if (std::fabs(det) < 1e-20f)
        {
            for (int i = 0; i < 4; i++)
                r.m[i][i] = 1.0f;
            return r;
        }
        for (int i = 0; i < 16; i++)
            r.m[i / 4][i % 4] = inv[i] / det;
        return r;
    }

    Float3 Normalize3(Float3 v, Float3 fallback)
    {
        const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
        return len > 1e-6f ? Float3{ v.x / len, v.y / len, v.z / len } : fallback;
    }

    void TransitionShared(List* list, uint32_t begin, uint32_t end, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after)
    {
        if (before == after)
            return;
        D3D12_RESOURCE_BARRIER barriers[std::size(sharedScreen)]{};
        uint32_t count = 0;
        for (uint32_t i = begin; i < end; ++i)
        {
            if (!sharedScreen[i])
                continue;
            auto& b = barriers[count++];
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = sharedScreen[i];
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = before;
            b.Transition.StateAfter = after;
        }
        if (count > 0)
            list->ResourceBarrier(count, barriers);
    }

    // Bits above the light grid side in FrameConstants.lightGridSide (matches pt_shared.hlsli)
    constexpr uint32_t FlagRasterAlbedo     = 1u << 17;
    constexpr uint32_t FlagRasterReflection = 1u << 18;
    constexpr uint32_t FlagGameTranslucency = 1u << 19;
    constexpr uint32_t FlagRasterSurface    = 1u << 20;
    constexpr uint32_t FlagRasterAmbient    = 1u << 21;
    constexpr uint32_t FlagParity           = 1u << 22;
    constexpr uint32_t FlagRasterReceiver   = 1u << 23;
    constexpr uint32_t FlagNoAmbient        = 1u << 24;
    constexpr uint32_t FlagRelief           = 1u << 25;
    constexpr uint32_t FlagReliefSeamFade   = 1u << 26;
    constexpr uint32_t FlagReliefCarve      = 1u << 27;
    constexpr uint32_t FlagGlassShadows     = 1u << 28;
    constexpr uint32_t FlagVirtualGeometry  = 1u << 29;
    // PathTracingDev.ReliefProbe bits 1 and 8 (relief.hlsli): no ReliefPassed ray, no seen-section marks
    // Virtual geometry with no relief traced in its boxes: the camera pass skips ReliefCrossing (relief.hlsli)
    constexpr uint32_t FlagNoBoxRelief      = 1u << 16;
    constexpr uint32_t FlagVgProbeNoPassed  = 1u << 30;
    constexpr uint32_t FlagVgProbeNoSeen    = 1u << 31;

    // Test setting: direct light only (no bounces), for comparing the traced image with the
    // native one pixel by pixel
    Config::Value bPtParity("PathTracingDev", "Parity", 0);

    // transferMode bits of composite.hlsl above the transfer function
    constexpr uint32_t TransferEffects = 0x200u;
    constexpr uint32_t TransferUnlit   = 0x400u;
    constexpr uint32_t TransferGlassOverSky = 0x800u;
    // With TransferGlassOverSky: the physical sky (S_SkyView) in place of the game's
    constexpr uint32_t TransferPhysicalSky = 0x1000u;
    // The pass before the composite where the trace went past a relief's flat surface: the traced depth into the game's
    // (CompositeDepth::Write); with TransferReliefSky its draw for where the trace sees the sky (CompositeDepth::WriteSky)
    constexpr uint32_t TransferReliefDepth = 0x2000u;
    constexpr uint32_t TransferReliefSky   = 0x4000u;
    // The pass after those where the camera's first water is the ocean (pt_primary.hlsl S_F0.a): its depth and stencil
    // bit 0 (CompositeDepth::WriteOcean)
    constexpr uint32_t TransferOceanDepth  = 0x8000u;
    // With it and the composite after it: the ocean up to the sky zone's dome, over the dark rows its edge ends in
    constexpr uint32_t TransferOceanHorizon = 0x10000u;
    constexpr uint32_t TransferStormSky = 0x20000u;

    void WriteNullRasterViews()
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        for (uint32_t slot : { S_RasterAlbedo, S_RasterReflection, S_RasterEffects, S_RasterUnlit, S_RasterNormal, S_RasterSpecular, S_RasterAmbient, S_RasterReceiver, S_RasterVertexNormal, S_RasterOmniFalloff, S_RasterGameSpecular, S_RasterRainNormal, S_RasterReflectionNormal })
            Dev()->CreateShaderResourceView(nullptr, &srv, CpuHandle(slot));
    }

    // Rewritten every frame: the D3D9 target behind it can be recreated at any time
    bool BindRasterView(ID3D12Resource* layer, uint32_t slot)
    {
        if (!layer)
            return false;
        const D3D12_RESOURCE_DESC desc = layer->GetDesc();
        D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
        switch (desc.Format)
        {
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: srv.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; break;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS:     srv.Format = DXGI_FORMAT_B8G8R8A8_UNORM; break;
        case DXGI_FORMAT_R8G8B8A8_TYPELESS:     srv.Format = DXGI_FORMAT_R8G8B8A8_UNORM; break;
        case DXGI_FORMAT_R10G10B10A2_TYPELESS:  srv.Format = DXGI_FORMAT_R10G10B10A2_UNORM; break;
        default:                                srv.Format = desc.Format; break;
        }
        srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srv.Texture2D.MipLevels = 1;
        Dev()->CreateShaderResourceView(layer, &srv, CpuHandle(slot));
        if (!rasterLogged)
            spdlog::info("PathTracing: raster layers bound, {}x{} DXGI format {}", desc.Width, desc.Height, static_cast<int>(srv.Format));
        rasterLogged = true;
        return true;
    }

    D3D12_GPU_VIRTUAL_ADDRESS WriteConstants(const Frame& frame, const SceneBindings& scene, const Settings& settings,
        const Float4x4& viewToWorld, const float (&jitter)[2], uint32_t rasterFlags)
    {
        const Camera& camera = frame.camera;
        FrameConstants c{};
        c.viewToWorld = viewToWorld;
        c.worldToView = camera.worldToView;
        c.viewToClip = camera.viewToClip;
        c.prevWorldToView = historyValid ? prevWorldToView : camera.worldToView;
        c.prevViewToClip = historyValid ? prevViewToClip : camera.viewToClip;
        c.proj[0] = camera.viewToClip.m[0][0];
        c.proj[1] = camera.viewToClip.m[1][1];
        c.proj[2] = camera.viewToClip.m[2][0];
        c.proj[3] = camera.viewToClip.m[2][1];
        if (c.proj[0] == 0.0f || c.proj[1] == 0.0f)
            c.proj[0] = c.proj[1] = 1.0f;

        c.cameraPos[0] = viewToWorld.m[3][0];
        c.cameraPos[1] = viewToWorld.m[3][1];
        c.cameraPos[2] = viewToWorld.m[3][2];
        if (!cameraLogged && camera.valid)
        {
            const auto& v = camera.viewToClip.m;
            spdlog::info("PathTracing: camera origin {:.0f},{:.0f},{:.0f}; proj diag {:.3f} {:.3f} {:.4f} {:.3f}",
                c.cameraPos[0], c.cameraPos[1], c.cameraPos[2], v[0][0], v[1][1], v[2][2], v[3][2]);
            cameraLogged = true;
        }

        c.frameIndex = static_cast<uint32_t>(frame.index);
        c.renderSize[0] = renderWidth;
        c.renderSize[1] = renderHeight;
        c.displaySize[0] = displayWidth;
        c.displaySize[1] = displayHeight;
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
        c.lightCount = scene.lightCount;
        c.bounces = settings.bounces;
        c.samples = settings.samples;
        c.debugView = settings.debugView;
        c.historyValid = historyValid ? 1u : 0u;
        if (bPtReflectionBuffer != 0 && reflectionTracePSO && reflectionResolvePSO)
            c.reflectionMode = ReflOn | (reflectionHistory && historyValid ? ReflHistory : 0u) | (reflectionSecond ? ReflWriteSecond : 0u);
        c.pixelSpread = 2.0f / (std::fabs(c.proj[1]) * static_cast<float>(renderHeight));

        // The emissive lighting has none of the game's ambient (EMIT_LIGHTING)
        const Float3 amb = scene.emitLighting ? Float3{}
            : (frame.env.ambient.x > 0 || frame.env.ambient.y > 0 || frame.env.ambient.z > 0) ? frame.env.ambient : frame.ambient;
        c.ambient[0] = amb.x;
        c.ambient[1] = amb.y;
        c.ambient[2] = amb.z;
        c.exposure = settings.exposure;
        // An interior zone's sky is its ambient (pt_lights.cpp), so it goes with the ambient
        const bool noSky = (rasterFlags & FlagNoAmbient) != 0 && frame.env.interiorZone;
        const Float3 zenith = noSky ? Float3{} : frame.env.skyZenith;
        const Float3 horizon = noSky ? Float3{} : frame.env.skyHorizon;
        c.skyZenith[0] = zenith.x;
        c.skyZenith[1] = zenith.y;
        c.skyZenith[2] = zenith.z;
        c.interiorZone = frame.env.interiorZone ? 1u : 0u;
        c.skyHorizon[0] = horizon.x;
        c.skyHorizon[1] = horizon.y;
        c.skyHorizon[2] = horizon.z;
        c.fogDensity = frame.env.fogDensity;
        c.fogColor[0] = frame.env.fogColor.x;
        c.fogColor[1] = frame.env.fogColor.y;
        c.fogColor[2] = frame.env.fogColor.z;
        c.fogStart = frame.env.fogStart;
        c.lightGridOrigin = scene.lightGridOrigin;
        c.fogEnd = frame.env.fogEnd;
        c.lightGridScale = scene.lightGridScale;
        c.lightGridSide = 12u | rasterFlags |
            (Capture::GameDrawsTranslucency() ? FlagGameTranslucency : 0u) | (DisplacementEnabled() ? FlagRelief : 0u) |
            (ReliefSeamFade() ? FlagReliefSeamFade : 0u) | (ReliefCarve() ? FlagReliefCarve : 0u) |
            (GlassShadows() ? FlagGlassShadows : 0u) | (VirtualGeometryEnabled() ? FlagVirtualGeometry : 0u) |
            (VirtualGeometryEnabled() && VirtualGeometrySkipCrossing() && !scene.boxRelief ? FlagNoBoxRelief : 0u) |
            ((VirtualGeometryProbe() & 1u) ? FlagVgProbeNoPassed : 0u) | ((VirtualGeometryProbe() & 8u) ? FlagVgProbeNoSeen : 0u);
        if (camera.sky.valid)
        {
            c.skyValid = 1;
            c.skyOrigin[0] = camera.sky.origin.x;
            c.skyOrigin[1] = camera.sky.origin.y;
            c.skyOrigin[2] = camera.sky.origin.z;
            if (camera.sky.fog)
            {
                std::memcpy(c.skyFogShape, camera.sky.fogShape, sizeof(c.skyFogShape));
                std::memcpy(c.skyFogColour, camera.sky.fogColour, sizeof(camera.sky.fogColour));
                c.skyFogColour[3] = 1.0f;
            }
            for (int i = 0; i < 3; ++i)
            {
                c.skyDirX[i] = camera.sky.fromMain.m[i][0];
                c.skyDirY[i] = camera.sky.fromMain.m[i][1];
                c.skyDirZ[i] = camera.sky.fromMain.m[i][2];
            }
        }

        std::memcpy(c.roomTextures, scene.roomTextures, sizeof(c.roomTextures));

        LevelSettings::Poll();
        const auto* weatherZone = Zones::Find(Zones::Camera());
        const float skyWeather = StormSky::Weather(weatherZone ? weatherZone->key : std::string{});
        const bool stormSky = StormSky::Enabled();
        const float stormFlash = StormSky::Flash(c.stormFlashPosition[0], c.stormFlashPosition[1], c.stormFlashPosition[2]);
        c.stormFlash = stormSky ? stormFlash * skyWeather : 0.0f;
        stormSkyActive = stormSky && camera.sky.valid && fogScreen[3] && !Capture::GameDrawsTranslucency() &&
            (settings.debugView == Debug_Final || settings.debugView == Debug_Split);
        // The authored storm sky or physical sky, where there is a sky zone and the final image shows it
        // With traced glass: the pass that lays it over the game's sky runs only then (CompositeGlassOverSky)
        // Diagnostics (PT_DIAG_SKYVIEW=1): the game's sky as the tracer reads it (SkyLayersFull: what a ray that leaves
        // the world gets) shown in place of the game's own sky, to compare the two (skyMode 4, pt_sky.hlsl ViewCS)
        static const bool skyViewDiag = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG_SKYVIEW", b, sizeof(b)) > 0 && b[0] == '1'; }();
        skyActive = (settings.sky || stormSky || skyViewDiag) && camera.sky.valid && fogScreen[3] && !Capture::GameDrawsTranslucency() &&
            (settings.debugView == Debug_Final || settings.debugView == Debug_Split);
        c.skyMode = !skyActive ? 0u : stormSky ? 8u : skyViewDiag && !settings.sky ? 4u : scene.skyGlow ? 3u : 1u;
        c.skyWeather = skyWeather;
        skyMeasured = skyActive || (scene.oceanRecord != ~0u && camera.sky.valid && fogScreen[3]);
        {
            static int loggedSky = -1;
            if (loggedSky != static_cast<int>(skyActive))
                spdlog::info("PathTracing: {} sky {} (physical setting {}, storm setting {}, weather {:.2f}, sky zone {}, view {}, debug view {}, game translucency {})",
                    stormSky ? "storm" : "physical", skyActive ? "on" : "off", settings.sky, stormSky, skyWeather, camera.sky.valid, fogScreen[3] != nullptr, settings.debugView,
                    Capture::GameDrawsTranslucency());
            loggedSky = static_cast<int>(skyActive);
        }
        {
            LARGE_INTEGER now{};
            QueryPerformanceCounter(&now);
            const double seconds = qpcFreq.QuadPart > 0 ? static_cast<double>(now.QuadPart - skyEpoch.QuadPart) / static_cast<double>(qpcFreq.QuadPart) : 0.0;
            c.skyTime = static_cast<float>(std::fmod(seconds, 20000.0));
        }
        c.skyLight = LevelSettings::SkyLight();
        {
            const float shadowDepth = LevelSettings::ReliefShadowDepth();
            c.reliefShadow = shadowDepth > 0.0f ? std::max(scene.reliefDepth / shadowDepth, 0.01f) : 1.0f;
        }

        // The volumetric fog: the level's values, the game's fog as its world shaders drew it this frame where they give none
        const VolumeFog::Values fog = VolumeFog::Resolve(Raster::CurrentFog(), frame.env,
            { c.cameraPos[0], c.cameraPos[1], c.cameraPos[2] });
        fogActive = fog.on && fogScreen[0];
        WriteZoneFog();
        static const bool fogDiag = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG", b, sizeof(b)) > 0 && b[0] == '1'; }();
        if (fogDiag)
        {   // TEMP diagnostic: FOGDIAG, the fog's values per frame
            const auto& gf = Raster::CurrentFog();
            spdlog::info("FOGDIAG on={} density={:.7f} light={:.4f},{:.4f},{:.4f} game valid={} colour={:.3f},{:.3f},{:.3f} scale={:.5f} bias={:.4f} env={:.3f}/{:.0f}-{:.0f}",
                fog.on, fog.density, fog.light.x, fog.light.y, fog.light.z, gf.valid, gf.colour[0], gf.colour[1], gf.colour[2], gf.scale, gf.bias,
                frame.env.fogDensity, frame.env.fogStart, frame.env.fogEnd);
        }
        if (fogActive)
        {
            const float logRange = std::log(std::max(fog.farDepth / fog.nearDepth, 1.01f));
            const float shape[4]{ fog.density, fog.heightFalloff, fog.baseHeight, fog.anisotropy };
            const float light[4]{ fog.light.x, fog.light.y, fog.light.z, fog.lightScale };
            const float range[4]{ fog.nearDepth, fog.farDepth, logRange, fog.lightMax };
            std::memcpy(c.volumeShape, shape, sizeof(shape));
            std::memcpy(c.volumeLight, light, sizeof(light));
            std::memcpy(c.volumeRange, range, sizeof(range));
            const float noise[4]{ fog.noiseAmount, 1.0f / std::max(fog.noiseSize, 10.0f), fog.noiseSpeed, fog.lightFalloff };
            std::memcpy(c.volumeNoise, noise, sizeof(noise));
            // Last frame's cells are kept where the view went on, at the same depths
            const bool keep = fogRan && historyValid && fogRange[0] == fog.nearDepth && fogRange[1] == logRange;
            c.volumeSize[0] = fogCells[0];
            c.volumeSize[1] = fogCells[1];
            c.volumeSize[2] = fogCells[2];
            c.volumeSize[3] = (keep ? 1u : 0u) | (fogZoneView != 0 ? 2u : 0u);
            fogRange[0] = fog.nearDepth;
            fogRange[1] = logRange;
        }
        {
            static int logged = -1;
            if (std::exchange(logged, fogActive ? 1 : 0) != (fogActive ? 1 : 0))
                spdlog::info("PathTracing: volumetric fog {} (map {}, density {:.6f}/unit, light {:.4f} {:.4f} {:.4f}, lights x{}, depth {}..{}, camera height {:.0f})",
                    fogActive ? "on" : "off", LevelSettings::Map(), fog.density, fog.light.x, fog.light.y, fog.light.z,
                    fog.lightScale, fog.nearDepth, fog.farDepth, c.cameraPos[2]);
        }

        WriteWaterConstants(c, scene, settings);
        OceanConstants(scene.oceanRecord, c.oceanInfo, c.oceanLengths, c.oceanLongest, c.oceanCoast, c.oceanShape, c.oceanFoam, &c.oceanSpray[1], c.oceanDrift);
        c.oceanFoam[3] = skyMeasured ? 1.0f : 0.0f;
        // The fog's share of the foam's light (OceanFoamFog): as much of the fog's light as a sky ray takes through its
        // whole depth (pt_shared.hlsli FogSkyRay), which is what the sea beside the foam mirrors
        // A ship seen from outside it: its sea is whole up to its hull (pt_water.hlsli OceanDryAt). From inside it (on
        // its decks, in its rooms) the sea is looked through inside its outline, as it was
        if (c.oceanDrift[2] > 0.5f && oceanCoast.phase == 4 && !OceanVesselInside(c.cameraPos[0], c.cameraPos[1]))
            c.oceanDrift[2] = 2.0f;
        c.oceanDrift[3] = c.volumeShape[0] > 0.0f ? Ocean::Level().foamFog * (1.0f - std::exp(-c.volumeShape[0] * c.volumeRange[1])) : 0.0f;
        c.oceanSpray[0] = Ocean::Level().spray;
        oceanTraced = scene.oceanRecord != ~0u;

        // The emitters' grid around the camera, on whole cells: a cell keeps its place while the camera moves within one
        for (int i = 0; i < 3; ++i)
            c.emitGrid[i] = (std::floor(c.cameraPos[i] / EmitCellSize) - 0.5f * EmitGridSide) * EmitCellSize;
        c.emitGrid[3] = EmitCellSize;
        c.emitInfo[0] = scene.emitMeshes;
        c.emitInfo[1] = scene.emitTriangles;
        c.emitInfo[2] = 0;
        // EMIT_ON with the pass that picks from them: the direct pass reads its picks then. Not where the glowing
        // surfaces are lights of the light list (scene.emitSurfaceLights)
        const bool emitOn = scene.emitTriangles > 0 && emitGpu.resource && directEmitPickPSO && !scene.emitSurfaceLights;
        c.emitInfo[3] = (emitOn ? 1u : 0u) |                 // EMIT_ON
                        (scene.emitLighting ? 2u : 0u);      // EMIT_LIGHTING
        emitPickRun = emitOn && scene.emitLighting;
        c.emitLight[0] = scene.emitTriangles > 0 ? LevelSettings::EmissiveScale() : 0.0f;
        c.fogSourceInfo[0] = scene.fogSources;
        c.fogSourceInfo[1] = scene.fogSourceTriangles;
        c.fogSourceInfo[2] = scene.fogSources > 0 && fogMediaClearPSO && fogMediaCoarse ? 1u : 0u;   // InjectCS reads the coarse cells
        // The material pick's pixel: PathTracingDev.PickAt ("x y", fractions of the screen), the F9 editor's click, or
        // the middle
        c.pickInfo[0] = 0xFFFFFFFFu;
        if (float px = 0.0f, py = 0.0f; PickAtPoint(px, py) || EmitEditor::PickPoint(px, py))
            c.pickInfo[0] = std::min<uint32_t>(static_cast<uint32_t>(px * static_cast<float>(renderWidth)), renderWidth - 1) |
                (std::min<uint32_t>(static_cast<uint32_t>(py * static_cast<float>(renderHeight)), renderHeight - 1) << 16);

        const uint64_t offset = Slot() * ConstantsStride;
        memcpy(constants.mapped + offset, &c, sizeof(c));
        return constants.Va() + offset;
    }

    // The reconstructor's frame: the camera, its motion since the last frame, and this frame's settings (RenderReconstruct
    // sends it)
    void SetPendingReconstruct(const Frame& frame, const Settings& settings, bool reset, float jx, float jy, bool fogBaked,
        bool linearLight)
    {
        const Float4x4 viewToWorld = Inverse(frame.camera.worldToView);
        const Float3 camPos{ viewToWorld.m[3][0], viewToWorld.m[3][1], viewToWorld.m[3][2] };

        // Compute real frame time delta
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const float frameMs = qpcFreq.QuadPart > 0
            ? std::clamp(static_cast<float>(now.QuadPart - qpcPrev.QuadPart) * 1000.0f / static_cast<float>(qpcFreq.QuadPart), 1.0f, 100.0f)
            : 16.67f;
        qpcPrev = now;

        // Extract camera near, far, FOV, and world basis from projection & viewToWorld
        const auto& p = frame.camera.viewToClip.m;
        const float p11 = std::fabs(p[1][1]) > 1e-4f ? std::fabs(p[1][1]) : 1.0f;
        const float fovY = 2.0f * std::atan(1.0f / p11);
        float camNear = 1.0f;
        float camFar = 50000.0f;
        if (std::fabs(p[2][2]) > 1e-5f && std::fabs(p[3][2]) > 1e-5f)
        {
            camNear = std::clamp(-p[3][2] / p[2][2], 0.1f, 100.0f);
            const float denom = std::max(std::fabs(p[2][2] - 1.0f), 1e-5f);
            camFar = std::clamp(camNear * p[2][2] / denom, camNear + 100.0f, 100000.0f);
        }

        pendingReconstruct = {};
        pendingReconstruct.frameIndex = static_cast<uint32_t>(frame.index);
        pendingReconstruct.resetHistory = reset;
        pendingReconstruct.debugView = settings.debugView;
        pendingReconstruct.fogBaked = fogBaked;
        pendingReconstruct.linearLight = linearLight;
        pendingReconstruct.worldToView = frame.camera.worldToView;
        pendingReconstruct.viewToClip = frame.camera.viewToClip;
        pendingReconstruct.prevWorldToView = historyValid ? prevWorldToView : frame.camera.worldToView;
        pendingReconstruct.prevViewToClip = historyValid ? prevViewToClip : frame.camera.viewToClip;
        pendingReconstruct.cameraPos = camPos;
        pendingReconstruct.cameraPosDelta = historyValid
            ? Float3{ prevCameraPos.x - camPos.x, prevCameraPos.y - camPos.y, prevCameraPos.z - camPos.z }
            : Float3{ 0, 0, 0 };
        pendingReconstruct.cameraRight = Normalize3({ viewToWorld.m[0][0], viewToWorld.m[0][1], viewToWorld.m[0][2] }, { 1, 0, 0 });
        pendingReconstruct.cameraUp    = Normalize3({ viewToWorld.m[1][0], viewToWorld.m[1][1], viewToWorld.m[1][2] }, { 0, 0, 1 });
        pendingReconstruct.cameraFwd   = Normalize3({ viewToWorld.m[2][0], viewToWorld.m[2][1], viewToWorld.m[2][2] }, { 0, 1, 0 });
        pendingReconstruct.cameraNear = camNear;
        pendingReconstruct.cameraFar = camFar;
        pendingReconstruct.cameraFovY = fovY;
        pendingReconstruct.frameTimeMs = frameMs;
        pendingReconstruct.exposure = settings.exposure;
        pendingReconstruct.jitterX = jx;
        pendingReconstruct.jitterY = jy;
        pendingReconstruct.sharpness = settings.sharpness;

        pendingWorldToView = frame.camera.worldToView;
        pendingViewToClip = frame.camera.viewToClip;
        pendingCameraPos = camPos;
        pendingValid = frame.camera.valid;
    }

    // Row vectors: a then b
    Float4x4 Mul(const Float4x4& a, const Float4x4& b)
    {
        Float4x4 r{};
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
            {
                float v = 0.0f;
                for (int k = 0; k < 4; ++k)
                    v += a.m[i][k] * b.m[k][j];
                r.m[i][j] = v;
            }
        return r;
    }

    // The game's depth as a shader reads it: the format of its view, and the typeless one a copy takes where the depth's own
    // format is typed (no view of it); UNKNOWN: not a depth this pass reads
    DXGI_FORMAT DepthReadFormat(DXGI_FORMAT format, DXGI_FORMAT& copyFormat)
    {
        copyFormat = DXGI_FORMAT_UNKNOWN;
        switch (format)
        {
        case DXGI_FORMAT_D24_UNORM_S8_UINT:    copyFormat = DXGI_FORMAT_R24G8_TYPELESS; [[fallthrough]];
        case DXGI_FORMAT_R24G8_TYPELESS:       return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
        case DXGI_FORMAT_D32_FLOAT:            copyFormat = DXGI_FORMAT_R32_TYPELESS; [[fallthrough]];
        case DXGI_FORMAT_R32_TYPELESS:         return DXGI_FORMAT_R32_FLOAT;
        case DXGI_FORMAT_D32_FLOAT_S8X24_UINT: copyFormat = DXGI_FORMAT_R32G8X24_TYPELESS; [[fallthrough]];
        case DXGI_FORMAT_R32G8X24_TYPELESS:    return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        case DXGI_FORMAT_D16_UNORM:            copyFormat = DXGI_FORMAT_R16_TYPELESS; [[fallthrough]];
        case DXGI_FORMAT_R16_TYPELESS:         return DXGI_FORMAT_R16_UNORM;
        default:                               return DXGI_FORMAT_UNKNOWN;
        }
    }

    // The custom pipelines are made one a frame: the driver compiles each inside the 32-bit game, which stalls the frame and
    // takes address space while it does, and 14 in one frame stalled the load for 24 s
    std::vector<PtCustomShaderBlob> customBlobs;
    uint64_t customBlobsSet = 0;
    size_t customBlobNext = 0;
    std::vector<std::pair<ID3D12PipelineState**, ID3D12PipelineState*>> customReplacements;

    void DropCustomReplacements()
    {
        for (const auto& [unused, created] : customReplacements)
        {
            (void)unused;
            created->Release();
        }
        customReplacements.clear();
    }

    void ApplyCustomMaterialPipelines()
    {
        uint64_t freshSet = 0;
        if (auto fresh = PtMaterialRuntimeTake(freshSet); !fresh.empty())
        {
            DropCustomReplacements();
            customBlobs.clear();
            customBlobNext = 0;
            if (freshSet == PtMaterialRuntimeLiveSet())
                return;
            customBlobs = std::move(fresh);
            customBlobsSet = freshSet;
            LogAddressSpace("before the custom material pipelines");
        }
        if (customBlobNext >= customBlobs.size())
            return;
        auto& replacements = customReplacements;
        const auto target = [](const std::string& name) -> ID3D12PipelineState**
        {
            if (name == "PtPrimaryCS") return &primaryPSO;
            if (name == "PtPrimaryNoBoxCS") return &primaryNoBoxPSO;
            if (name == "PtDirectCS") return &directPSO;
            if (name == "PtDirectEmitPickCS") return &directEmitPickPSO;
            if (name == "PtDirectEmitSurfaceCS") return &directEmitSurfacePSO;
            if (name == "PtDirectEmitCS") return &directEmitPSO;
            if (name == "PtEmitTrianglesCS") return &emitPSO[0];
            if (name == "PtEmitSummaryCS") return &emitPSO[5];
            if (name == "PtDirectCausticCS") return &directCausticPSO;
            if (name == "PtDirectNoBoxCS") return &directNoBoxPSO;
            if (name == "PtDirectCausticNoBoxCS") return &directCausticNoBoxPSO;
            if (name == "PtIndirectDiffuseCS") return &indirectDiffPSO;
            if (name == "PtIndirectSpecularCS") return &indirectSpecPSO;
            if (name == "PtReflectionTraceCS") return &reflectionTracePSO;
            return nullptr;
        };
        const PtCustomShaderBlob& blob = customBlobs[customBlobNext++];
        if (ID3D12PipelineState** slot = target(blob.name))
        {
            D3D12_COMPUTE_PIPELINE_STATE_DESC desc{};
            desc.pRootSignature = blob.name == "PtEmitTrianglesCS" || blob.name == "PtEmitSummaryCS" ? emitRS : ptRS;
            desc.CS = { blob.bytes.data(), blob.bytes.size() };
            ID3D12PipelineState* pipeline = nullptr;
            const auto started = std::chrono::steady_clock::now();
            const HRESULT result = Dev()->CreateComputePipelineState(&desc, __uuidof(ID3D12PipelineState),
                reinterpret_cast<void**>(&pipeline));
            const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - started).count();
            if (FAILED(result))
            {
                spdlog::warn("PathTracing: custom material shader {} ({} of {}) PSO creation failed ({:08x}) after {} ms; "
                    "built-in shaders stay active", blob.name, customBlobNext, customBlobs.size(),
                    static_cast<uint32_t>(result), ms);
                DropCustomReplacements();
                customBlobs.clear();
                customBlobNext = 0;
                LogAddressSpace("after the failed custom material pipeline");
                if (result == E_OUTOFMEMORY)
                    PtMaterialRuntimeRemember(customBlobsSet);
                return;
            }
            spdlog::info("PathTracing: custom material pipeline {} ({} of {}) made in {} ms", blob.name, customBlobNext,
                customBlobs.size(), ms);
            replacements.emplace_back(slot, pipeline);
        }
        if (customBlobNext < customBlobs.size())
            return;
        customBlobs.clear();
        customBlobNext = 0;
        if (replacements.size() == CustomPassCount)
            PtMaterialRuntimeLive(customBlobsSet);
        for (const auto& [slot, pipeline] : replacements)
        {
            ID3D12PipelineState* previous = *slot;
            *slot = pipeline;
            DeferRelease(previous);
        }
        if (!replacements.empty())
        {
            spdlog::info("PathTracing: swapped {} custom material pipeline states between frames", replacements.size());
            LogAddressSpace("with the custom material pipelines");
        }
        replacements.clear();   // they are the live pipelines now
    }
}

bool pt::bk::OceanVesselHull(float bow[2], float stern[2], float& halfBeam)
{
    const OceanCoastBuild& b = oceanCoast;
    if (b.phase != 4 || !b.vessel || b.map != LevelSettings::Map())
        return false;
    bow[0] = b.bow[0];
    bow[1] = b.bow[1];
    stern[0] = b.stern[0];
    stern[1] = b.stern[1];
    halfBeam = b.halfBeam;
    return true;
}

bool pt::bk::OceanCoastMade(float corner[2], float& texel)
{
    const OceanCoastBuild& b = oceanCoast;
    if (b.phase != 4 || b.map != LevelSettings::Map() || !oceanTextures[0])
        return false;
    corner[0] = b.corner[0];
    corner[1] = b.corner[1];
    texel = b.texel;
    return true;
}

bool pt::bk::OceanPreparing(float& progress, std::string& status)
{
    if (!Ocean::On() || !oceanRS || !oceanColumnPSO || oceanCoastFailed)
        return false;
    const OceanCoastBuild& b = oceanCoast;
    if (b.map == LevelSettings::Map() && b.generation == LevelSettings::Generation() && b.phase == 4)
        return false;
    const bool current = b.map == LevelSettings::Map() && b.generation == LevelSettings::Generation();
    const int phase = current ? b.phase : -1;
    const float rows = static_cast<float>(b.row) / OceanCoastSize;
    switch (phase)
    {
    case -1: progress = 0.0f;                status = "Mapping the coast: waiting for the level"; break;
    case 0:  progress = 0.1f + 0.4f * rows;  status = "Mapping the coast"; break;
    case 1:  progress = 0.5f;                status = "Mapping the coast: the open sea"; break;
    default: progress = 0.55f + 0.45f * (phase == 2 ? rows : 1.0f); status = "Mapping the coast: shelter"; break;
    }
    return true;
}

bool pt::bk::RenderInit()
{
    QueryPerformanceFrequency(&qpcFreq);
    QueryPerformanceCounter(&qpcPrev);
    skyEpoch = qpcPrev;

    gatherRS = RootSignature(PtGatherCS, "gather root signature");
    ptRS = RootSignature(PtPrimaryCS, "path trace root signature");
    compositeRS = RootSignature(PtCompositeVS, "composite root signature");
    fogRS = RootSignature(PtFogInjectCS, "fog root signature");
    displaceRS = RootSignature(PtDisplaceClearCS, "displace root signature");
    waterRS = RootSignature(PtWaterPlaneCS, "water root signature");
    OceanInit();
    // The ocean's coast map: without it the ocean has no coast (logged), the rest runs
    oceanRS = RootSignature(PtOceanColumnCS, "ocean root signature");
    if (oceanRS)
    {
        oceanColumnPSO = ComputePipeline(oceanRS, PtOceanColumnCS, "ocean columns pipeline");
        oceanSealPSO = ComputePipeline(oceanRS, PtOceanSealCS, "ocean seal pipeline");
        oceanShelterPSO = ComputePipeline(oceanRS, PtOceanShelterCS, "ocean shelter pipeline");
        oceanJumpPSO = ComputePipeline(oceanRS, PtOceanJumpCS, "ocean jump flood pipeline");
        oceanShorePSO = ComputePipeline(oceanRS, PtOceanShoreCS, "ocean shore pipeline");
        if (!oceanColumnPSO || !oceanSealPSO || !oceanShelterPSO || !oceanJumpPSO || !oceanShorePSO)
            oceanColumnPSO = nullptr;
    }
    if (!gatherRS || !ptRS || !compositeRS || !fogRS || !displaceRS || !waterRS)
        return false;
    waterPlanePSO = ComputePipeline(waterRS, PtWaterPlaneCS, "water plane pipeline");
    waterMaskPSO = ComputePipeline(waterRS, PtWaterMaskCS, "water mask pipeline");
    waterSimPSO = ComputePipeline(waterRS, PtWaterSimCS, "water ripples pipeline");
    waterSurfacePSO = ComputePipeline(waterRS, PtWaterSurfaceCS, "water surface pipeline");
    waterFlowPSO = ComputePipeline(waterRS, PtWaterFlowCS, "water flow pipeline");
    if (!waterPlanePSO || !waterMaskPSO || !waterSimPSO || !waterSurfacePSO || !waterFlowPSO)
        return false;
    displacePSO[0] = ComputePipeline(displaceRS, PtDisplaceClearCS, "displace clear pipeline");
    displacePSO[1] = ComputePipeline(displaceRS, PtDisplaceInsertCS, "displace edge insert pipeline");
    displacePSO[2] = ComputePipeline(displaceRS, PtDisplaceClassifyCS, "displace edge classify pipeline");
    displacePSO[3] = ComputePipeline(displaceRS, PtDisplaceCornersCS, "displace corners pipeline");
    displacePSO[4] = ComputePipeline(displaceRS, PtDisplaceScaleCS, "displace scale pipeline");
    displacePSO[5] = ComputePipeline(displaceRS, PtDisplaceBoundsCS, "displace bounds pipeline");
    displacePSO[6] = ComputePipeline(displaceRS, PtDisplaceLinkCS, "displace link pipeline");
    displacePSO[7] = ComputePipeline(displaceRS, PtDisplaceLinkClearCS, "displace link clear pipeline");
    for (auto* pso : displacePSO)
        if (!pso)
            return false;
    vgRS = RootSignature(PtVgVerticesCS, "virtual geometry root signature");
    vgVerticesPSO = vgRS ? ComputePipeline(vgRS, PtVgVerticesCS, "virtual geometry vertices pipeline") : nullptr;
    vgTrianglesPSO = vgRS ? ComputePipeline(vgRS, PtVgTrianglesCS, "virtual geometry triangles pipeline") : nullptr;
    if (!vgVerticesPSO || !vgTrianglesPSO)
        return false;

    // Not needed to trace: without it, PathTracingDev.RasterThroughSidecar has nothing to run and the game keeps its image
    rasterInputRS = RootSignature(PtRasterInputCS, "raster input root signature");
    rasterInputPSO = rasterInputRS ? ComputePipeline(rasterInputRS, PtRasterInputCS, "raster input pipeline") : nullptr;

    gatherPSO = ComputePipeline(gatherRS, PtGatherCS, "gather pipeline");
    // The passes a custom material set replaces: from the last set when there is one (PassPipeline)
    uint64_t startupSet = 0;
    startupBlobs = PtMaterialRuntimeStartupSet(startupSet);
    startupMade = 0;
    primaryPSO = PassPipeline(ptRS, PtPrimaryCS, "PtPrimaryCS", "primary ray pipeline");
    directPSO = PassPipeline(ptRS, PtDirectCS, "PtDirectCS", "direct lighting pipeline");
    directCausticPSO = PassPipeline(ptRS, PtDirectCausticCS, "PtDirectCausticCS", "water caustics pipeline");
    directEmitPickPSO = PassPipeline(ptRS, PtDirectEmitPickCS, "PtDirectEmitPickCS", "emissive lighting pick pipeline");
    directEmitPSO = PassPipeline(ptRS, PtDirectEmitCS, "PtDirectEmitCS", "emissive lighting direct pipeline");
    directEmitSurfacePSO = PassPipeline(ptRS, PtDirectEmitSurfaceCS, "PtDirectEmitSurfaceCS", "emissive lighting surface lights pipeline");
    primaryNoBoxPSO = PassPipeline(ptRS, PtPrimaryNoBoxCS, "PtPrimaryNoBoxCS", "primary ray pipeline without box relief");
    directNoBoxPSO = PassPipeline(ptRS, PtDirectNoBoxCS, "PtDirectNoBoxCS", "direct lighting pipeline without box relief");
    directCausticNoBoxPSO = PassPipeline(ptRS, PtDirectCausticNoBoxCS, "PtDirectCausticNoBoxCS", "water caustics pipeline without box relief");
    indirectDiffPSO = PassPipeline(ptRS, PtIndirectDiffuseCS, "PtIndirectDiffuseCS", "indirect diffuse GI pipeline");
    indirectSpecPSO = PassPipeline(ptRS, PtIndirectSpecularCS, "PtIndirectSpecularCS", "indirect specular reflection pipeline");
    reflectionTracePSO = PassPipeline(ptRS, PtReflectionTraceCS, "PtReflectionTraceCS", "reflection buffer trace pipeline");
    reflectionResolvePSO = ComputePipeline(ptRS, PtReflectionResolveCS, "reflection buffer resolve pipeline");
    fogPSO = ComputePipeline(fogRS, PtFogInjectCS, "fog inject pipeline");
    fogIntegratePSO = ComputePipeline(fogRS, PtFogIntegrateCS, "fog integrate pipeline");
    fogScreenPSO = ComputePipeline(fogRS, PtFogScreenCS, "fog screen pipeline");
    fogMediaPSO = ComputePipeline(fogRS, PtFogMediaCS, "fog sources pipeline");
    fogMediaClearPSO = ComputePipeline(fogRS, PtFogMediaClearCS, "fog sources' coarse cells pipeline");
    skyGameMapPSO = ComputePipeline(fogRS, PtSkyGameMapCS, "game sky map pipeline");
    skyStatsPSO = ComputePipeline(fogRS, PtSkyStatsCS, "sky stats pipeline");
    skyMapPSO = ComputePipeline(fogRS, PtSkyMapCS, "sky map pipeline");
    skyViewPSO = ComputePipeline(fogRS, PtSkyViewCS, "sky view pipeline");
    stormSkyMapPSO = ComputePipeline(fogRS, PtStormSkyMapCS, "storm sky map pipeline");
    stormSkyViewPSO = ComputePipeline(fogRS, PtStormSkyViewCS, "storm sky view pipeline");
    stormFlashPSO = ComputePipeline(ptRS, PtStormFlashCS, "storm flash lighting pipeline");
    if (!gatherPSO || !primaryPSO || !directPSO || !directEmitSurfacePSO || !directCausticPSO || !indirectDiffPSO || !indirectSpecPSO || !fogPSO || !fogIntegratePSO || !fogScreenPSO || !skyGameMapPSO || !skyStatsPSO || !skyMapPSO ||
        !skyViewPSO || !stormSkyMapPSO || !stormSkyViewPSO || !stormFlashPSO)
        return false;
    emitRS = RootSignature(PtEmitTrianglesCS, "emitters root signature");
    if (!emitRS)
        return false;
    emitPSO[0] = PassPipeline(emitRS, PtEmitTrianglesCS, "PtEmitTrianglesCS", "emitter triangles pipeline");
    emitPSO[1] = ComputePipeline(emitRS, PtEmitScanCS, "emitter scan pipeline");
    emitPSO[2] = ComputePipeline(emitRS, PtEmitWriteCS, "emitter write pipeline");
    emitPSO[3] = ComputePipeline(emitRS, PtEmitClustersCS, "emitter clusters pipeline");
    emitPSO[4] = ComputePipeline(emitRS, PtEmitGridCS, "emitter grid pipeline");
    emitPSO[5] = PassPipeline(emitRS, PtEmitSummaryCS, "PtEmitSummaryCS", "emitter summary pipeline");
    // All of the last set's passes made: its functions are live (a level with its materials needs no compile)
    if (!startupBlobs.empty())
        spdlog::info("PathTracing: {} of {} passes made from the last custom material set ({:016x})", startupMade,
            startupBlobs.size(), startupSet);
    PtMaterialRuntimeLive(startupMade == CustomPassCount && startupBlobs.size() == CustomPassCount ? startupSet : 0u);
    // Where the bindless textures' table starts on the GPU: a page fault's address against it says which slot was read
    // (pt_device.cpp ReportRemoval)
    spdlog::info("PathTracing: the bindless textures start at GPU address {:#x}", GpuHandle(TextureBase).ptr);
    startupBlobs.clear();
    startupBlobs.shrink_to_fit();
    for (auto* pso : emitPSO)
        if (!pso)
            return false;

    D3D12_DESCRIPTOR_HEAP_DESC rtv{};
    rtv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtv.NumDescriptors = 1;
    if (Fail(Dev()->CreateDescriptorHeap(&rtv, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&rtvHeap)), "RTV heap"))
        return false;
    D3D12_DESCRIPTOR_HEAP_DESC dsv = rtv;
    dsv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    if (Fail(Dev()->CreateDescriptorHeap(&dsv, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&dsvHeap)), "DSV heap"))
        return false;

    if (!CreateBuffer(constants, ConstantsStride * FramesInFlight, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "constants"))
        return false;
    if (!CreateBuffer(zoneFog, ZoneFogStride * FramesInFlight, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_FLAG_NONE, "fog zones"))
        return false;
    std::memset(zoneFog.mapped, 0, ZoneFogStride * FramesInFlight);
    WriteNullRasterViews();
    // The picker's result (16 bytes), then the physical sky's measure of the game's sky, its map and the game's sky's
    // (pt_sky.hlsli SKY_STATS, SKY_MAP: 128 x 64 float4, SKY_GAME: 32 x 16 float4)
    // (pt_sky.hlsli SKY_STATS, SKY_MAP: 128 x 64 float4, SKY_GAME: 32 x 16 float4), then the sections the camera saw
    // (VgSeenOffset)
    if (!CreateBuffer(pickGpu, ZoneOutsideOffset + ZoneOutsideWords * 4, D3D12_HEAP_TYPE_DEFAULT,
            D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, "material pick UAV", D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
        return false;
    for (uint32_t i = 0; i < FramesInFlight; ++i)
    {
        if (!CreateBuffer(pickReadback[i], PickReadBytes, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, "material pick readback"))
            return false;
        pickValid[i] = false;
        vgSeenValid[i] = false;
        if (VirtualGeometryEnabled() && !CreateBuffer(vgSeenReadback[i], VgSeenWords * 4, D3D12_HEAP_TYPE_READBACK,
                D3D12_RESOURCE_FLAG_NONE, "virtual geometry seen readback"))
            return false;
        lightProbeValid[i] = false;
        emitReadbackValid[i] = false;
        emitReadbackMeshes[i] = 0;
        if (!CreateBuffer(emitReadback[i], EmitHeaderBytes + uint64_t(MaxEmitMeshes) * EmitSummaryMeshBytes, D3D12_HEAP_TYPE_READBACK,
                D3D12_RESOURCE_FLAG_NONE, "emitters readback"))
            return false;
        if (pt::LightLevel::Enabled() && !CreateBuffer(lightProbeReadback[i], pt::LightLevel::ReadbackSize, D3D12_HEAP_TYPE_READBACK,
                D3D12_RESOURCE_FLAG_NONE, "light level readback"))
            return false;
    }

    // Launch the 64-bit reconstructor helper now so FSR/DLSS libraries are warm before the first frame
    if (!ReconstructInit())
        return false;

    return true;
}

bool pt::bk::RenderTrace(List* list, const Frame& frame, const SceneBindings& scene, const Settings& settings, const Rect& rect,
    bool historyReset, const RasterSurface& raster)
{
    ApplyCustomMaterialPipelines();
    if (!EnsureTargets(rect.width, rect.height, settings))
        return false;

    const Float4x4 viewToWorld = Inverse(frame.camera.worldToView);
    const Float3 camPos{ viewToWorld.m[3][0], viewToWorld.m[3][1], viewToWorld.m[3][2] };

    const bool reset = historyReset || settings.denoise != lastDenoise || settings.debugView != lastDebugView ||
        frame.camera.vision != lastVision || !frame.camera.valid || !historyValid;
    if (reset)
    {
        historyValid = false;
        jitterIndex = 0;
    }
    lastDenoise = settings.denoise;
    lastDebugView = settings.debugView;
    lastVision = frame.camera.vision;

    // Halton(2, 3) subpixel jitter phase count per AMD FSR recommendation: ceil(8 * scale^2)
    float jx = 0.0f, jy = 0.0f;
    const bool applyJitter = (settings.debugView == Debug_Final || settings.debugView == Debug_Split);
    if (applyJitter)
    {
        const float scale = static_cast<float>(displayWidth) / std::max(1.0f, static_cast<float>(renderWidth));
        const uint32_t phaseCount = std::max(16u, static_cast<uint32_t>(std::ceil(8.0f * scale * scale)));
        const uint32_t idx = (jitterIndex++ % phaseCount) + 1u;
        jx = Halton(idx, 2) - 0.5f;
        jy = Halton(idx, 3) - 0.5f;
    }

    uint32_t rasterFlags = 0;
    if (BindRasterView(raster.albedo, S_RasterAlbedo))
    {
        rasterFlags |= FlagRasterAlbedo | (BindRasterView(raster.reflection, S_RasterReflection) ? FlagRasterReflection : 0u);
        if (BindRasterView(raster.normal, S_RasterNormal) && BindRasterView(raster.specular, S_RasterSpecular) &&
            BindRasterView(raster.vertexNormal, S_RasterVertexNormal) && BindRasterView(raster.rainNormal, S_RasterRainNormal) &&
            BindRasterView(raster.reflectionNormal, S_RasterReflectionNormal))
            rasterFlags |= FlagRasterSurface;
        if (BindRasterView(raster.ambient, S_RasterAmbient) && BindRasterView(raster.gameSpecular, S_RasterGameSpecular))
            rasterFlags |= FlagRasterAmbient;
        // The game's per-object light lists, only when asked for (PathTracing.PlacedLightsFromGameLists): the tracer decides which
        // lights reach a surface. None in the emissive lighting: it has no placed lights.
        if (!scene.emitLighting && GameLightLists() && BindRasterView(raster.receiver, S_RasterReceiver) &&
            BindRasterView(raster.omniFalloff, S_RasterOmniFalloff))
            rasterFlags |= FlagRasterReceiver;
    }
    if (bPtParity != 0)
        rasterFlags |= FlagParity;
    // Night vision amplifies what little light there is; without the ambient it has nothing to amplify. The emissive
    // lighting leaves the game's ambient out in every view: the bounces are its light.
    if (scene.emitLighting || (MaterialOverrides::AmbientOff() && frame.camera.vision != VisionMode::Night))
        rasterFlags |= FlagNoAmbient;
    const D3D12_GPU_VIRTUAL_ADDRESS cb = WriteConstants(frame, scene, settings, viewToWorld, { jx, jy }, rasterFlags);

    // Transition shared G-buffer & noisy signal textures (0..11) from COMMON -> UNORDERED_ACCESS
    TransitionShared(list, 0, S_OutputHdr, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    TransitionShared(list, S_FogScreen, S_FogScreen + 1, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    const uint32_t gx = (renderWidth + 7) / 8;
    const uint32_t gy = (renderHeight + 7) / 8;

    // Read back previous completed slot's center-pixel pick result (zero GPU stall) when F8 picker is active
    const uint32_t curSlot = Slot();
    if ((MaterialOverrides::PickerActive() || PickAtLogging()) && pickValid[curSlot] && pickReadback[curSlot].resource)
    {
        void* mapped = nullptr;
        D3D12_RANGE range{ 0, PickReadBytes };
        if (SUCCEEDED(pickReadback[curSlot].resource->Map(0, &range, &mapped)) && mapped)
        {
            uint32_t words[PickReadBytes / 4]{};
            std::memcpy(words, mapped, sizeof(words));
            D3D12_RANGE empty{ 0, 0 };
            pickReadback[curSlot].resource->Unmap(0, &empty);
            PickedSurface surf{};
            if (PickAtLogging())
            {
                float hit[4];
                std::memcpy(hit, &words[12], sizeof(hit));
                SceneLogPick(words[0], hit);
                LogPickBehindGlass(words);
            }
            if (words[0] != 0xFFFFFFFFu && SceneDescribeInstance(words[0], surf))
            {
                std::memcpy(&surf.liveRoughness, &words[1], sizeof(float));
                std::memcpy(&surf.liveMetallic, &words[2], sizeof(float));
                std::memcpy(&surf.liveEnvRefl, &words[3], sizeof(float));
                surf.livePbrFlags = words[4];
                surf.liveBaseColour = words[5];
                std::memcpy(&surf.liveSpecMask, &words[6], sizeof(float));
                std::memcpy(&surf.liveSpecExponent, &words[7], sizeof(float));
                std::memcpy(surf.at, &words[12], sizeof(surf.at));
                surf.met = words[15] != 0u;
                MaterialOverrides::UpdatePicked(surf);
            }
            else
            {
                MaterialOverrides::UpdatePicked({});
            }
        }
    }

    // The sections the camera saw a ring of frames ago, to the virtual geometry's level of detail
    if (vgSeenValid[curSlot] && vgSeenReadback[curSlot].resource)
    {
        void* mapped = nullptr;
        D3D12_RANGE range{ 0, VgSeenWords * 4 };
        if (SUCCEEDED(vgSeenReadback[curSlot].resource->Map(0, &range, &mapped)) && mapped)
        {
            VgSeen(static_cast<const uint32_t*>(mapped), vgSeenFrame[curSlot]);
            D3D12_RANGE empty{ 0, 0 };
            vgSeenReadback[curSlot].resource->Unmap(0, &empty);
        }
        vgSeenValid[curSlot] = false;
    }

    // The box Sam covered a ring of frames ago, to the player's light level
    if (lightProbeValid[curSlot] && lightProbeReadback[curSlot].resource)
    {
        void* mapped = nullptr;
        D3D12_RANGE range{ 0, size_t(pt::LightLevel::ReadbackSize) };
        if (SUCCEEDED(lightProbeReadback[curSlot].resource->Map(0, &range, &mapped)) && mapped)
        {
            pt::LightLevel::Measured(lightProbe[curSlot], static_cast<const uint8_t*>(mapped));
            D3D12_RANGE empty{ 0, 0 };
            lightProbeReadback[curSlot].resource->Unmap(0, &empty);
        }
        lightProbeValid[curSlot] = false;
    }

    // The emissive lighting's lights (pt_emitters.hlsl), built for this frame, before every pass that is lit by them. Their
    // buffer is made at the first frame with any (13 MB); their header of a ring of frames ago goes to the log.
    if (emitReadbackValid[curSlot] && emitReadback[curSlot].resource)
    {
        void* mapped = nullptr;
        const uint32_t summaryMeshes = emitReadbackMeshes[curSlot];
        D3D12_RANGE range{ 0, EmitHeaderBytes + size_t(summaryMeshes) * EmitSummaryMeshBytes };
        if (SUCCEEDED(emitReadback[curSlot].resource->Map(0, &range, &mapped)) && mapped)
        {
            uint32_t h[7]{};
            std::memcpy(h, mapped, sizeof(h));
            // The glowing meshes' parts, to the scene's surface lights
            if (summaryMeshes > 0)
                SceneEmitSummary(curSlot, emitReadbackFrame[curSlot],
                    reinterpret_cast<const EmitBin*>(static_cast<const uint8_t*>(mapped) + EmitHeaderBytes), summaryMeshes);
            D3D12_RANGE empty{ 0, 0 };
            emitReadback[curSlot].resource->Unmap(0, &empty);
            float power = 0.0f;
            std::memcpy(&power, &h[3], sizeof(power));
            const bool changed = h[0] != emitGpuLogged.emitters || h[4] != emitGpuLogged.clusters || h[2] != emitGpuLogged.left ||
                h[6] != emitGpuLogged.run;
            const auto now = std::chrono::steady_clock::now();
            if (!emitGpuLogged.any || (changed && now - emitGpuLogged.when >= std::chrono::seconds(5)))
            {
                if (summaryMeshes > 0)
                    spdlog::info("PathTracing: emissive lighting: {} emitters from {} triangles that glow, of {} meshes{}", h[0], h[1],
                        summaryMeshes, h[2] ? fmt::format(" ({} emitters left out past {})", h[2], MaxEmitters) : std::string());
                else
                    spdlog::info("PathTracing: emissive lighting: {} emitters from {} triangles that glow, in {} clusters of {} at most "
                        "({} send light), light {:.4g} x{}{}", h[0], h[1], h[4], h[6], h[5], power, LevelSettings::EmissiveScale(),
                        h[2] ? fmt::format(" ({} emitters left out past {})", h[2], MaxEmitters) : std::string());
                emitGpuLogged = { h[0], h[4], h[2], h[6], now, true };
            }
        }
        emitReadbackValid[curSlot] = false;
    }
    if (scene.emitTriangles > 0 && !emitGpu.resource)
    {
        if (CreateBuffer(emitGpu, EmitBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS, "emitters",
                D3D12_RESOURCE_STATE_UNORDERED_ACCESS))
            spdlog::info("PathTracing: emissive lighting: emitters' buffer {:.1f} MB", EmitBytes / 1048576.0);
    }
    if (scene.emitTriangles > 0 && emitGpu.resource)
    {
        list->SetComputeRootSignature(emitRS);
        list->SetComputeRootConstantBufferView(0, cb);
        list->SetComputeRootShaderResourceView(1, scene.tlas);
        list->SetComputeRootShaderResourceView(2, scene.vertices);
        list->SetComputeRootShaderResourceView(3, scene.indices);
        list->SetComputeRootShaderResourceView(4, scene.instances);
        list->SetComputeRootShaderResourceView(5, scene.lights);
        list->SetComputeRootShaderResourceView(6, scene.lightGrid);
        list->SetComputeRootDescriptorTable(7, GpuHandle(0));
        list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
        list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
        list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
        list->SetComputeRootShaderResourceView(11, scene.materials);
        list->SetComputeRootShaderResourceView(12, scene.emitTable);
        list->SetComputeRootUnorderedAccessView(13, emitGpu.Va());
        const uint32_t triangleGroups = (scene.emitTriangles + 63) / 64;
        list->SetPipelineState(emitPSO[0]);
        list->Dispatch(triangleGroups, 1, 1);
        UavBarrier(list);
        list->SetPipelineState(emitPSO[1]);
        list->Dispatch(1, 1, 1);
        UavBarrier(list);
        list->SetPipelineState(emitPSO[2]);
        list->Dispatch(triangleGroups, 1, 1);
        UavBarrier(list);
        if (scene.emitSurfaceLights)
        {
            // The glowing surfaces are lights of the light list: each mesh's emitters summed up in its parts, read back
            // with the header for the frames to come (SceneEmitSummary)
            list->SetPipelineState(emitPSO[5]);
            list->Dispatch(scene.emitMeshes, 1, 1);
            UavBarrier(list);
        }
        else
        {
            // Each pixel picks points on them (EMIT_ON): their clusters, and the grid of the clusters' chances
            list->SetPipelineState(emitPSO[3]);
            list->Dispatch(MaxEmitClusters, 1, 1);   // the clusters ScanCS made; the rest return at once
            UavBarrier(list);
            list->SetPipelineState(emitPSO[4]);
            list->Dispatch(EmitGridCells, 1, 1);
            UavBarrier(list);
        }
        if (emitReadback[curSlot].resource)
        {
            Transition(list, emitGpu, D3D12_RESOURCE_STATE_COPY_SOURCE);
            list->CopyBufferRegion(emitReadback[curSlot].resource, 0, emitGpu.resource, 0, EmitHeaderBytes);
            emitReadbackMeshes[curSlot] = scene.emitSurfaceLights ? scene.emitMeshes : 0;
            emitReadbackFrame[curSlot] = frame.index;
            if (emitReadbackMeshes[curSlot] > 0)
                list->CopyBufferRegion(emitReadback[curSlot].resource, EmitHeaderBytes, emitGpu.resource, EmitSummaryOffset,
                    uint64_t(emitReadbackMeshes[curSlot]) * EmitSummaryMeshBytes);
            Transition(list, emitGpu, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            emitReadbackValid[curSlot] = true;
        }
    }
    TimeStamp(list, Stamp_Emitters);

    // The passes with the fog's root signature: the tracer's, and the fog's own screens and the sky's view (S_Fog..S_SkyView)
    const auto bindFogSignature = [&]
    {
        list->SetComputeRootSignature(fogRS);
        list->SetComputeRootConstantBufferView(0, cb);
        list->SetComputeRootShaderResourceView(1, scene.tlas);
        list->SetComputeRootShaderResourceView(2, scene.vertices);
        list->SetComputeRootShaderResourceView(3, scene.indices);
        list->SetComputeRootShaderResourceView(4, scene.instances);
        list->SetComputeRootShaderResourceView(5, scene.lights);
        list->SetComputeRootShaderResourceView(6, scene.lightGrid);
        list->SetComputeRootDescriptorTable(7, GpuHandle(0));
        list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
        list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
        list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
        list->SetComputeRootShaderResourceView(11, scene.materials);
        list->SetComputeRootDescriptorTable(12, GpuHandle(S_Fog));
        list->SetComputeRootShaderResourceView(13, zoneFog.Va() + Slot() * ZoneFogStride);
        // The fog's sources' table (PlanFogSources); without any, a buffer that is there (MediaCS does not run)
        list->SetComputeRootShaderResourceView(14, scene.fogSourceTable ? scene.fogSourceTable : zoneFog.Va());
    };

    // Pass 0: the physical sky: the game's sky measured (its light, the moon's direction, its clouds), then the map of the
    // physical sky every ray that leaves the world reads (pt_sky.hlsl)
    if (skyMeasured)
    {
        bindFogSignature();
        list->SetPipelineState(skyGameMapPSO);
        list->Dispatch(32 / 8, 16 / 8, 1);
        UavBarrier(list);
        list->SetPipelineState(skyStatsPSO);
        list->Dispatch(1, 1, 1);
        UavBarrier(list);
    }
    if (skyActive)
    {
        list->SetPipelineState(stormSkyActive ? stormSkyMapPSO : skyMapPSO);
        list->Dispatch(128 / 8, 64 / 8, 1);
        UavBarrier(list);
    }

    // Pass 0b: the water's ripples (pt_water.hlsl): its plane, what stands in it, its steps, its surface for the tracing passes
    if (waterActive && waterSteps > 0)
    {
        list->SetComputeRootSignature(waterRS);
        list->SetComputeRootConstantBufferView(0, cb);
        list->SetComputeRootShaderResourceView(1, scene.tlas);
        list->SetComputeRootShaderResourceView(2, scene.vertices);
        list->SetComputeRootShaderResourceView(3, scene.indices);
        list->SetComputeRootShaderResourceView(4, scene.instances);
        list->SetComputeRootShaderResourceView(5, scene.lights);
        list->SetComputeRootShaderResourceView(6, scene.lightGrid);
        list->SetComputeRootDescriptorTable(7, GpuHandle(0));
        list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
        list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
        list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
        list->SetComputeRootShaderResourceView(11, scene.materials);
        list->SetComputeRootDescriptorTable(12, GpuHandle(S_WaterHeightA));
        const auto step = [&](uint32_t read, uint32_t first)
        {
            const uint32_t values[2]{ read, first };
            list->SetComputeRoot32BitConstants(13, 2, values, 0);
        };
        const uint32_t groups = WaterCells / 8;
        step(waterRead, 1);
        list->SetPipelineState(waterPlanePSO);
        list->Dispatch(1, 1, 1);
        UavBarrier(list);
        if (waterSurfaceState != D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
        {
            Transition(list, waterTextures[3], waterSurfaceState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            Transition(list, waterTextures[4], waterSurfaceState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            Transition(list, waterTextures[5], waterSurfaceState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            waterSurfaceState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        }
        list->SetPipelineState(waterMaskPSO);
        list->Dispatch(groups, groups, 1);
        UavBarrier(list);
        list->SetPipelineState(waterSimPSO);
        for (uint32_t i = 0; i < waterSteps; ++i)
        {
            step(waterRead, i == 0 ? 1u : 0u);
            list->Dispatch(groups, groups, 1);
            UavBarrier(list);
            waterRead ^= 1u;
        }
        // The water's flow over the frame (the window may have moved since the last: as a first step)
        step(waterRead, 1);
        list->SetPipelineState(waterFlowPSO);
        list->Dispatch(groups, groups, 1);
        step(waterRead, 0);
        list->SetPipelineState(waterSurfacePSO);
        list->Dispatch(groups, groups, 1);
        UavBarrier(list);
        Transition(list, waterTextures[3], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        Transition(list, waterTextures[4], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        Transition(list, waterTextures[5], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        waterSurfaceState = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        waterSurfaceValid = true;
    }
    OceanCoastStep(list, frame, scene, cb);
    TimeStamp(list, Stamp_Water);

    list->SetComputeRootSignature(ptRS);
    list->SetComputeRootConstantBufferView(0, cb);
    list->SetComputeRootShaderResourceView(1, scene.tlas);
    // The flat markers of relief (pt_primary.hlsl ReliefPassed): their own structure, or the scene's
    list->SetComputeRootShaderResourceView(11, scene.materials);
    list->SetComputeRootShaderResourceView(12, scene.markerTlas ? scene.markerTlas : scene.tlas);
    list->SetComputeRootShaderResourceView(2, scene.vertices);
    list->SetComputeRootShaderResourceView(3, scene.indices);
    list->SetComputeRootShaderResourceView(4, scene.instances);
    list->SetComputeRootShaderResourceView(5, scene.lights);
    list->SetComputeRootShaderResourceView(6, scene.lightGrid);
    list->SetComputeRootDescriptorTable(7, GpuHandle(0));
    list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
    list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
    list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
    // The emissive lighting's lights (pt_emitters.hlsli), or a stand-in no pass reads without them (EMIT_ON)
    list->SetComputeRootUnorderedAccessView(13, emitGpu.resource ? emitGpu.Va() : pickGpu.Va());

    // Pass 1: Primary G-buffer
    // Virtual geometry with no relief in its boxes: the variants without the boxes' search (fewer registers)
    const bool noBox = VirtualGeometryEnabled() && VirtualGeometryNoBoxPasses() && !scene.boxRelief &&
        primaryNoBoxPSO && directNoBoxPSO && directCausticNoBoxPSO;
    list->SetPipelineState(noBox ? primaryNoBoxPSO : primaryPSO);
    list->Dispatch(gx, gy, 1);
    UavBarrier(list);
    TimeStamp(list, Stamp_Primary);

    const bool pickCopy = (MaterialOverrides::PickerActive() || PickAtLogging()) && pickGpu.resource && pickReadback[curSlot].resource;
    const bool vgSeenCopy = pickGpu.resource && vgSeenReadback[curSlot].resource;
    if (pickCopy || vgSeenCopy)
    {
        Transition(list, pickGpu, D3D12_RESOURCE_STATE_COPY_SOURCE);
        if (pickCopy)
            list->CopyBufferRegion(pickReadback[curSlot].resource, 0, pickGpu.resource, 0, PickReadBytes);
        if (vgSeenCopy)
            list->CopyBufferRegion(vgSeenReadback[curSlot].resource, 0, pickGpu.resource, VgSeenOffset, VgSeenWords * 4);
        Transition(list, pickGpu, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    }
    pickValid[curSlot] = pickCopy;
    vgSeenValid[curSlot] = vgSeenCopy;
    vgSeenFrame[curSlot] = frame.index;

    // Pass 2: Direct lighting. The emissive lighting's points on the glowing surfaces first, in the direct pass's outputs
    if (emitPickRun)
    {
        list->SetPipelineState(directEmitPickPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }
    // The EMIT_LIGHTING bit is scene.emitLighting's (WriteConstants)
    // The emissive lighting's variants: one for its picked points, one for its surface lights (lit as the level's
    // lights are); directPSO is the placed lights' alone. Without boxes' relief one variant serves both (it has the
    // registers to read the mode at run time)
    list->SetPipelineState(noBox ? directNoBoxPSO
        : !scene.emitLighting ? directPSO
        : !scene.emitSurfaceLights && directEmitPSO ? directEmitPSO
        : directEmitSurfacePSO);
    list->Dispatch(gx, gy, 1);
    UavBarrier(list);
    TimeStamp(list, Stamp_Direct);
    // Own water's caustics on the strongest light, as a factor in the direct diffuse light's alpha (1 where the direct
    // pass left none to lay)
    if (Water::CausticsOn())
    {
        list->SetPipelineState(noBox ? directCausticNoBoxPSO : directCausticPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }
    TimeStamp(list, Stamp_Caustics);

    // Diagnostics, set in the environment: PT_DIAG_NOINDDIFF=1 / PT_DIAG_NOINDSPEC=1 skip the indirect diffuse / specular
    // pass (its buffer keeps what it held, zero from the start)
    static const bool noIndDiff = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG_NOINDDIFF", b, sizeof(b)) > 0 && b[0] == '1'; }();
    static const bool noIndSpec = [] { char b[4]{}; return GetEnvironmentVariableA("PT_DIAG_NOINDSPEC", b, sizeof(b)) > 0 && b[0] == '1'; }();

    // Pass 3a: Multi-bounce Indirect Diffuse GI
    if (!noIndDiff)
    {
        list->SetPipelineState(indirectDiffPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }
    TimeStamp(list, Stamp_IndirectDiffuse);

    // Pass 3b: Multi-bounce GGX VNDF Specular Reflections
    if (!noIndSpec)
    {
        list->SetPipelineState(indirectSpecPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }
    TimeStamp(list, Stamp_IndirectSpecular);

    // Pass 3c: the reflection buffer: the mirror rays the primary pass left, traced, then gathered over frames and laid
    // into the glass overlay (pt_reflection.hlsl)
    const bool reflection = bPtReflectionBuffer != 0 && reflectionTracePSO && reflectionResolvePSO;
    if (reflection)
    {
        list->SetPipelineState(reflectionTracePSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
        list->SetPipelineState(reflectionResolvePSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
        reflectionSecond = !reflectionSecond;
    }
    reflectionHistory = reflection;
    TimeStamp(list, Stamp_Reflection);

    // Pass 4: the volumetric fog: its cells lit, then summed front to back (pt_fog.hlsl)
    fogActive = fogActive && settings.debugView == Debug_Final;
    if (fogActive)
    {
        bindFogSignature();
        // The fog's sources first: their extinction into the cells, which InjectCS reads
        if (scene.fogSources > 0 && fogMediaPSO && fogMedia)
        {
            if (fogMediaClearPSO && fogMediaCoarse)
            {
                list->SetPipelineState(fogMediaClearPSO);
                list->Dispatch((fogCoarseCells[0] + 3) / 4, (fogCoarseCells[1] + 3) / 4, (fogCoarseCells[2] + 3) / 4);
                UavBarrier(list);
            }
            list->SetPipelineState(fogMediaPSO);
            list->Dispatch((std::min)(scene.fogSourceTriangles, 65535u), 1, 1);   // a group a triangle (MediaCS)
            UavBarrier(list);
        }
        list->SetPipelineState(fogPSO);
        list->Dispatch((fogCells[0] + 3) / 4, (fogCells[1] + 3) / 4, (fogCells[2] + 3) / 4);
        UavBarrier(list);
        list->SetPipelineState(fogIntegratePSO);
        list->Dispatch((fogCells[0] + 7) / 8, (fogCells[1] + 7) / 8, 1);
        UavBarrier(list);
        // Each render pixel's fog at its own depth: the reconstructor lays it over the image before upscaling
        list->SetPipelineState(fogScreenPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }
    fogRan = fogActive;
    // The physical sky where the camera sees it, in full (pt_sky.hlsl ViewCS): the composite lays it over the game's sky
    if (skyActive)
    {
        if (!fogActive)
            bindFogSignature();
        if (stormSkyActive)
        {
            list->SetPipelineState(stormSkyViewPSO);
            list->Dispatch((renderWidth / 4 + 8) / 8, (renderHeight / 4 + 8) / 8, 1);
        }
        else
        {
            list->SetPipelineState(skyViewPSO);
            list->Dispatch((renderWidth / 2 + 8) / 8, (renderHeight / 2 + 8) / 8, 1);
        }
        UavBarrier(list);
    }
    TimeStamp(list, Stamp_Fog);

    // The player's light level (pt_light_level.cpp): the box Sam covers, out of the diffuse lighting and the depth
    {
        pt::LightLevel::Probe probe;
        ID3D12Resource* sources[3] = { sharedScreen[S_NoisyDirectDiffuse], sharedScreen[S_NoisyIndirectDiffuse],
            sharedScreen[S_LinearDepth] };
        const bool copy = lightProbeReadback[curSlot].resource && sources[0] && sources[1] && sources[2] &&
            pt::LightLevel::PlanProbe(frame.camera, frame.index, renderWidth, renderHeight, probe);
        if (copy)
        {
            for (auto* s : sources)
                Transition(list, s, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
            const D3D12_BOX box{ probe.x, probe.y, 0, probe.x + probe.width, probe.y + probe.height, 1 };
            const DXGI_FORMAT formats[3] = { DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R32_FLOAT };
            const uint64_t offsets[3] = { pt::LightLevel::DirectOffset, pt::LightLevel::IndirectOffset, pt::LightLevel::DepthOffset };
            const uint32_t pitches[3] = { pt::LightLevel::LightPitch, pt::LightLevel::LightPitch, pt::LightLevel::DepthPitch };
            for (int i = 0; i < 3; ++i)
            {
                D3D12_TEXTURE_COPY_LOCATION dst{};
                dst.pResource = lightProbeReadback[curSlot].resource;
                dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                dst.PlacedFootprint.Offset = offsets[i];
                dst.PlacedFootprint.Footprint = { formats[i], probe.width, probe.height, 1, pitches[i] };
                D3D12_TEXTURE_COPY_LOCATION src{};
                src.pResource = sources[i];
                src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                src.SubresourceIndex = 0;
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
            }
            for (auto* s : sources)
                Transition(list, s, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        }
        lightProbeValid[curSlot] = copy;
        lightProbe[curSlot] = probe;
    }

    if (stormSkyActive && stormFlashPSO)
    {
        list->SetComputeRootSignature(ptRS);
        list->SetComputeRootConstantBufferView(0, cb);
        list->SetComputeRootShaderResourceView(1, scene.tlas);
        list->SetComputeRootShaderResourceView(2, scene.vertices);
        list->SetComputeRootShaderResourceView(3, scene.indices);
        list->SetComputeRootShaderResourceView(4, scene.instances);
        list->SetComputeRootShaderResourceView(5, scene.lights);
        list->SetComputeRootShaderResourceView(6, scene.lightGrid);
        list->SetComputeRootDescriptorTable(7, GpuHandle(0));
        list->SetComputeRootDescriptorTable(8, GpuHandle(TextureBase));
        list->SetComputeRootUnorderedAccessView(9, pickGpu.Va());
        list->SetComputeRootDescriptorTable(10, GpuHandle(S_RasterAlbedo));
        list->SetComputeRootShaderResourceView(11, scene.markerTlas ? scene.markerTlas : scene.tlas);
        list->SetComputeRootUnorderedAccessView(12, emitGpu.resource ? emitGpu.Va() : pickGpu.Va());
        list->SetPipelineState(stormFlashPSO);
        list->Dispatch(gx, gy, 1);
        UavBarrier(list);
    }

    // Transition shared inputs (all but S_OutputHdr) back to COMMON for zero-copy handoff to 64-bit reconstructor
    TransitionShared(list, 0, S_OutputHdr, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    TransitionShared(list, S_FogScreen, S_FogScreen + 1, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

    SetPendingReconstruct(frame, settings, reset, jx, jy, fogActive, scene.emitLighting);
    rasterInputFrame = false;
    return true;
}

bool pt::bk::RenderReconstruct(ID3D12CommandQueue* queue)
{
    if (!ReconstructDispatch(queue, pendingReconstruct))
        return false;

    prevWorldToView = pendingWorldToView;
    prevViewToClip = pendingViewToClip;
    prevCameraPos = pendingCameraPos;
    historyValid = pendingValid;
    return true;
}

bool pt::bk::RenderRasterInput(List* list, const Frame& frame, const Settings& settings, const Rect& rect, ID3D12Resource* color,
    ID3D12Resource* depth, const Float4& depthProjection, bool historyReset)
{
    static bool logged = false;
    auto fail = [](const char* why)
    {
        if (!std::exchange(logged, true))
            spdlog::error("PathTracing: the game's frame cannot go through the reconstructor: {}", why);
        return false;
    };
    if (!rasterInputPSO || !color || !depth)
        return fail("no input pipeline, scene colour or depth");
    if (!EnsureTargets(rect.width, rect.height, settings))
        return false;
    // The pass reads the target's pixel for each render pixel: the view must fill the target, at native resolution
    if (renderWidth != rect.width || renderHeight != rect.height || rect.x != 0 || rect.y != 0)
        return fail("it needs PathTracing.UpscalerQuality = native and a view that fills the target");

    const D3D12_RESOURCE_DESC dd = depth->GetDesc();
    DXGI_FORMAT copyFormat = DXGI_FORMAT_UNKNOWN;
    const DXGI_FORMAT depthView = DepthReadFormat(dd.Format, copyFormat);
    if (depthView == DXGI_FORMAT_UNKNOWN || dd.SampleDesc.Count > 1 || dd.Width < rect.width || dd.Height < rect.height)
        return fail("the game's depth is not a single-sample depth this pass reads");

    ID3D12Resource* depthRead = depth;
    constexpr auto depthReadState = D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    if (copyFormat != DXGI_FORMAT_UNKNOWN)
    {
        // Its own format has no shader view: a copy in the typeless format of the same family
        if (rasterDepthCopy)
        {
            const auto cd = rasterDepthCopy->GetDesc();
            if (cd.Width != dd.Width || cd.Height != dd.Height || cd.Format != copyFormat)
            {
                DeferRelease(rasterDepthCopy);
                rasterDepthCopy = nullptr;
            }
        }
        if (!rasterDepthCopy)
        {
            D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
            D3D12_RESOURCE_DESC desc = dd;
            desc.Format = copyFormat;
            desc.Flags = D3D12_RESOURCE_FLAG_NONE;
            desc.MipLevels = 1;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                    nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&rasterDepthCopy)), "raster depth copy"))
                return fail("no copy of the depth");
            spdlog::info("PathTracing: the game's depth (DXGI format {}) read through a copy (format {})", static_cast<int>(dd.Format),
                static_cast<int>(copyFormat));
        }
        Transition(list, depth, D3D12_RESOURCE_STATE_DEPTH_READ, D3D12_RESOURCE_STATE_COPY_SOURCE);
        Transition(list, rasterDepthCopy, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(rasterDepthCopy, depth);
        Transition(list, depth, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_DEPTH_READ);
        Transition(list, rasterDepthCopy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        depthRead = rasterDepthCopy;
    }
    else
        Transition(list, depth, D3D12_RESOURCE_STATE_DEPTH_READ, depthReadState);

    // The raster layers' first two slots: none are bound in this mode (pt_capture.cpp draws none)
    BindRasterView(color, S_RasterAlbedo);
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = depthView;
    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv.Texture2D.MipLevels = 1;
    Dev()->CreateShaderResourceView(depthRead, &srv, CpuHandle(S_RasterReflection));

    const bool reset = historyReset || !historyValid || !frame.camera.valid;
    if (reset)
        historyValid = false;

    struct Params
    {
        Float4x4 viewToPrevClip;
        float    proj0[4];
        float    proj1[4];
        float    depthProjection[4];
        uint32_t size[2];
        uint32_t flags;
        uint32_t pad;
    } params{};
    static_assert(sizeof(Params) == 32 * 4);
    const auto& p = frame.camera.viewToClip.m;
    const Float4x4 prevW2V = historyValid ? prevWorldToView : frame.camera.worldToView;
    const Float4x4 prevV2C = historyValid ? prevViewToClip : frame.camera.viewToClip;
    params.viewToPrevClip = Mul(Mul(Inverse(frame.camera.worldToView), prevW2V), prevV2C);
    const float proj0[4]{ p[0][0], p[1][1], p[2][0], p[2][1] };
    const float proj1[4]{ p[3][0], p[3][1], p[2][3], p[3][3] };
    const float dp[4]{ depthProjection.x, depthProjection.y, depthProjection.z, depthProjection.w };
    std::memcpy(params.proj0, proj0, sizeof(proj0));
    std::memcpy(params.proj1, proj1, sizeof(proj1));
    std::memcpy(params.depthProjection, dp, sizeof(dp));
    params.size[0] = renderWidth;
    params.size[1] = renderHeight;
    const bool clear = rasterInputCleared[0] != renderWidth || rasterInputCleared[1] != renderHeight;
    params.flags = (clear ? 1u : 0u) | (historyValid ? 2u : 0u);
    rasterInputCleared[0] = renderWidth;
    rasterInputCleared[1] = renderHeight;

    TransitionShared(list, 0, S_OutputHdr, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    TransitionShared(list, S_FogScreen, S_FogScreen + 1, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    list->SetComputeRootSignature(rasterInputRS);
    list->SetPipelineState(rasterInputPSO);
    list->SetComputeRoot32BitConstants(0, sizeof(Params) / 4, &params, 0);
    list->SetComputeRootDescriptorTable(1, GpuHandle(S_RasterAlbedo));
    list->SetComputeRootDescriptorTable(2, GpuHandle(0));
    list->Dispatch((renderWidth + 7) / 8, (renderHeight + 7) / 8, 1);
    TransitionShared(list, 0, S_OutputHdr, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    TransitionShared(list, S_FogScreen, S_FogScreen + 1, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    if (copyFormat == DXGI_FORMAT_UNKNOWN)
        Transition(list, depth, depthReadState, D3D12_RESOURCE_STATE_DEPTH_READ);

    // The image as it is: no jitter (the game's projection has none), the final view, exposure 1 (the colour is the game's)
    Settings frameSettings = settings;
    frameSettings.debugView = Debug_Final;
    frameSettings.exposure = 1.0f;
    SetPendingReconstruct(frame, frameSettings, reset, 0.0f, 0.0f, false, false);
    rasterInputFrame = true;
    static bool running = false;
    if (!std::exchange(running, true))
        spdlog::info("PathTracing: the game's own frame goes through the reconstructor ({}x{}, PathTracingDev.RasterThroughSidecar)",
            renderWidth, renderHeight);
    return true;
}

bool pt::bk::Composite(List* list, ID3D12Resource* target, DXGI_FORMAT format, const Rect& rect, const Settings& settings,
    const CompositeSources& sources, const Frame& frame, bool glassOverSky)
{
    ID3D12Resource* depth = sources.depth;
    const Float4& depthProjection = sources.depthProjection;
    const D3D12_RESOURCE_DESC desc = target->GetDesc();
    DXGI_FORMAT depthFormat = DXGI_FORMAT_UNKNOWN;
    const auto depthHandle = dsvHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
    if (depth)
    {
        const auto d = depth->GetDesc();
        depthFormat = DepthFormat(d.Format);
        if (!(d.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL) || depthFormat == DXGI_FORMAT_UNKNOWN ||
            d.SampleDesc.Count != desc.SampleDesc.Count || d.SampleDesc.Quality != desc.SampleDesc.Quality ||
            d.Width != desc.Width || d.Height != desc.Height)
            return false;
        dsv.Format = depthFormat;
        dsv.ViewDimension = d.SampleDesc.Count > 1 ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D;
        dsv.Flags = D3D12_DSV_FLAG_READ_ONLY_DEPTH;
        if (depthFormat == DXGI_FORMAT_D24_UNORM_S8_UINT || depthFormat == DXGI_FORMAT_D32_FLOAT_S8X24_UINT)
            dsv.Flags |= D3D12_DSV_FLAG_READ_ONLY_STENCIL;
        Dev()->CreateDepthStencilView(depth, &dsv, depthHandle);
    }

    // Always ensure sceneColorCopy exists so composite.hlsl's t0 descriptor is valid even in Full PT mode
    if (!EnsureSceneColorCopy(static_cast<uint32_t>(desc.Width), desc.Height, format))
        return false;

    const VisionMode vision = frame.camera.vision;
    const bool finalLighting = settings.debugView == Debug_Final || settings.debugView == Debug_Split;
    const bool modulateSensor = UsesSensorMaterials(vision) && finalLighting;
    const UINT visionResponse = modulateSensor ? 1u : (vision == VisionMode::Night && finalLighting ? 2u : 0u);

    // The glass pass blends over the target as the game left it (its sky): a copy of it to read
    if (glassOverSky)
    {
        if (desc.SampleDesc.Count > 1)
        {
            Transition(list, target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
            Transition(list, sceneColorCopy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RESOLVE_DEST);
            list->ResolveSubresource(sceneColorCopy, 0, target, 0, format);
            Transition(list, target, D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
            Transition(list, sceneColorCopy, D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }
        else
        {
            Transition(list, target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
            Transition(list, sceneColorCopy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            list->CopyResource(sceneColorCopy, target);
            Transition(list, target, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
            Transition(list, sceneColorCopy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        }
    }


    const bool stormSkyTransferEligible = glassOverSky && StormSky::Enabled() && frame.camera.sky.valid && finalLighting &&
        !Capture::GameDrawsTranslucency();
    const bool physicalSky = glassOverSky && (skyActive || stormSkyTransferEligible) && finalLighting && visionResponse == 0u;
    // Over the sky zone, whose depths are its own camera's, the physical sky draws without the depth test (the fog's
    // sky passes it at depth 0: composite.hlsl)
    ID3D12PipelineState* pso = CompositePipeline(format, depthFormat, desc.SampleDesc, modulateSensor,
        physicalSky ? CompositeDepth::None : CompositeDepth::Test);
    if (!pso)
        return false;

    // Transition reconstructed OutputHdr, LinearDepth, and SpecularAlbedo from COMMON -> UNORDERED_ACCESS for composite read
    Transition(list, sharedScreen[S_OutputHdr], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(list, sharedScreen[S_LinearDepth], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    Transition(list, sharedScreen[S_SpecularAlbedo], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

    D3D12_RENDER_TARGET_VIEW_DESC rtv{};
    rtv.Format = format;
    rtv.ViewDimension = desc.SampleDesc.Count > 1 ? D3D12_RTV_DIMENSION_TEXTURE2DMS : D3D12_RTV_DIMENSION_TEXTURE2D;
    const D3D12_CPU_DESCRIPTOR_HANDLE handle = rtvHeap->GetCPUDescriptorHandleForHeapStart();
    Dev()->CreateRenderTargetView(target, &rtv, handle);

    D3D12_VIEWPORT viewport{ static_cast<float>(rect.x), static_cast<float>(rect.y), static_cast<float>(rect.width),
        static_cast<float>(rect.height), 0.0f, 1.0f };
    D3D12_RECT scissor{ static_cast<LONG>(rect.x), static_cast<LONG>(rect.y), static_cast<LONG>(rect.x + rect.width),
        static_cast<LONG>(rect.y + rect.height) };
    // Split view: native raster on the left, path traced on the right
    if (settings.debugView == Debug_Split)
        scissor.left += static_cast<LONG>(rect.width / 2);

    UINT transferMode = 0u;
    if (settings.debugView != Debug_Normals && settings.debugView != Debug_Material && visionResponse == 0u)
        transferMode = (format == DXGI_FORMAT_R16G16B16A16_FLOAT) ? 1u : 2u;
    if (glassOverSky)
        transferMode |= TransferGlassOverSky | (physicalSky ? TransferPhysicalSky : 0u) |
            (physicalSky && StormSky::Enabled() ? TransferStormSky : 0u);
    // What the opaque pass drew that the traced image must not replace: unlit surfaces and effects
    else if (finalLighting && !modulateSensor)
    {
        if (BindRasterView(sources.albedo, S_RasterAlbedo) && BindRasterView(sources.unlit, S_RasterUnlit))
            transferMode |= TransferUnlit;
        if (BindRasterView(sources.effects, S_RasterEffects))
            transferMode |= TransferEffects;
    }
    static int loggedStormSkyTransfer = -1;
    const int stormSkyTransfer = static_cast<int>(skyActive) | (static_cast<int>(physicalSky) << 1) |
        (static_cast<int>(visionResponse) << 2);
    if (StormSky::Enabled() && glassOverSky && loggedStormSkyTransfer != stormSkyTransfer)
    {
        spdlog::info("PathTracing: storm sky transfer mode 0x{:X} (sky active {}, final lighting {}, vision response {}, physical sky {})",
            transferMode, skyActive, finalLighting, visionResponse, physicalSky);
        loggedStormSkyTransfer = stormSkyTransfer;
    }

    struct CompositeParams
    {
        int32_t  origin[2];
        uint32_t displaySize[2];
        float    depthProjection[4];
        uint32_t renderSize[2];
        uint32_t visionResponse;
        uint32_t transferMode;
        float    fogPad0[3];
        uint32_t fogOn;              // fog the image with the volumetric fog (S_Fog); | 2: its surfaces are fogged already
        float    fogRange[2];        // the cells' nearest view depth, log(farthest / nearest)
        float    fogPad[2];
    };
    static_assert(sizeof(CompositeParams) == 80);

    CompositeParams cp{};
    cp.origin[0] = static_cast<int32_t>(rect.x);
    cp.origin[1] = static_cast<int32_t>(rect.y);
    cp.displaySize[0] = rect.width;
    cp.displaySize[1] = rect.height;
    cp.depthProjection[0] = depthProjection.x;
    cp.depthProjection[1] = depthProjection.y;
    cp.depthProjection[2] = depthProjection.z;
    cp.depthProjection[3] = depthProjection.w;
    cp.renderSize[0] = renderWidth;
    cp.renderSize[1] = renderHeight;
    cp.visionResponse = visionResponse;
    cp.transferMode = transferMode;
    // The reconstructor fogged the traced surfaces before upscaling (S_FogScreen): the sky is left to fog here
    cp.fogOn = fogActive && finalLighting ? 3u : 0u;
    cp.fogRange[0] = fogRange[0];
    cp.fogRange[1] = fogRange[1];

    list->RSSetViewports(1, &viewport);
    list->RSSetScissorRects(1, &scissor);
    list->SetGraphicsRootSignature(compositeRS);
    list->SetGraphicsRootDescriptorTable(1, GpuHandle(S_OutputHdr));
    list->SetGraphicsRootDescriptorTable(2, GpuHandle(S_LinearDepth));
    list->SetGraphicsRootDescriptorTable(3, GpuHandle(S_SpecularAlbedo));
    list->SetGraphicsRootDescriptorTable(4, GpuHandle(S_SceneColorCopy));
    list->SetGraphicsRootDescriptorTable(5, GpuHandle(S_RasterAlbedo));
    list->SetGraphicsRootDescriptorTable(6, GpuHandle(S_Fog));
    list->SetGraphicsRootDescriptorTable(7, GpuHandle(S_F0));
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // Where the trace went past a relief's flat surface (a silhouette the relief cuts into: pt_primary.hlsl ReliefPassed),
    // the game's depth and stencil hold that surface, and what the game draws after the composite (its sky zone, rain,
    // glass) would stop at it there. Before the composite, the traced depth goes in its place (composite.hlsl
    // TransferReliefDepth); where the trace sees the sky, the far plane and a clear stencil, as where the game drew
    // nothing. Not over the sky zone: that pass comes after those draws.
    ID3D12PipelineState* reliefPso = nullptr;
    ID3D12PipelineState* reliefSkyPso = nullptr;
    if (depth && !glassOverSky && !modulateSensor && DisplacementEnabled() && !rasterInputFrame)
    {
        reliefPso = CompositePipeline(format, depthFormat, desc.SampleDesc, false, CompositeDepth::Write);
        reliefSkyPso = CompositePipeline(format, depthFormat, desc.SampleDesc, false, CompositeDepth::WriteSky);
    }
    // The traced ocean reaches to the horizon, past all the game drew: there the world left depth and stencil clear, and
    // the game's sky zone, drawn after the composite, would cover it (with its painted sea, which the ocean hides: black).
    // Where the camera's first water is the ocean, its depth goes in where it lies before the game's, and stencil bit 0
    // as where the world drew (composite.hlsl TransferOceanDepth).
    ID3D12PipelineState* oceanPso = nullptr;
    if (depth && oceanTraced && !glassOverSky && !modulateSensor && !rasterInputFrame &&
        (depthFormat == DXGI_FORMAT_D24_UNORM_S8_UINT || depthFormat == DXGI_FORMAT_D32_FLOAT_S8X24_UINT))
        oceanPso = CompositePipeline(format, depthFormat, desc.SampleDesc, false, CompositeDepth::WriteOcean);
    if ((reliefPso && reliefSkyPso) || oceanPso)
    {
        Transition(list, depth, D3D12_RESOURCE_STATE_DEPTH_READ, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        D3D12_DEPTH_STENCIL_VIEW_DESC write = dsv;
        write.Flags = D3D12_DSV_FLAG_NONE;
        Dev()->CreateDepthStencilView(depth, &write, depthHandle);
        list->OMSetRenderTargets(1, &handle, FALSE, &depthHandle);
        if (reliefPso && reliefSkyPso)
        {
            for (const bool sky : { false, true })
            {
                list->SetPipelineState(sky ? reliefSkyPso : reliefPso);
                CompositeParams rp = cp;
                rp.transferMode |= TransferReliefDepth | (sky ? TransferReliefSky : 0u);
                list->SetGraphicsRoot32BitConstants(0, sizeof(CompositeParams) / 4, &rp, 0);
                list->DrawInstanced(3, 1, 0, 0);
            }
        }
        if (oceanPso)
        {
            list->SetPipelineState(oceanPso);
            list->OMSetStencilRef(1);
            CompositeParams op = cp;
            op.transferMode |= TransferOceanDepth | TransferOceanHorizon;
            list->SetGraphicsRoot32BitConstants(0, sizeof(CompositeParams) / 4, &op, 0);
            list->DrawInstanced(3, 1, 0, 0);
            list->OMSetStencilRef(0);
            cp.transferMode |= TransferOceanHorizon;
        }
        Transition(list, depth, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_DEPTH_READ);
        Dev()->CreateDepthStencilView(depth, &dsv, depthHandle);   // read-only again (the descriptor was read when set)
    }

    list->OMSetRenderTargets(1, &handle, FALSE, depth ? &depthHandle : nullptr);
    list->SetPipelineState(pso);
    list->SetGraphicsRoot32BitConstants(0, sizeof(CompositeParams) / 4, &cp, 0);
    list->DrawInstanced(3, 1, 0, 0);

    // Transition shared textures back to COMMON
    Transition(list, sharedScreen[S_OutputHdr], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    Transition(list, sharedScreen[S_LinearDepth], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
    Transition(list, sharedScreen[S_SpecularAlbedo], D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);

    if (!compositeLogged)
        spdlog::info("PathTracing: first composite, DXGI format {} x{}, scene depth format {}, transfer {}",
            static_cast<int>(format), desc.SampleDesc.Count, static_cast<int>(depthFormat), transferMode);
    compositeLogged = true;
    return true;
}

bool pt::bk::FogActive()
{
    return fogActive;
}

void pt::bk::RenderReleaseScreen()
{
    for (auto& texture : localScreen)
    {
        DeferRelease(texture);
        texture = nullptr;
    }
    for (auto& texture : fogScreen)
    {
        DeferRelease(texture);
        texture = nullptr;
    }
    DeferRelease(fogMedia);
    fogMedia = nullptr;
    DeferRelease(fogMediaCoarse);
    fogMediaCoarse = nullptr;
    fogRan = false;
    for (auto& texture : waterTextures)
    {
        DeferRelease(texture);
        texture = nullptr;
    }
    waterSurfaceValid = false;
    waterOriginValid = false;
    for (auto& texture : oceanTextures)
    {
        DeferRelease(texture);
        texture = nullptr;
    }
    oceanCoast = {};
    Release(oceanFillRead);
    oceanCoastFailed = false;
    oceanCoastState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    OceanRelease();
    DeferRelease(sceneColorCopy);
    sceneColorCopy = nullptr;
    sceneCopyW = sceneCopyH = 0;
    WriteNullRasterViews();
    sceneCopyFormat = DXGI_FORMAT_UNKNOWN;
    ReconstructReleaseResources();
    for (auto& s : sharedScreen)
        s = nullptr;
    renderWidth = renderHeight = displayWidth = displayHeight = 0;
    historyValid = false;
    jitterIndex = 0;
}

void pt::bk::RenderShutdown()
{
    RenderReleaseScreen();
    ReconstructShutdown();
    TimingShutdown();
}

ID3D12PipelineState* pt::bk::GatherPipeline()
{
    return gatherPSO;
}

ID3D12RootSignature* pt::bk::GatherRootSignature()
{
    return gatherRS;
}

ID3D12PipelineState* pt::bk::DisplacePipeline(DisplacePass pass)
{
    return displacePSO[static_cast<size_t>(pass)];
}

ID3D12RootSignature* pt::bk::DisplaceRootSignature()
{
    return displaceRS;
}

ID3D12PipelineState* pt::bk::VgPipeline(bool triangles)
{
    return triangles ? vgTrianglesPSO : vgVerticesPSO;
}

ID3D12RootSignature* pt::bk::VgRootSignature()
{
    return vgRS;
}

uint32_t pt::bk::RenderHeight()
{
    return renderHeight;
}

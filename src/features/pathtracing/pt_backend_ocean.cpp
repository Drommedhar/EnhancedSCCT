#include "stdafx.h"
#include "config.hpp"
#include "common.hpp"
#include "pt_backend_internal.hpp"
#include "pt_level_settings.hpp"
#include "pt_ocean.hpp"

#include <cmath>
#include <cstring>

#include "pt_shaders.h"

// The ocean's waves and its surface's mesh (docs/PathTracing_Ocean_Plan.md step 2): each frame while it is on, the
// spectrum of the storm at the level's time through inverse FFTs into OceanCascades sizes of waves (pt_ocean_fft.hlsl),
// then the grids around the camera displaced by them (pt_ocean_grid.hlsl). The scene's build (pt_backend_scene.cpp)
// records it before its acceleration structures and traces the mesh as one more instance; the tracing passes read the
// waves' textures for the fine slopes (pt_water.hlsli OceanWavesAt).

namespace
{
    using namespace pt;
    using namespace pt::bk;

    constexpr uint32_t FftSize = 256;                         // OCEAN_FFT
    // The cascades' squares (metres): the swells and the storm's waves, the waves, the chop. Not multiples of each other,
    // so their repeats do not line up
    constexpr float CascadeMetres[OceanCascades]{ 250.0f, 37.0f, 6.3f };
    constexpr float FinestSpacing = 6.0f;                     // units: the finest grid's
    constexpr float ShoalDepth = 200.0f;                      // units of water over which the waves die away at the shore

    enum Kind : uint32_t { Spectrum0, FieldA, FieldB, Displace, Derive, Kinds };
    constexpr DXGI_FORMAT KindFormat[Kinds]{ DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                             DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R16G16B16A16_FLOAT,
                                             DXGI_FORMAT_R16G16B16A16_FLOAT };

    ID3D12RootSignature* fftRS = nullptr;
    ID3D12PipelineState* initPSO = nullptr;
    ID3D12PipelineState* spectrumPSO = nullptr;
    ID3D12PipelineState* fftPSO = nullptr;
    ID3D12PipelineState* resolvePSO = nullptr;
    ID3D12RootSignature* gridRS = nullptr;
    ID3D12PipelineState* verticesPSO = nullptr;
    ID3D12PipelineState* indicesPSO = nullptr;
    ID3D12PipelineState* seabedPSO = nullptr;
    ID3D12PipelineState* seabedIndicesPSO = nullptr;
    ID3D12Resource* textures[Kinds][OceanCascades]{};
    bool texturesFailed = false;

    // The surf (pt_ocean_surf.hlsl): the shore's water near the camera, simulated
    constexpr uint32_t SurfCells = 1024;                      // SURF_CELLS
    constexpr float SurfCell = 12.0f;                         // units a cell: 12288 units (246 m) a side
    constexpr int SurfSnap = 8;                               // cells the grid moves by, when it moves with the camera
    constexpr float SurfStep = 0.012f;                        // seconds a step at most (its fastest wave crosses 0.4 cells)
    constexpr uint32_t SurfSteps = 4;                         // steps a frame at most: a slower frame's water runs slow
    constexpr uint32_t SurfPattern = 512;                     // SURF_PATTERN
    enum SurfTexture : uint32_t { SurfA, SurfB, SurfShow, SurfPatternTexture, SurfTextures };
    constexpr DXGI_FORMAT SurfFormat[SurfTextures]{ DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                                    DXGI_FORMAT_R16G16B16A16_FLOAT, DXGI_FORMAT_R8G8B8A8_UNORM };
    constexpr uint32_t SurfSlot[SurfTextures]{ OceanSurfSlot, OceanSurfSlot + 1, OceanShowSlot, OceanPatternSlot };
    ID3D12RootSignature* surfRS = nullptr;
    ID3D12PipelineState* surfVelocityPSO = nullptr;
    ID3D12PipelineState* surfHeightPSO = nullptr;
    ID3D12PipelineState* surfResolvePSO = nullptr;
    ID3D12PipelineState* surfPatternPSO = nullptr;
    ID3D12PipelineState* surfWakePSO = nullptr;          // a ship at sea (OceanVessel): its wake in the surf's grid
    ID3D12PipelineState* surfWakeResolvePSO = nullptr;
    ID3D12Resource* surf[SurfTextures]{};
    D3D12_RESOURCE_STATES surfState[SurfTextures]{};
    bool surfFailed = false;
    bool surfPatternMade = false;
    bool surfShown = false;               // this frame's grid and tracing passes read it
    bool surfRunning = false;             // its state holds the level's water
    bool surfVessel = false;              // ...a ship's wake, not a shore's surf,
    std::string surfMap;                  // ...of this level,
    float surfCoast[3]{};                 // over this coast map,
    int surfOrigin[2]{};                  // its first cell's corner, in cells
    double surfSeconds = 0.0;             // at this time of the level's clock
    // PathTracingDev.OceanSurfDump = N: N seconds after the surf starts its shown surface is written to
    // plugins\pt_ocean_surf.bin (8 floats: the grid's corner xy, a cell's side, the sea level, the cells a side, the time,
    // 0, 0; then its RGBA16F rows: height over the sea level, slope x and y, foam), and every N seconds after
    Config::Value bSurfDump("PathTracingDev", "OceanSurfDump", 0);
    Buffer surfDump;
    uint32_t surfDumpWait = 0;            // frames until its copy can be read; 0 none waiting
    double surfDumpNext = 0.0;
    float surfDumpHeader[8]{};
    D3D12_RESOURCE_STATES wavesState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;   // Displace, Derive
    std::string spectrumMap;              // the level and the settings' generation the spectrum was made for
    uint32_t spectrumGeneration = ~0u;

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
        if (FAILED(Dev()->CreateComputePipelineState(&desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso))))
        {
            spdlog::error("PathTracing: {} failed", name);
            return nullptr;
        }
        return pso;
    }

    bool EnsureTextures()
    {
        if (textures[0][0])
            return true;
        if (texturesFailed)
            return false;
        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        for (uint32_t k = 0; k < Kinds; ++k)
            for (uint32_t c = 0; c < OceanCascades; ++c)
            {
                D3D12_RESOURCE_DESC desc{};
                desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
                desc.Width = FftSize;
                desc.Height = FftSize;
                desc.DepthOrArraySize = 1;
                desc.MipLevels = 1;
                desc.Format = KindFormat[k];
                desc.SampleDesc.Count = 1;
                desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
                if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
                        nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&textures[k][c])), "ocean waves"))
                {
                    texturesFailed = true;
                    return false;
                }
                D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
                uav.Format = KindFormat[k];
                uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
                Dev()->CreateUnorderedAccessView(textures[k][c], nullptr, &uav, CpuHandle(S_OceanFft + k * OceanCascades + c));
                if (k == Displace || k == Derive)
                {
                    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
                    srv.Format = KindFormat[k];
                    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                    srv.Texture2D.MipLevels = 1;
                    Dev()->CreateShaderResourceView(textures[k][c], &srv,
                        CpuHandle(TextureBase + OceanWaveSlot + (k == Derive ? OceanCascades : 0) + c));
                }
            }
        wavesState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        spectrumGeneration = ~0u;
        spectrumMap.clear();
        return true;
    }

    bool EnsureSurf()
    {
        if (surf[0])
            return true;
        if (surfFailed || !surfVelocityPSO)
            return false;
        D3D12_HEAP_PROPERTIES props{ D3D12_HEAP_TYPE_DEFAULT };
        for (uint32_t i = 0; i < SurfTextures; ++i)
        {
            const uint32_t side = i == SurfPatternTexture ? SurfPattern : SurfCells;
            D3D12_RESOURCE_DESC desc{};
            desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            desc.Width = side;
            desc.Height = side;
            desc.DepthOrArraySize = 1;
            desc.MipLevels = 1;
            desc.Format = SurfFormat[i];
            desc.SampleDesc.Count = 1;
            desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
            if (Fail(Dev()->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                    nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&surf[i])), "ocean surf"))
            {
                surfFailed = true;
                for (auto& texture : surf)
                {
                    DeferRelease(texture);
                    texture = nullptr;
                }
                return false;
            }
            surfState[i] = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            D3D12_UNORDERED_ACCESS_VIEW_DESC uav{};
            uav.Format = SurfFormat[i];
            uav.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
            Dev()->CreateUnorderedAccessView(surf[i], nullptr, &uav, CpuHandle(S_OceanSurfA + i));
            D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
            srv.Format = SurfFormat[i];
            srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srv.Texture2D.MipLevels = 1;
            Dev()->CreateShaderResourceView(surf[i], &srv, CpuHandle(TextureBase + SurfSlot[i]));
        }
        surfPatternMade = false;
        surfRunning = false;
        return true;
    }

    void SurfTo(List* list, uint32_t texture, D3D12_RESOURCE_STATES state)
    {
        if (surfState[texture] == state)
            return;
        Transition(list, surf[texture], surfState[texture], state);
        surfState[texture] = state;
    }

    // One pass of the surf: from one of its textures (or none) into another
    void SurfPass(List* list, ID3D12PipelineState* pso, uint32_t from, uint32_t to)
    {
        SurfTo(list, from, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        SurfTo(list, to, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        list->SetPipelineState(pso);
        list->SetComputeRootDescriptorTable(1, GpuHandle(TextureBase + SurfSlot[from]));
        list->SetComputeRootDescriptorTable(3, GpuHandle(S_OceanSurfA + to));
        const uint32_t side = to == SurfPatternTexture ? SurfPattern : SurfCells;
        list->Dispatch(side / 8, side / 8, 1);
        UavBarrier(list);
    }

    // The foam's pattern (pt_ocean_surf.hlsl PatternCS), once. Every pass that shades the ocean reads it for any foam, the
    // open sea's whitecaps too, so it is made with the ocean's first surface, not with the surf (which waits for the coast
    // map): after a reset of the device the coast map is built again over some 160 frames, the ocean was traced
    // meanwhile, and its foam read the pattern that had just been let go: a page fault, the device removed (2026-12-14,
    // the timedemo's last seconds). False: none, and the ocean has no foam (OceanConstants)
    bool SurfPatternFrame(List* list)
    {
        if (!EnsureSurf())
            return false;
        if (surfPatternMade)
            return true;
        const float none[24]{};
        list->SetComputeRootSignature(surfRS);
        list->SetComputeRootDescriptorTable(2, GpuHandle(TextureBase + OceanCoastSlot));   // not read by this pass
        list->SetComputeRoot32BitConstants(0, 24, none, 0);
        SurfPass(list, surfPatternPSO, SurfA, SurfPatternTexture);
        SurfTo(list, SurfPatternTexture, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        surfPatternMade = true;
        return true;
    }

    // The surf's steps of this frame (pt_ocean_surf.hlsl), then its shown surface; its grid moves with the camera. False:
    // no surf (no coast map yet, or it cannot be made).
    // hull: a ship at sea (OceanVessel): its bow (xy), its stern (xy), half its beam; the grid holds its wake, not surf
    bool SurfFrame(List* list, const Ocean::Values& v, const float camera[3], const float coastCorner[2], float coastTexel,
        const float swell[3], float seconds, const float* hull)
    {
        if (!EnsureSurf())
            return false;
        const bool vessel = hull != nullptr;
        if (vessel && (!surfWakePSO || !surfWakeResolvePSO))
            return false;
        const int centre[2]{ static_cast<int>(std::floor(camera[0] / (SurfCell * SurfSnap) + 0.5f)) * SurfSnap,
                             static_cast<int>(std::floor(camera[1] / (SurfCell * SurfSnap) + 0.5f)) * SurfSnap };
        const int origin[2]{ centre[0] - static_cast<int>(SurfCells / 2), centre[1] - static_cast<int>(SurfCells / 2) };
        const double now = Ocean::Seconds();
        const double elapsed = now - surfSeconds;
        const bool same = surfRunning && surfVessel == vessel && surfMap == LevelSettings::Map() && surfCoast[0] == coastCorner[0] &&
            surfCoast[1] == coastCorner[1] && surfCoast[2] == coastTexel && elapsed >= 0.0 && elapsed < 2.0 &&
            std::abs(origin[0] - surfOrigin[0]) < static_cast<int>(SurfCells / 2) &&
            std::abs(origin[1] - surfOrigin[1]) < static_cast<int>(SurfCells / 2);
        struct Constants
        {
            float coast[4];
            float domain[4];
            int32_t shift[4];
            float swell[4];
            float tune[4];
            float spare[4];
        } c{};
        static_assert(sizeof(Constants) == 24 * 4, "pt_ocean_surf.hlsl OceanSurf");
        c.coast[0] = coastCorner[0];
        c.coast[1] = coastCorner[1];
        c.coast[2] = coastTexel;
        c.coast[3] = v.levelGiven ? v.level : 0.0f;
        c.domain[0] = origin[0] * SurfCell;
        c.domain[1] = origin[1] * SurfCell;
        c.domain[2] = SurfCell;
        c.swell[0] = swell[0];
        c.swell[1] = swell[1];
        c.swell[2] = swell[2];
        c.swell[3] = seconds;
        c.tune[0] = v.foamLife;
        c.tune[1] = 0.02f;
        c.tune[2] = 1.5f;
        c.tune[3] = 6.0f;
        c.spare[0] = v.surfWidth;
        c.spare[1] = 2.2f * v.surfWidth;
        if (vessel)
        {
            constexpr float Degrees = 3.14159265f / 180.0f;
            c.swell[0] = std::cos(v.shipHeading * Degrees);
            c.swell[1] = std::sin(v.shipHeading * Degrees);
            c.swell[2] = v.shipSpeed * Ocean::UnitsPerMetre;
            c.swell[3] = static_cast<float>(std::fmod(Ocean::Seconds(), 4096.0));
            c.tune[0] = v.wakeLife;
            c.tune[1] = v.wake;
            c.tune[2] = hull[4];
            c.tune[3] = 0.0f;
            c.spare[0] = hull[0];
            c.spare[1] = hull[1];
            c.spare[2] = hull[2];
            c.spare[3] = hull[3];
        }
        list->SetComputeRootSignature(surfRS);
        list->SetComputeRootDescriptorTable(1, GpuHandle(TextureBase + SurfSlot[SurfA]));
        list->SetComputeRootDescriptorTable(2, GpuHandle(TextureBase + OceanCoastSlot));
        list->SetComputeRootDescriptorTable(3, GpuHandle(S_OceanSurfA + SurfB));
        // A paused game: the water stands, the grid stays
        const bool stands = same && elapsed <= 0.0;
        if (!stands && vessel)
        {
            // The wake: the frame's time in two halves (the foam is carried along the flow: no step is too long for it)
            c.domain[3] = 0.5f * (same ? std::min(static_cast<float>(elapsed), 0.1f) : 1.0f / 60.0f);
            c.shift[0] = same ? origin[0] - surfOrigin[0] : 0;
            c.shift[1] = same ? origin[1] - surfOrigin[1] : 0;
            c.shift[2] = same ? 0 : 1;
            list->SetComputeRoot32BitConstants(0, 24, &c, 0);
            SurfPass(list, surfWakePSO, SurfA, SurfB);
            c.shift[0] = c.shift[1] = c.shift[2] = 0;
            list->SetComputeRoot32BitConstants(0, 24, &c, 0);
            SurfPass(list, surfWakePSO, SurfB, SurfA);
            SurfPass(list, surfWakeResolvePSO, SurfA, SurfShow);
            if (!same)
                spdlog::info("PtOcean: the wake of {} starts: {} x {} cells of {:.0f} units round {:.0f} {:.0f}, the ship at {:.1f} m/s", LevelSettings::Map(),
                    SurfCells, SurfCells, SurfCell, centre[0] * SurfCell, centre[1] * SurfCell, v.shipSpeed);
        }
        else if (!stands)
        {
            const uint32_t steps = same ? std::clamp(static_cast<uint32_t>(std::ceil(elapsed / SurfStep)), 1u, SurfSteps) : 1u;
            c.domain[3] = same ? std::min(static_cast<float>(elapsed) / steps, SurfStep) : SurfStep;
            for (uint32_t step = 0; step < steps; ++step)
            {
                c.shift[0] = step == 0 && same ? origin[0] - surfOrigin[0] : 0;
                c.shift[1] = step == 0 && same ? origin[1] - surfOrigin[1] : 0;
                c.shift[2] = same ? 0 : 1;
                list->SetComputeRoot32BitConstants(0, 24, &c, 0);
                SurfPass(list, surfVelocityPSO, SurfA, SurfB);
                SurfPass(list, surfHeightPSO, SurfB, SurfA);
            }
            SurfPass(list, surfResolvePSO, SurfA, SurfShow);
            if (!same)
                spdlog::info("PtOcean: the surf of {} starts: {} x {} cells of {:.0f} units round {:.0f} {:.0f}", LevelSettings::Map(),
                    SurfCells, SurfCells, SurfCell, centre[0] * SurfCell, centre[1] * SurfCell);
        }
        if (!stands)
        {
            surfRunning = true;
            surfVessel = vessel;
            surfMap = LevelSettings::Map();
            surfCoast[0] = coastCorner[0];
            surfCoast[1] = coastCorner[1];
            surfCoast[2] = coastTexel;
            surfOrigin[0] = origin[0];
            surfOrigin[1] = origin[1];
        }
        surfSeconds = now;
        if (bSurfDump != 0)
        {
            constexpr uint64_t rowBytes = SurfCells * 8;
            if (surfDumpWait > 0 && --surfDumpWait == 0 && surfDump.resource)
            {
                void* mapped = nullptr;
                D3D12_RANGE range{ 0, static_cast<SIZE_T>(surfDump.size) };
                if (SUCCEEDED(surfDump.resource->Map(0, &range, &mapped)) && mapped)
                {
                    const auto path = sAsiPath / "pt_ocean_surf.bin";
                    if (FILE* f = _wfopen(path.c_str(), L"wb"))
                    {
                        fwrite(surfDumpHeader, sizeof(surfDumpHeader), 1, f);
                        fwrite(mapped, 1, static_cast<size_t>(surfDump.size), f);
                        fclose(f);
                        spdlog::info("PtOcean: the surf's surface written to {} (level time {:.1f})", path.string(), surfDumpHeader[5]);
                    }
                    D3D12_RANGE empty{ 0, 0 };
                    surfDump.resource->Unmap(0, &empty);
                }
            }
            if (!same)
                surfDumpNext = now + static_cast<double>(static_cast<int>(bSurfDump));
            if (surfDumpWait == 0 && now >= surfDumpNext &&
                (surfDump.resource || CreateBuffer(surfDump, rowBytes * SurfCells, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE, "ocean surf dump")))
            {
                SurfTo(list, SurfShow, D3D12_RESOURCE_STATE_COPY_SOURCE);
                D3D12_TEXTURE_COPY_LOCATION dst{ surfDump.resource, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT };
                dst.PlacedFootprint.Footprint = { DXGI_FORMAT_R16G16B16A16_FLOAT, SurfCells, SurfCells, 1, static_cast<UINT>(rowBytes) };
                D3D12_TEXTURE_COPY_LOCATION src{ surf[SurfShow], D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
                list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
                surfDumpHeader[0] = origin[0] * SurfCell;
                surfDumpHeader[1] = origin[1] * SurfCell;
                surfDumpHeader[2] = SurfCell;
                surfDumpHeader[3] = c.coast[3];
                surfDumpHeader[4] = static_cast<float>(SurfCells);
                surfDumpHeader[5] = static_cast<float>(now);
                surfDumpWait = FramesInFlight + 2;
                surfDumpNext = now + static_cast<double>(static_cast<int>(bSurfDump));
            }
        }
        for (uint32_t i = 0; i < SurfTextures; ++i)
            SurfTo(list, i, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        return true;
    }

    void WavesTo(List* list, D3D12_RESOURCE_STATES state)
    {
        if (wavesState == state)
            return;
        for (uint32_t c = 0; c < OceanCascades; ++c)
        {
            Transition(list, textures[Displace][c], wavesState, state);
            Transition(list, textures[Derive][c], wavesState, state);
        }
        wavesState = state;
    }

    // The significant wave height (metres) of the level's storm: fetch-limited JONSWAP, no more than a fully developed sea
    float SignificantHeight(const Ocean::Values& v)
    {
        const float g = 9.81f;
        const float fetch = v.fetch * 1000.0f;
        const float limited = 0.0016f * v.wind * std::sqrt(fetch / g);
        const float developed = 0.21f * v.wind * v.wind / g;
        return std::min(limited, developed);
    }

    // The swell at the shore (pt_ocean_shore.hlsli OceanShore): its height in deep water (units, crest over the still
    // level: about 0.3 of the significant height), its period, the swash's reach over the sea level
    void ShoreSwell(const Ocean::Values& v, float out[3])
    {
        // (a ship at sea has no shore: none)
        out[0] = v.vessel ? 0.0f : 0.3f * SignificantHeight(v) * v.waveHeight * v.shoreWaves * Ocean::UnitsPerMetre;
        out[1] = v.shorePeriod;
        out[2] = 1.2f * out[0];
    }

    // How far the sea has moved past the level (metres): a ship under way (OceanVessel) leaves it behind at its speed
    void SeaDrift(const Ocean::Values& v, double out[2])
    {
        constexpr double Degrees = 3.14159265358979 / 180.0;
        const double way = v.vessel ? -static_cast<double>(v.shipSpeed) * Ocean::Seconds() : 0.0;
        out[0] = way * std::cos(v.shipHeading * Degrees);
        out[1] = way * std::sin(v.shipHeading * Degrees);
    }

    // The level's time for the shore's waves: a whole number of their periods, so it wraps where they repeat
    float ShoreSeconds(const Ocean::Values& v)
    {
        return static_cast<float>(std::fmod(Ocean::Seconds(), static_cast<double>(v.shorePeriod) * 400.0));
    }
}

bool pt::bk::OceanInit()
{
    fftRS = RootSignature(PtOceanFftInitCS, "ocean waves root signature");
    gridRS = RootSignature(PtOceanGridVerticesCS, "ocean grid root signature");
    if (!fftRS || !gridRS)
        return true;   // logged: no ocean, the rest runs
    initPSO = ComputePipeline(fftRS, PtOceanFftInitCS, "ocean spectrum pipeline");
    spectrumPSO = ComputePipeline(fftRS, PtOceanFftSpectrumCS, "ocean spectrum step pipeline");
    fftPSO = ComputePipeline(fftRS, PtOceanFftCS, "ocean FFT pipeline");
    resolvePSO = ComputePipeline(fftRS, PtOceanFftResolveCS, "ocean waves resolve pipeline");
    verticesPSO = ComputePipeline(gridRS, PtOceanGridVerticesCS, "ocean grid pipeline");
    indicesPSO = ComputePipeline(gridRS, PtOceanGridIndicesCS, "ocean grid indices pipeline");
    seabedPSO = ComputePipeline(gridRS, PtOceanGridSeabedCS, "ocean seabed pipeline");
    seabedIndicesPSO = ComputePipeline(gridRS, PtOceanGridSeabedIndicesCS, "ocean seabed indices pipeline");
    if (!initPSO || !spectrumPSO || !fftPSO || !resolvePSO || !verticesPSO || !indicesPSO)
        verticesPSO = nullptr;
    surfRS = RootSignature(PtOceanSurfVelocityCS, "ocean surf root signature");
    if (surfRS)
    {
        surfVelocityPSO = ComputePipeline(surfRS, PtOceanSurfVelocityCS, "ocean surf flow pipeline");
        surfHeightPSO = ComputePipeline(surfRS, PtOceanSurfHeightCS, "ocean surf depth pipeline");
        surfResolvePSO = ComputePipeline(surfRS, PtOceanSurfResolveCS, "ocean surf surface pipeline");
        surfPatternPSO = ComputePipeline(surfRS, PtOceanSurfPatternCS, "ocean foam pattern pipeline");
        if (!surfVelocityPSO || !surfHeightPSO || !surfResolvePSO || !surfPatternPSO)
            surfVelocityPSO = nullptr;   // logged: the shore's waves without the surf
        surfWakePSO = ComputePipeline(surfRS, PtOceanSurfWakeCS, "ocean wake pipeline");
        surfWakeResolvePSO = ComputePipeline(surfRS, PtOceanSurfWakeResolveCS, "ocean wake surface pipeline");
    }
    return true;
}

void pt::bk::OceanRelease()
{
    for (auto& kind : textures)
        for (auto& texture : kind)
        {
            DeferRelease(texture);
            texture = nullptr;
        }
    texturesFailed = false;
    spectrumGeneration = ~0u;
    spectrumMap.clear();
    for (auto& texture : surf)
    {
        DeferRelease(texture);
        texture = nullptr;
    }
    surfFailed = false;
    surfRunning = false;
    surfPatternMade = false;
    surfShown = false;
}

bool pt::bk::OceanSurface(List* list, D3D12_GPU_VIRTUAL_ADDRESS vertexArena, uint32_t vertexByte, D3D12_GPU_VIRTUAL_ADDRESS indexArena,
    uint32_t indexByte, bool writeIndices, const float camera[3])
{
    if (!Ocean::On() || !verticesPSO || !EnsureTextures())
        return false;
    const Ocean::Values& v = Ocean::Level();

    // The waves (pt_ocean_fft.hlsl)
    constexpr float Degrees = 3.14159265f / 180.0f;
    float fft[24]{ CascadeMetres[0], CascadeMetres[1], CascadeMetres[2], static_cast<float>(std::fmod(Ocean::Seconds(), 86400.0)),
                   v.wind, v.windDirection * Degrees, v.fetch * 1000.0f, v.waveHeight,
                   v.swell, v.swellDirection * Degrees, std::max(v.wind * 0.9f, 8.0f), v.spread,
                   v.choppiness, Ocean::UnitsPerMetre, 9.81f, 0.0f };
    // The sea's drift past a ship under way, wrapped to each cascade's square (its waves repeat over it)
    double drift[2];
    SeaDrift(v, drift);
    for (uint32_t c = 0; c < OceanCascades; ++c)
    {
        fft[16 + 2 * c] = static_cast<float>(std::fmod(drift[0], static_cast<double>(CascadeMetres[c])));
        fft[17 + 2 * c] = static_cast<float>(std::fmod(drift[1], static_cast<double>(CascadeMetres[c])));
    }
    WavesTo(list, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    list->SetComputeRootSignature(fftRS);
    list->SetComputeRootDescriptorTable(0, GpuHandle(S_OceanFft));
    list->SetComputeRoot32BitConstants(1, 24, fft, 0);
    constexpr uint32_t groups = FftSize / 8;
    // (or the storm's values changed: the editor's, pt_ocean_editor.cpp)
    static float spectrumOf[9]{};
    if (spectrumMap != LevelSettings::Map() || spectrumGeneration != LevelSettings::Generation() ||
        std::memcmp(spectrumOf, &fft[4], sizeof(spectrumOf)) != 0)
    {
        spectrumMap = LevelSettings::Map();
        spectrumGeneration = LevelSettings::Generation();
        std::memcpy(spectrumOf, &fft[4], sizeof(spectrumOf));
        list->SetPipelineState(initPSO);
        list->Dispatch(groups, groups, OceanCascades);
        UavBarrier(list);
        spdlog::info("PtOcean: the waves of {}: wind {:.1f} m/s to {:.0f} degrees over {:.0f} km, significant height {:.1f} m "
            "(scaled {:.2f}), choppiness {:.2f}, swell {:.2f} to {:.0f} degrees", spectrumMap, v.wind, v.windDirection, v.fetch,
            SignificantHeight(v), v.waveHeight, v.choppiness, v.swell, v.swellDirection);
    }
    list->SetPipelineState(spectrumPSO);
    list->Dispatch(groups, groups, OceanCascades);
    UavBarrier(list);
    list->SetPipelineState(fftPSO);
    for (uint32_t pass = 0; pass < 2; ++pass)
    {
        fft[15] = static_cast<float>(pass);
        list->SetComputeRoot32BitConstants(1, 1, &fft[15], 15);
        list->Dispatch(FftSize, OceanCascades, 1);
        UavBarrier(list);
    }
    list->SetPipelineState(resolvePSO);
    list->Dispatch(groups, groups, OceanCascades);
    UavBarrier(list);
    WavesTo(list, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

    // The grids (pt_ocean_grid.hlsl)
    float coastCorner[2]{};
    float coastTexel = 0.0f;
    const bool coastMade = OceanCoastMade(coastCorner, coastTexel);
    float grid[28]{};
    grid[0] = camera[0];
    grid[1] = camera[1];
    grid[2] = FinestSpacing;
    grid[3] = v.levelGiven ? v.level : 0.0f;
    for (uint32_t c = 0; c < OceanCascades; ++c)
        grid[4 + c] = CascadeMetres[c] * Ocean::UnitsPerMetre;
    grid[7] = static_cast<float>(OceanGridLevels);
    grid[8] = CascadeMetres[0] * Ocean::UnitsPerMetre;   // a cascade's longest wave: its square, or a sixth of the one
    grid[9] = CascadeMetres[1] * Ocean::UnitsPerMetre / 6.0f;   // before's (pt_ocean_fft.hlsl InBand)
    grid[10] = CascadeMetres[2] * Ocean::UnitsPerMetre / 6.0f;
    grid[11] = ShoalDepth;
    grid[12] = coastCorner[0];
    grid[13] = coastCorner[1];
    grid[14] = coastTexel;
    grid[15] = coastMade ? 1.0f : 0.0f;
    std::memcpy(&grid[16], &vertexByte, 4);
    std::memcpy(&grid[17], &indexByte, 4);
    grid[18] = ShoreSeconds(v);
    const uint32_t vessel = v.vessel ? 1u : 0u;
    std::memcpy(&grid[19], &vessel, 4);
    ShoreSwell(v, &grid[21]);
    SurfPatternFrame(list);
    // The surf (pt_ocean_surf.hlsl), once the coast map is made; round a ship at sea, its wake
    float hull[5]{};
    const bool hullMade = v.vessel && OceanVesselHull(&hull[0], &hull[2], hull[4]);
    surfShown = coastMade && Ocean::Surf() && (!v.vessel || hullMade) &&
        SurfFrame(list, v, camera, coastCorner, coastTexel, &grid[21], grid[18], v.vessel ? hull : nullptr);
    if (surfShown)
    {
        grid[24] = surfOrigin[0] * SurfCell;
        grid[25] = surfOrigin[1] * SurfCell;
        grid[26] = SurfCell;
    }
    list->SetComputeRootSignature(gridRS);
    list->SetComputeRoot32BitConstants(0, 28, grid, 0);
    list->SetComputeRootUnorderedAccessView(1, vertexArena);
    list->SetComputeRootUnorderedAccessView(2, indexArena);
    list->SetComputeRootDescriptorTable(3, GpuHandle(TextureBase + OceanWaveSlot));
    if (writeIndices)
    {
        list->SetPipelineState(indicesPSO);
        list->Dispatch((4 * OceanGridHalf * OceanGridHalf + 63) / 64, OceanGridLevels, 1);
    }
    list->SetPipelineState(verticesPSO);
    list->Dispatch((OceanGridSide * OceanGridSide + 63) / 64, OceanGridLevels, 1);
    UavBarrier(list);
    return true;
}

bool pt::bk::OceanSeabed(List* list, D3D12_GPU_VIRTUAL_ADDRESS vertexArena, uint32_t vertexByte, D3D12_GPU_VIRTUAL_ADDRESS indexArena,
    uint32_t indexByte, float corner[2], float& texel)
{
    if (!Ocean::On() || !seabedPSO || !seabedIndicesPSO || !textures[0][0] || !OceanCoastMade(corner, texel))
        return false;
    const Ocean::Values& v = Ocean::Level();
    float grid[28]{};
    grid[3] = v.levelGiven ? v.level : 0.0f;
    grid[12] = corner[0];
    grid[13] = corner[1];
    grid[14] = texel;
    grid[15] = 1.0f;
    std::memcpy(&grid[16], &vertexByte, 4);
    std::memcpy(&grid[17], &indexByte, 4);
    const uint32_t vessel = v.vessel ? 1u : 0u;
    std::memcpy(&grid[19], &vessel, 4);
    grid[20] = v.seabedDepth;
    list->SetComputeRootSignature(gridRS);
    list->SetComputeRoot32BitConstants(0, 28, grid, 0);
    list->SetComputeRootUnorderedAccessView(1, vertexArena);
    list->SetComputeRootUnorderedAccessView(2, indexArena);
    list->SetComputeRootDescriptorTable(3, GpuHandle(TextureBase + OceanWaveSlot));
    list->SetPipelineState(seabedIndicesPSO);
    list->Dispatch(((OceanSeabedSide - 1) * (OceanSeabedSide - 1) + 63) / 64, 1, 1);
    list->SetPipelineState(seabedPSO);
    list->Dispatch((OceanSeabedVertices + 63) / 64, 1, 1);
    UavBarrier(list);
    spdlog::info("PtOcean: the seabed of {} made ({} cells a side over the coast map, {:.0f} units deep outside it)",
        LevelSettings::Map(), OceanSeabedCells, v.seabedDepth);
    return true;
}

void pt::bk::OceanConstants(uint32_t record, uint32_t info[4], float lengths[4], float longest[4], float coast[4], float shape[4],
    float foam[4], float surfGrid[3], float drift[4])
{
    const bool on = record != ~0u && Ocean::On() && textures[0][0];
    info[0] = on ? record : ~0u;
    info[1] = OceanWaveSlot;
    info[2] = OceanCoastSlot;
    const Ocean::Values& v = Ocean::Level();
    const float seconds = ShoreSeconds(v);
    std::memcpy(&info[3], &seconds, 4);
    for (uint32_t c = 0; c < OceanCascades; ++c)
        lengths[c] = CascadeMetres[c] * Ocean::UnitsPerMetre;
    lengths[3] = v.levelGiven ? v.level : 0.0f;
    longest[0] = CascadeMetres[0] * Ocean::UnitsPerMetre;
    longest[1] = CascadeMetres[1] * Ocean::UnitsPerMetre / 6.0f;
    longest[2] = CascadeMetres[2] * Ocean::UnitsPerMetre / 6.0f;
    longest[3] = ShoalDepth;
    float corner[2]{};
    float texel = 0.0f;
    const bool made = OceanCoastMade(corner, texel);
    coast[0] = corner[0];
    coast[1] = corner[1];
    coast[2] = texel;
    coast[3] = made ? 1.0f : 0.0f;
    // How high the waves reach: about the significant height (and the swell's share of it), as the shell their reflected
    // light is looked for in (pt_water.hlsli WaterShell)
    shape[0] = 1.2f * SignificantHeight(v) * (1.0f + v.swell) * v.waveHeight * Ocean::UnitsPerMetre;
    ShoreSwell(v, &shape[1]);
    // and the swell's at the shore: grown by the shallowing up to a wave that breaks (pt_ocean_shore.hlsli)
    shape[0] += 2.0f * shape[1];
    // ...a ship's own waves and the water piled at its bow (pt_ocean_surf.hlsl WAKE_WAVES, WAKE_BOW_HIGH), and how far the
    // sea has moved past it, for the foam's pattern (units, wrapped where a float still holds a tenth of a unit)
    double moved[2];
    SeaDrift(v, moved);
    drift[0] = static_cast<float>(std::fmod(-moved[0] * Ocean::UnitsPerMetre, 1048576.0));
    drift[1] = static_cast<float>(std::fmod(-moved[1] * Ocean::UnitsPerMetre, 1048576.0));
    // ...and whether the level's own water keeps its own waves (a ship: what stands in its holds is no sea)
    drift[2] = v.vessel ? 1.0f : 0.0f;
    drift[3] = 0.0f;
    if (v.vessel)
        shape[0] += 330.0f * v.wake;
    // The foam: how much of it (OceanFoam), the folding of the open sea's surface where its whitecaps begin
    // (OceanWhitecaps: the surface's area shrunk to this share), the foam's brightness (OceanFoamColour)
    foam[0] = surfPatternMade && surf[SurfPatternTexture] ? v.foam : 0.0f;   // its pattern is what draws it
    foam[1] = v.whitecaps;
    foam[2] = v.foamColour * v.foamLight;
    foam[3] = 0.0f;
    const bool shown = on && surfShown && surf[0];
    surfGrid[0] = shown ? surfOrigin[0] * SurfCell : 0.0f;
    surfGrid[1] = shown ? surfOrigin[1] * SurfCell : 0.0f;
    surfGrid[2] = shown ? SurfCell : 0.0f;
}

# DX12 path tracing in EnhancedSCCT

## Architecture

Path Tracing is an opt-in DX12 renderer for the main gameplay view. The Advanced display page saves the setting in `EnhancedSCCT.ini`, and a restart selects the graphics device. With path tracing off at startup, the game uses its native D3D9 renderer.

The DX12 path runs inside the 32-bit Windows D3D9On12 runtime (with automatic `Direct3DCreate9On12Ex` standby fallback) on the same adapter as the game, paired with a zero-copy 64-bit companion process (`EnhancedSCCT_Reconstruct64.exe`) over DX12 shared handles (`ID3D12Resource` + `ID3D12Fence`) so native 64-bit reconstruction SDKs run directly on the GPU without CPU readbacks.

| Stage | Implementation |
| --- | --- |
| Select the device | `pt_device.cpp` creates the D3D12 device and direct queue and supplies them to D3D9On12. `hdr_msaa.cpp` bypasses redundant MSAA while path tracing is active so FSR/DLSS handles AA. |
| Capture the world | `pt_capture.cpp` reads camera transforms, vertex declarations, skinned bone palettes, and exact D3D9 SM3 UV transform matrices (`c16`/`c17`). `pt_material.cpp` extracts SM3 material states (`Base`, `Normal`, `SpecularMask`, `Environment`, `WaterLevel`, `HDRMask`). `pt_lights.cpp` collects EPP and lightmap level lights plus `ZoneInfo` ambient/fog/sky via Unreal object reflection. |
| Build the ray-tracing scene | `pt_backend_scene.cpp` gathers vertices and triangle indices, builds BLAS/TLAS, retains persistent world-space meshes for offscreen rays, and packs a 12×12×12 spatial light grid. |
| 4-pass PBR path tracer | `pt_primary.hlsl` (jittered primary ray, ray-cone LOD, normal maps, PBR roughness/wetness/metallic, `ApproximateBRDF` specular albedo, octahedral normals, 2.5D motion vectors), `pt_direct.hlsl` (16-candidate RIS + soft area-light shadow rays), `pt_indirect_diffuse.hlsl` (multi-bounce diffuse GI + RTAO + sky dome), and `pt_indirect_specular.hlsl` (Heitz 2018 GGX VNDF multi-bounce reflections). |
| Denoising & upscaling | `pt_reconstruct_client.cpp` + `src/reconstructor/main.cpp` (`EnhancedSCCT_Reconstruct64.exe`) dispatch **AMD FSR Ray Regeneration 1.2.1 + AMD FSR 4 / 3.1 Upscaler** (AMD FidelityFX SDK 2.4.0) on AMD GPUs and **NVIDIA DLSS Ray Reconstruction + DLSS** (NVIDIA Streamline SDK 2.14.16) on NVIDIA GPUs. |
| Composite | `composite.hlsl` blends reconstructed linear HDR into SCCT's scene colour target with distance fog, depth testing, linear-to-SCCT-HDR transfer (preserving bloom without double-darkening), and full Night/Thermal/EMF vision mode support. |

## Building

1. Regenerate 32-bit path tracing shaders: `tools\pathtracing\compile.bat`
2. Build the 64-bit reconstructor helper: `tools\pathtracing\build_reconstructor.bat` (outputs `bin\Release\EnhancedSCCT_Reconstruct64.exe`)
3. Build `EnhancedSCCT.vcxproj` (`Release | Win32`, outputs `bin\Release\EnhancedSCCT.asi`)
4. Deploy `EnhancedSCCT.asi`, `EnhancedSCCT_Reconstruct64.exe`, AMD FidelityFX x64 DLLs (`amd_fidelityfx_loader_dx12.dll`, `amd_fidelityfx_denoiser_dx12.dll`, `amd_fidelityfx_upscaler_dx12.dll`), and NVIDIA Streamline x64 DLLs (`sl.interposer.dll`, `sl.common.dll`, `sl.dlss.dll`, `sl.dlss_d.dll`, `nvngx_dlss.dll`, `nvngx_dlssd.dll`) into `System\plugins\`.

## Player settings

Open **Settings → Display → Advanced → Path Tracing**, apply, then restart.

| Graphics INI key | Default | Meaning |
| --- | --- | --- |
| `PathTracing` | `0` | Enable the DX12 path tracer at startup |
| `PathTracingBounces` | `2` | Indirect GI and reflection bounces (`1`–`4`) |
| `PathTracingSamples` | `1` | Samples per pixel per frame (`1`–`8`) |
| `PathTracingDenoiser` | `1` | Enable AMD FSR Ray Regeneration / NVIDIA DLSS Ray Reconstruction |
| `PathTracingUpscaler` | `auto` | Reconstruction backend: `auto`, `fsr`, or `dlss` |
| `PathTracingUpscaleQuality` | `quality` | Render scale: `native`, `quality`, `balanced`, `performance`, or `ultra_performance` |
| `PathTracingSharpness` | `0.25` | Post-upscale sharpening strength (`0.0`–`1.0`) |
| `PathTracingExposure` | `1.0` | Exposure multiplier |
| `PathTracingLightScale` | `1.0` | Level light intensity multiplier |
| `PathTracingDebugView` | `0` | `0` final, `1` albedo, `2` normals, `3` direct, `4` indirect GI/reflections, `5` split screen, `6` roughness/specular/metallic |

## Reproducing the gameplay check

Run `splintercell3.exe 01_lighthouse -playtimedemo=01_lighthouse.dem` (or replace `01_lighthouse` with `03_Bank`, `04_Penthouse`, or `05_Displace01`) from the installed game's `System` directory. Both `System\plugins\EnhancedSCCT.log` and `System\plugins\EnhancedSCCT_Reconstruct64.log` report device selection, active FSR/DLSS providers, scene statistics, and composite status. Setting `PathTracingDumpFrame = 120` under `[Graphics]` saves the 120th composite to `System\plugins\pt_frame.bmp`.

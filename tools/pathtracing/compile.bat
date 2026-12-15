@echo off
setlocal
cd /d "%~dp0"

python embed_sources.py
if errorlevel 1 exit /b 1

rem dxc from the newest Windows SDK; dxil.dll next to it signs the output
set DXC=
for /f "delims=" %%d in ('dir /b /ad /o-n "%ProgramFiles(x86)%\Windows Kits\10\bin\10.*"') do (
    if not defined DXC if exist "%ProgramFiles(x86)%\Windows Kits\10\bin\%%d\x64\dxc.exe" set "DXC=%ProgramFiles(x86)%\Windows Kits\10\bin\%%d\x64\dxc.exe"
)
if not defined DXC (
    echo dxc.exe not found: install the Windows SDK 10.0.20348 or later
    exit /b 1
)

set OUT=..\..\src\features\pathtracing\pt_shaders.h

call :compile cs_6_5 main   gather.hlsl               PtGatherCS           || exit /b 1
call :compile cs_6_5 ClearCS displace.hlsl          PtDisplaceClearCS    || exit /b 1
call :compile cs_6_5 InsertCS displace.hlsl         PtDisplaceInsertCS   || exit /b 1
call :compile cs_6_5 ClassifyCS displace.hlsl       PtDisplaceClassifyCS || exit /b 1
call :compile cs_6_5 CornersCS displace.hlsl        PtDisplaceCornersCS  || exit /b 1
call :compile cs_6_5 ScaleCS displace.hlsl          PtDisplaceScaleCS    || exit /b 1
call :compile cs_6_5 BoundsCS displace.hlsl         PtDisplaceBoundsCS   || exit /b 1
call :compile cs_6_5 LinkCS displace.hlsl           PtDisplaceLinkCS     || exit /b 1
call :compile cs_6_5 LinkClearCS displace.hlsl      PtDisplaceLinkClearCS || exit /b 1
call :compile cs_6_5 VerticesCS vg.hlsl            PtVgVerticesCS       || exit /b 1
call :compile cs_6_5 TrianglesCS vg.hlsl           PtVgTrianglesCS      || exit /b 1
call :compile cs_6_5 main   pt_primary.hlsl           PtPrimaryCS          || exit /b 1
rem The direct pass for the game's placed lights alone (common.hlsli PT_PLACED_LIGHTING), and below for the emissive
rem lighting's surface lights alone (PT_EMIT_SURFACE_LIGHTS): with the mode read at run time it spills registers on RDNA4
call :compile cs_6_5 main   pt_direct.hlsl            PtDirectCS             -DPT_PLACED_LIGHTING || exit /b 1
call :compile cs_6_5 main   pt_direct.hlsl            PtDirectEmitSurfaceCS  -DPT_EMIT_SURFACE_LIGHTS || exit /b 1
call :compile cs_6_5 CausticCS pt_direct.hlsl         PtDirectCausticCS    || exit /b 1
call :compile cs_6_5 EmitPickCS pt_direct.hlsl        PtDirectEmitPickCS   || exit /b 1
rem The direct pass for the emissive lighting alone (common.hlsli PT_EMIT_LIGHTING): its shadow rays search only their
rem surface's relief
call :compile cs_6_5 main   pt_direct.hlsl            PtDirectEmitCS         -DPT_EMIT_LIGHTING || exit /b 1
rem Variants for virtual geometry with no relief in its boxes (pt_shared.hlsli PT_NO_BOX_RELIEF): fewer registers
call :compile cs_6_5 main   pt_primary.hlsl           PtPrimaryNoBoxCS       -DPT_NO_BOX_RELIEF || exit /b 1
call :compile cs_6_5 main   pt_direct.hlsl            PtDirectNoBoxCS        -DPT_NO_BOX_RELIEF || exit /b 1
call :compile cs_6_5 CausticCS pt_direct.hlsl         PtDirectCausticNoBoxCS -DPT_NO_BOX_RELIEF || exit /b 1
call :compile cs_6_5 main   pt_indirect_diffuse.hlsl  PtIndirectDiffuseCS  || exit /b 1
call :compile cs_6_5 main   pt_indirect_specular.hlsl PtIndirectSpecularCS || exit /b 1
rem The reflection buffer (PathTracingDev.ReflectionBuffer): the mirror rays traced, then gathered over frames
call :compile cs_6_5 TraceCS pt_reflection.hlsl      PtReflectionTraceCS  || exit /b 1
call :compile cs_6_5 ResolveCS pt_reflection.hlsl    PtReflectionResolveCS || exit /b 1
call :compile cs_6_5 InjectCS pt_fog.hlsl             PtFogInjectCS        || exit /b 1
call :compile cs_6_5 IntegrateCS pt_fog.hlsl          PtFogIntegrateCS     || exit /b 1
call :compile cs_6_5 ScreenCS pt_fog.hlsl             PtFogScreenCS        || exit /b 1
call :compile cs_6_5 MediaCS pt_fog.hlsl              PtFogMediaCS         || exit /b 1
call :compile cs_6_5 MediaClearCS pt_fog.hlsl         PtFogMediaClearCS    || exit /b 1
call :compile cs_6_5 PlaneCS pt_water.hlsl            PtWaterPlaneCS       || exit /b 1
call :compile cs_6_5 MaskCS pt_water.hlsl             PtWaterMaskCS        || exit /b 1
call :compile cs_6_5 SimCS pt_water.hlsl              PtWaterSimCS         || exit /b 1
call :compile cs_6_5 SurfaceCS pt_water.hlsl          PtWaterSurfaceCS     || exit /b 1
call :compile cs_6_5 FlowCS pt_water.hlsl             PtWaterFlowCS        || exit /b 1
call :compile cs_6_5 ColumnCS pt_ocean.hlsl          PtOceanColumnCS      || exit /b 1
call :compile cs_6_5 SealCS pt_ocean.hlsl            PtOceanSealCS        || exit /b 1
call :compile cs_6_5 ShelterCS pt_ocean.hlsl         PtOceanShelterCS     || exit /b 1
call :compile cs_6_5 JumpCS pt_ocean.hlsl            PtOceanJumpCS        || exit /b 1
call :compile cs_6_5 ShoreCS pt_ocean.hlsl           PtOceanShoreCS       || exit /b 1
call :compile cs_6_5 InitCS pt_ocean_fft.hlsl        PtOceanFftInitCS     || exit /b 1
call :compile cs_6_5 SpectrumCS pt_ocean_fft.hlsl    PtOceanFftSpectrumCS || exit /b 1
call :compile cs_6_5 FftCS pt_ocean_fft.hlsl         PtOceanFftCS         || exit /b 1
call :compile cs_6_5 ResolveCS pt_ocean_fft.hlsl     PtOceanFftResolveCS  || exit /b 1
call :compile cs_6_5 VerticesCS pt_ocean_grid.hlsl   PtOceanGridVerticesCS || exit /b 1
call :compile cs_6_5 IndicesCS pt_ocean_grid.hlsl    PtOceanGridIndicesCS || exit /b 1
call :compile cs_6_5 SeabedCS pt_ocean_grid.hlsl     PtOceanGridSeabedCS || exit /b 1
call :compile cs_6_5 SeabedIndicesCS pt_ocean_grid.hlsl PtOceanGridSeabedIndicesCS || exit /b 1
call :compile cs_6_5 VelocityCS pt_ocean_surf.hlsl   PtOceanSurfVelocityCS || exit /b 1
call :compile cs_6_5 HeightCS pt_ocean_surf.hlsl     PtOceanSurfHeightCS  || exit /b 1
call :compile cs_6_5 ResolveCS pt_ocean_surf.hlsl    PtOceanSurfResolveCS || exit /b 1
call :compile cs_6_5 PatternCS pt_ocean_surf.hlsl    PtOceanSurfPatternCS || exit /b 1
call :compile cs_6_5 WakeCS pt_ocean_surf.hlsl       PtOceanSurfWakeCS    || exit /b 1
call :compile cs_6_5 WakeResolveCS pt_ocean_surf.hlsl PtOceanSurfWakeResolveCS || exit /b 1
call :compile cs_6_5 TrianglesCS pt_emitters.hlsl     PtEmitTrianglesCS    || exit /b 1
call :compile cs_6_5 ScanCS pt_emitters.hlsl          PtEmitScanCS         || exit /b 1
call :compile cs_6_5 WriteCS pt_emitters.hlsl         PtEmitWriteCS        || exit /b 1
call :compile cs_6_5 ClustersCS pt_emitters.hlsl      PtEmitClustersCS     || exit /b 1
call :compile cs_6_5 GridCS pt_emitters.hlsl          PtEmitGridCS         || exit /b 1
call :compile cs_6_5 SummaryCS pt_emitters.hlsl       PtEmitSummaryCS      || exit /b 1
call :compile cs_6_5 GameMapCS pt_sky.hlsl            PtSkyGameMapCS       || exit /b 1
call :compile cs_6_5 StatsCS pt_sky.hlsl              PtSkyStatsCS         || exit /b 1
call :compile cs_6_5 MapCS  pt_sky.hlsl               PtSkyMapCS           || exit /b 1
call :compile cs_6_5 ViewCS pt_sky.hlsl               PtSkyViewCS          || exit /b 1
call :compile cs_6_5 StormMapCS pt_storm_sky.hlsl     PtStormSkyMapCS      || exit /b 1
call :compile cs_6_5 StormViewCS pt_storm_sky.hlsl    PtStormSkyViewCS     || exit /b 1
call :compile cs_6_5 StormFlashCS pt_storm_sky.hlsl   PtStormFlashCS      || exit /b 1
rem The game's own frame as the reconstructor's input (PathTracingDev.RasterThroughSidecar)
call :compile cs_6_5 InputCS raster_input.hlsl        PtRasterInputCS      || exit /b 1
call :compile vs_6_0 VSMain composite.hlsl            PtCompositeVS        || exit /b 1
call :compile ps_6_0 PSMain composite.hlsl            PtCompositePS        || exit /b 1

(
    echo #pragma once
    echo.
    echo // Generated by tools\pathtracing\compile.bat - do not edit
    echo.
    type PtGatherCS.tmp PtDisplaceClearCS.tmp PtDisplaceInsertCS.tmp PtDisplaceClassifyCS.tmp PtDisplaceCornersCS.tmp PtDisplaceScaleCS.tmp PtDisplaceBoundsCS.tmp PtDisplaceLinkCS.tmp PtDisplaceLinkClearCS.tmp PtVgVerticesCS.tmp PtVgTrianglesCS.tmp PtPrimaryCS.tmp PtDirectCS.tmp PtDirectCausticCS.tmp PtDirectEmitPickCS.tmp PtDirectEmitCS.tmp PtDirectEmitSurfaceCS.tmp PtPrimaryNoBoxCS.tmp PtDirectNoBoxCS.tmp PtDirectCausticNoBoxCS.tmp PtIndirectDiffuseCS.tmp PtIndirectSpecularCS.tmp PtReflectionTraceCS.tmp PtReflectionResolveCS.tmp PtFogInjectCS.tmp PtFogIntegrateCS.tmp PtFogScreenCS.tmp PtFogMediaCS.tmp PtFogMediaClearCS.tmp PtWaterPlaneCS.tmp PtWaterMaskCS.tmp PtWaterSimCS.tmp PtWaterSurfaceCS.tmp PtWaterFlowCS.tmp PtOceanColumnCS.tmp PtOceanSealCS.tmp PtOceanShelterCS.tmp PtOceanJumpCS.tmp PtOceanShoreCS.tmp PtOceanFftInitCS.tmp PtOceanFftSpectrumCS.tmp PtOceanFftCS.tmp PtOceanFftResolveCS.tmp PtOceanGridVerticesCS.tmp PtOceanGridIndicesCS.tmp PtOceanGridSeabedCS.tmp PtOceanGridSeabedIndicesCS.tmp PtOceanSurfVelocityCS.tmp PtOceanSurfHeightCS.tmp PtOceanSurfResolveCS.tmp PtOceanSurfPatternCS.tmp PtOceanSurfWakeCS.tmp PtOceanSurfWakeResolveCS.tmp PtEmitTrianglesCS.tmp PtEmitScanCS.tmp PtEmitWriteCS.tmp PtEmitClustersCS.tmp PtEmitGridCS.tmp PtEmitSummaryCS.tmp PtSkyGameMapCS.tmp PtSkyStatsCS.tmp PtSkyMapCS.tmp PtSkyViewCS.tmp PtStormSkyMapCS.tmp PtStormSkyViewCS.tmp PtRasterInputCS.tmp PtCompositeVS.tmp PtCompositePS.tmp
) > "%OUT%"
type PtStormFlashCS.tmp >> "%OUT%"
del *.tmp
echo Wrote %OUT%

rem D3D9 shaders for pt::Raster, with fxc from the same SDK
set "FXC=%DXC:dxc.exe=fxc.exe%"
set RASTER_OUT=..\..\src\features\pathtracing\pt_raster_shaders.h
"%FXC%" /nologo /T ps_3_0 /E main /O3 /Fh RasterSurfacePS.tmp /Vn RasterSurfacePS raster_surface.hlsl || exit /b 1
"%FXC%" /nologo /T ps_3_0 /E main /O3 /Fh RasterFalloffPS.tmp /Vn RasterFalloffPS raster_falloff.hlsl || exit /b 1
"%FXC%" /nologo /T ps_3_0 /E main /O3 /Fh RasterReflectionPS.tmp /Vn RasterReflectionPS raster_reflection.hlsl || exit /b 1
(
    echo #pragma once
    echo.
    echo // Generated by tools\pathtracing\compile.bat - do not edit
    echo.
    type RasterSurfacePS.tmp
    type RasterFalloffPS.tmp
    type RasterReflectionPS.tmp
) > "%RASTER_OUT%"
del *.tmp
echo Wrote %RASTER_OUT%
set HDR_OUT=..\..\src\features\pathtracing\pt_hdr_shaders.h
"%FXC%" /nologo /T vs_3_0 /E VSMain /O3 /Fh HdrOutputVS.tmp /Vn HdrOutputVS hdr_output.hlsl || exit /b 1
"%FXC%" /nologo /T ps_3_0 /E PSMain /O3 /Fh HdrOutputPS.tmp /Vn HdrOutputPS hdr_output.hlsl || exit /b 1
(
    echo #pragma once
    echo.
    echo // Generated by tools\pathtracing\compile.bat - do not edit
    echo.
    type HdrOutputVS.tmp
    type HdrOutputPS.tmp
) > "%HDR_OUT%"
del *.tmp
echo Wrote %HDR_OUT%
exit /b 0

:compile
"%DXC%" -nologo -T %1 -E %2 -O3 -HV 2021 -Qstrip_debug -Qstrip_reflect -Fh %4.tmp -Vn %4 %5 %3
exit /b %errorlevel%

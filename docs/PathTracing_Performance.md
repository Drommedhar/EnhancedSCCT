# Path tracing performance sheet

Measured 2026-12-13 with `test_saves/tools/bench_demo.ps1`. Raw results (logs, fps graphs, the ini of each run, bench.csv):
`test_saves/runs/bench_20261213/` and `test_saves/runs/bench_20261213_match/`.

## Setup

| | |
|---|---|
| Machine | AMD Ryzen 9 9950X3D, AMD Radeon RX 9070 XT (driver 32.0.32029.2010), 32 GB |
| Resolution | 2560x1440 fullscreen (from SplinterCell3.ini), no frame cap (a timedemo skips the game's frame wait), no VSync |
| Demo | `01_lighthouse_full.dem`: a run through the lighthouse level recorded 2026-12-13, 8700 frames, 158 s of game time (see docs/PathTracing.md, timedemo section) |
| Runs | 3 per configuration; the game's own measurement (TimeDemoResult.xls) and its fps graph (`-dumpgraph`, 843 samples along the demo) |
| Path tracing settings | the user's ini, except as listed: Relief = triangles, Bounces = 4, SamplesPerPixel = 1, Denoiser = 1, PhysicalSky = 0 |

The three runs of each configuration agree within 0.5 fps, and Sam's path in them is identical (`[General] TimeDemoTrace`).

## Configurations

| Name | What it measures | Keys set for the run |
|---|---|---|
| raster | the Enhanced settings at their highest, no path tracing | PathTracing.Enabled = 0, Graphics.SMAA = 1, TurnOffDistanceScale = 8; SM3, 16384 shadow buffer, SM3 soft shadows (MSAA: see the caveats) |
| rastermatch | raster at the game settings path tracing forces | as raster, but SMAA = 0 and in SplinterCell3.ini AntiAliasing = 0, ShadowQuality = 0, UseHWShadowMapping = False (pathtracing.cpp ForcedSettings) |
| sidecar | the 64-bit sidecar alone: nothing traced, the game's own image through FSR at native resolution and back | PathTracing.Enabled = 1, UpscalerQuality = native, Denoiser = 0, PathTracingDev.RasterThroughSidecar = 1, SMAA = 0 |
| placed | path tracing, the game's placed lights | Enabled = 1, UpscalerQuality = native, LightingMode = placed, TracedLightLevel = 0 (FSR Ray Regeneration 1.2.1 + FSR 4.1.2) |
| emissive | path tracing, emissive lighting | Enabled = 1, UpscalerQuality = native, LightingMode = emissive, TracedLightLevel = 1 |

## Results: the whole demo

Mean of 3 runs. Average is the game's own (frames / time); the lows are percentiles of the graph's samples.

| Config | Average fps | Frame time | Median fps | 1% low | 5% low |
|---|---:|---:|---:|---:|---:|
| raster | 215.9 | 4.63 ms | 217.5 | 132.9 | 153.3 |
| rastermatch | 227.4 | 4.40 ms | 229.2 | 137.0 | 159.0 |
| sidecar | 209.4 | 4.78 ms | 212.8 | 133.2 | 144.6 |
| placed | 25.1 | 39.9 ms | 25.8 | 19.1 | 19.8 |
| emissive | 23.3 | 42.9 ms | 24.2 | 14.8 | 16.7 |

## Results: the part every configuration plays the same way

Since 2026-12-14 the traced light level is not handed to the game while a timedemo plays (`PathTracingDev.TimeDemoLightLevel`,
docs/PathTracing.md): the emissive configuration now plays the same path as the others, to the unit against the placed
run over all 8700 frames (`test_saves/runs/bench_emissive_sync_20261214/`: 22.3 fps average, with the ocean, which the
tables here predate). The numbers below are from before that: emissive on its own path from frame 5200.

Emissive lighting sets how visible Sam is to the guards from the traced light (the traced light level), so the guards
react differently and from frame 5200 (about 94 s) Sam's path in it leaves the others' (by up to 4300 units at the
end). The other configurations stay within 31 units of the raster run all the way. This table covers frames 0 to 5100
of all of them (graph samples 5 to 494, after the load). Harmonic mean of the samples, so the average frame time.

| Config | Average fps | Frame time | Median fps | 1% low | 5% low |
|---|---:|---:|---:|---:|---:|
| raster | 223.6 | 4.47 ms | 220.7 | 147.0 | 154.2 |
| rastermatch | 235.9 | 4.24 ms | 232.3 | 152.5 | 160.0 |
| sidecar | 240.2 | 4.16 ms | 253.1 | 138.2 | 163.6 |
| placed | 24.1 | 41.5 ms | 24.2 | 19.0 | 19.5 |
| emissive | 23.6 | 42.4 ms | 24.6 | 14.3 | 15.9 |

The rest of the demo (frames 5100 to 8700, the fort): raster 4.84 ms, rastermatch 4.61 ms, sidecar 5.64 ms, placed
37.8 ms; emissive 43.7 ms on its own path.

## Reading it

- **The sidecar costs about 0.4 ms a frame over the run** (sidecar 4.78 ms against rastermatch 4.40 ms: the same game
  settings without it). Its cost depends on the scene: it is slightly faster in the first part (4.16 against 4.24 ms),
  1 ms slower in the fort (5.64 against 4.61 ms), and on the lightest frames, the highest fps of each run, it caps the
  rate near 380 fps against 660 (about 1.1 ms fixed per frame). It includes D3D9On12 (the game's D3D9 translated to
  D3D12, which path tracing needs), the input pass, the handover to the 64-bit process and back, FSR 4 at native
  resolution and the composite.
- **Against the Enhanced settings at their highest the sidecar is about as fast** (4.78 against 4.63 ms): FSR native
  anti-aliasing in place of SMAA, and the cheaper shadows path tracing sets.
- **Path tracing costs about 35 ms a frame at native 2560x1440** (placed 39.9 ms against sidecar 4.78 ms), about 8.5x
  the raster frame. Emissive lighting adds about 1 ms on the shared part (42.4 against 41.5 ms) and has clearly lower
  lows (1% low 14.3 against 19.0 fps).
- **One hitch in every configuration that runs on D3D12**: at sample 86 (about frame 890, 16 s in) the sidecar drops to
  22 fps, placed and emissive to 6 fps, in all three runs at the same place. The raster configurations have none there.
  Not yet looked into.

## Caveats

- In a timedemo the game loads no profile: the game's own options come from SplinterCell3.ini, the mod's from
  EnhancedSCCT.ini.
- **No MSAA in either raster configuration.** The log shows the back buffer at 8x in both (also with AntiAliasing = 0 in
  rastermatch), but HdrMsaa did not take its HDR path ("HDR path not selected (tier 1 ...)" when the device was made),
  so the HDR scene itself was not multisampled; the anti-aliasing in raster is SMAA. Normal play, where the profile's
  settings are applied, may multisample the scene and cost more than these raster numbers. Not checked.
- Path tracing writes its forced settings into SplinterCell3.ini at start, and the next start without it puts the
  player's back (pathtracing.cpp). The sidecar's game image therefore uses those settings too (no MSAA; its shadow
  buffer stays at 512, where the raster runs used 16384 and SM3 soft shadows), which is why rastermatch is the
  comparison for the sidecar's own cost.
- The sidecar mode gives FSR motion vectors from the camera alone (moving objects have none) and no jitter (the
  game's projection has none): its anti-aliasing is weaker than FSR's in the traced image, but the work is the same.
- All runs are at native resolution (UpscalerQuality = native). Upscaled path tracing (quality, balanced) is not in
  this sheet.

## Running it again

```
powershell -File test_saves\tools\bench_demo.ps1 -Repeat 3
powershell -File test_saves\tools\bench_demo.ps1 -Only rastermatch,sidecar -Repeat 3
```

The script backs up EnhancedSCCT.ini and SplinterCell3.ini and puts them back after the runs, copies the built asi
into the game, and writes the table to `test_saves\runs\bench_<date>\bench.csv`. Compare `TimeDemoTrace` lines
between the configurations' logs to check that they played the same path.

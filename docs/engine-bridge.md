# Optional Engine Bridge

See the [Lighthouse example](../tools/engine_bridge/README.md) for setup and mapping. The adapter ships off. Only an enabled configuration installs a RenderLevel hook, creates a worker or opens a diagnostics file. The ASI vendors the v1 Windows wire transport and packed C ABI from EnhancedSCCTEngine main at 787e7a3. It has no engine checkout, editor, SDK or renderer dependency at build time.

## State and limits

The bridge optionally advertises the render device's top-level D3D9 presentation window in the first snapshot and on changes. It reads the swap-chain presentation parameters and uses the device creation focus window when necessary. A compatible runtime follows that window with `--borderless --follow-device-window` and validates the window against the producer process before attaching.

The outer main-viewport RenderLevel call reads the view before drawing, skips nested views and calls the original renderer unconditionally. The hook reads the controller’s pawn and the live ULevel actor array. It resolves Actor.Rotation and bHidden from UE field metadata. A guarded walk rejects invalid pointers during transitions. The controlled pawn comes first, then up to 31 other live Pawn or Mover descendants within 6,000 units of the camera in level order. Duplicate names share an ID and only the first is used. Visibility means the actor’s hidden flag permits drawing. It does not predict frustum culling or occlusion.

A single nonblocking lock attempt replaces a fixed-size mailbox. The game never waits for the worker or receiver. Only copied values cross the thread boundary. The worker polls the receiver’s named mutex, creates the mapping, sends HELLO, validates ACK and waits for SNAPSHOT_REQUEST. Snapshots bind the scene, bind IDs to visual nodes, spawn entities and send their poses. Changes in membership or a snapshot request cause a new full snapshot. Other frames refresh transforms, visibility, camera and ambient light. FRAME_END carries QPC. The worker coalesces while the ring contains updates, so every submitted frame fits even at the actor cap. Frame IDs can skip. A 50 ms timed wait lets heartbeats continue during loads or pauses. Process exit closes the channel. The worker observes receiver disappearance, closes its mapping and negotiates again on restart.

The runtime v1 receiver retires the producer’s process creation time on protocol rejection or heartbeat timeout. Restart the receiver after correcting such a fault. A restart so fast the worker never observes the mutex disappear may also need another restart. There is no receiver generation ID in v1. Menus without a player produce no new poses. The receiver can hold the last frame.

UE row-vector view columns 2 and 1 supply forward and up, including roll. For a D3D perspective matrix P, vertical FOV is 2 atan(P34/P22) radians. Near and far in Unreal units are −P43/P33 and −P43/(P33−P34) with one-based indices. A non-finite far extent uses a finite 1,048,576-unit cap. A rotator turn is 65,536 units. Actor rotation and translation form a row-vector 4×3 affine transform. HELLO declares left-handed Z-up and the mapped metres per unit. The runtime swaps Y and Z, conjugates the rotation and scales positions and distances. Local mesh vertices are already in metres.

The player’s existing LuminosityFactor divided by 255 gives a coarse white ambient intensity clamped to [0,1]. It is a proxy for local brightness. No light extraction, skeletal animation, world geometry, HUD, input or gameplay writes are involved. Collision, navigation, triggers and stock drawing stay in the game.

## Verification on 2026-12-15

Steam x86 game at 1024×768 windowed, Lighthouse timedemo, x64 runtime at 640×480 client, alignment on, one native sample per committed frame. AMD Radeon RX 9070 XT, driver 32.0.32029.2010. The demo has a 4:3 projection and runs faster than real time. The mod FPS setting was 60. The observed timedemo cadence was much faster. These results cover a short diagnostic run with concurrent desktop activity.

| Measurement | Result |
| --- | --- |
| Observed game captures / runtime frames | 5,870 / 516, with 260 before shutdown and 256 after restart |
| Actors per capture | 8–18 including one consistent player ID, other pawns and a mover |
| In-view player origins compared | 225 |
| Floating-point error, median / max | 0.00020 / 0.00080 px |
| Rounded overlay error, median / max | 0.393 / 0.666 px |
| Publish to Present return, median / p99 | 32.07 / 90.11 ms |
| Worst observed game render interval within ±500 ms of kill | 3.08 ms, below a 50 ms hitch threshold |
| Receiver launch request to first new present | 313 ms |

For each presented ID, the analyzer multiplies the original player position by the game’s world-to-view and view-to-clip matrices, divides by W and scales to the runtime viewport. Independently it projects the transmitted transform origin using the runtime alignment math and camera basis, then rounds to pixels. Only visible origins in front of the camera and inside the image count. The overlay displays boxes, without a dedicated origin marker. As a visual check, all eight predicted corners of the transformed proxy’s world-space bounding box for frame 983 landed on yellow pixels in the recorded runtime window. This is a best-match check against a screenshot without a frame ID. Origin errors are numeric comparisons, not pixel readbacks.

Latency uses all 516 runtime log entries, including startup and reconnect, with nearest-rank p99. It excludes capture-to-worker delay, scan-out and display response. The longest sample was 282.12 ms. An earlier repeat measured 32.06 / 46.94 ms over 512 frames. Tail latency varies in these short runs. This is an integration check with no image quality or performance superiority claim.

At 4.52 s after the interaction-view log marker the harness killed only its runtime. The game continued through 1,017 observed captures during the gap. It launched the receiver again about 2.09 s later. The restarted receiver logged handshake and connected, presenting a fresh snapshot at game frame 3,483. Diagnostic intervals are measured with QPC at outer render entry. The trace is sampled by the worker, so a busy worker can miss an interval.

| Process and mode | Peak sampled private MiB | Peak sampled working set MiB |
| --- | ---: | ---: |
| splintercell3.exe disabled | 281.05 | 270.81 |
| splintercell3.exe enabled with diagnostics | 280.22 | 270.71 |
| EnhancedRuntime.exe enabled | 86.04 | 67.45 |

Game samples use Process.PrivateMemorySize64 and WorkingSet64 roughly every 100 ms during seconds 1–11 after the level marker. Runtime values are maxima over both processes’ per-present samples. No runtime was launched for the disabled baseline. These figures exclude dedicated video memory. Sub-MiB differences are within run-to-run variation. There is no evidence of game asset unloading.

The normal game window showed the HUD, night vision and gauge overlays. The separate runtime showed rigid proxies, a grid and yellow alignment boxes. A separate Lighthouse briefing run showed the original menu and no game frames on the receiver. The disabled run reached the same interaction and night-vision markers with no worker trace. Both modes logged the existing HitTest pattern failure. No controller, menu interaction or other map was tested.

### Repeat the tests

Use an isolated installation and disposable profile. The PowerShell 7 harness assumes deployment is complete and leaves deployment and restoration to the test owner. It terminates the child game and its own receiver in a finally block. Use a fresh output directory per invocation. The capture option briefly raises test windows and requires Python with Pillow. The analysis also needs NumPy.

```powershell
$tools = ".\tools\engine_bridge"
# Set the disposable game configuration to 1024×768 windowed with intros and loading videos off.
# First run with Enabled=0 and Diagnostics=0.
& "$tools\run_lighthouse.ps1" -System $system -Output "$results\off" -Capture
# Then run with Enabled=1 and Diagnostics=1. Use the channel configured in the ASI.
& "$tools\run_lighthouse.ps1" -System $system -Output "$results\on" -Runtime $runtime -Capture
& "$tools\run_lighthouse.ps1" -System $system -Output "$results\menu" -Runtime $runtime -Capture -MenuOnly
python "$tools\analyze.py" "$results\on" "$results\off"
```

The diagnostic columns are tick ms, game frame ID, sent at first observation, actor count, player ID, player XYZ, row-major view and projection matrices, camera position, forward, up, vertical FOV, visibility, render interval ms, ambient, player affine matrix and remaining pairs of actor ID and role (2 pawn, 3 mover). Use runtime frame IDs to identify actual presentations.

### Build and test record

- Engine 865c369 full build and hidden GPU verification passed. Standalone scene smoke produced runtime.ppm. After the main merge, rebuilt at 787e7a3. Full build, tests/verify.py including material edit, save, reopen, graph UI, runtime comparison, FSR and output switching passed. The updated Lighthouse scene passed standalone --test at one sample. Synthetic headless playback rendered 24/24 frames at 192×128. Standalone checks used no game process or producer. The game remained installed on the host, so a physically game-free machine was not verified.
- Release|x86 was rejected by the solution. Release|Win32 initially lacked the ignored SDL3 headers. Copied the existing local SDL3 dependency and built successfully. All subsequent incremental Release|Win32 builds succeeded. Existing warnings included SDK text encoding, character narrowing and the unused GameInput delay-load option.
- Game runs 1 and 2 reached handshake only. The diagnostic rebuild exposed an incorrect level lookup. Run 3 presented and reconnected using GEngine’s actual ULevel and the 16-bit property offset. Run 4 verified additional actors and brightness. Its runtime screenshot was occluded. Run 5 captured both windows, run 6 checked disabled mode, and run 7 verified the higher exposure scene. After making diagnostic flushing explicit, run 8 checked briefing UI, run 9 measured live disconnect and recovery, and run 10 measured the disabled baseline. No bank demo was used.
- Before deployment a separate local snapshot backed up every file, verified backup hashes and recorded paths, sizes, nanosecond mtimes and SHA-256 for 834 game files and 11 ProgramData files. The original ProgramData tree was parked intact and a disposable copy was used during each run. Tests used the local Enhanced SCCT v1.0 release loader and audio libraries, repository data/System and the branch ASI only in System/plugins. No executable modification or large-address-aware patch was made. Every run restored the original tree and compared all 876 file and directory records, including profiles and saves. Every comparison matched.

### Static checks

Aislop 0.18.0 scored the changes against main **100/100** with no diagnostics. The whole repository scored **79/100**. Every finding was in a pre-existing, untouched file. The four errors concern two Opus profiling macros, an empty logging catch and a false positive on the Steamworks comment describing callback exceptions. The 19 auto-fixable warnings concern existing comments. The coordinator kept that baseline outside this integration branch. No rules or thresholds were changed.

The three vendored files match the engine main checkout byte for byte. DUMPBIN confirmed the ASI is x86 and neither standalone executable imports a game or Steam DLL. After all ten game restores, another independent snapshot check matched all 876 entries. With the game stopped, the hidden GPU suite, standalone Lighthouse scene smoke and 24-frame synthetic playback all passed again.

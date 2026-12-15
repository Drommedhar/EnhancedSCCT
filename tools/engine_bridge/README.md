# Lighthouse simulation bridge

This example drives a separate Enhanced Runtime window with the game’s camera and rigid proxies. The GLB and EE1 scene come entirely from `generate.py`. Regenerate them with `python tools/engine_bridge/generate.py`. No level export, game textures or game data are required for editing the scene.

## Live run

1. Build the mod on Windows with the usual x86 dependencies, including the ignored SDL3 headers and static library. Run `git submodule update --init --recursive` and `msbuild EnhancedSCCT.slnx /p:Configuration=Release /p:Platform=Win32`.
2. Install Enhanced SCCT as described in the [mod README](../../README.md). Back up your game and profiles first. With the loader in System, put `bin/Release/EnhancedSCCT.asi`, the updated `data/System/plugins/EnhancedSCCT.ini` and a copy of `lighthouse.ini` in **System/plugins**. Keep the GLB and EESCENE together here.
3. In the plugins copy of EnhancedSCCT.ini set the following values. The shipped default is off.

   ```ini
   [EngineBridge]
   Enabled = 1
   Channel = EnhancedEngine
   MappingFile = lighthouse.ini
   Diagnostics = 0
   ```

4. From the mod repository root, start the live receiver. Set `$engine` to your engine checkout (the mod's parent folder when it is the engine's `mod\EnhancedSCCT` submodule).

   ```powershell
   $engine = Resolve-Path ..\..
   & "$engine\build\EnhancedRuntime.exe" --bridge EnhancedEngine --sim-root "$PWD\tools\engine_bridge" --alignment
   ```

5. Launch the game and enter Lighthouse. The scene filename travels in the initial snapshot. The receiver resolves it below `--sim-root`. Match the runtime client aspect ratio to the game projection. The windowed runtime takes outer window dimensions. The Lighthouse timedemo uses 4:3. The briefing sends no poses. Close and reopen the runtime to reconnect. Disable the bridge and restart the game to remove the hook.

Use one producer and receiver per channel in the same Windows logon. Only use trusted local scenes. This example binds one configured scene regardless of map. To edit without a producer, open `lighthouse.eescene` in EnhancedEditor. The three template nodes are arranged beside the grid in the authored preview. The runtime replaces bound nodes with instances using their local pivots. Unbound nodes stay at their authored positions.

## Mapping

`MappingFile` resolves relative to the ASI. Under `[Scene]`, `File` is relative to the runtime asset root. The example uses 0.019 metres per Unreal unit as a working scale, with a flat two-metre grid around the opening area. It makes no claim to surveyed terrain or character dimensions.

Under `[Visuals]`, decimal simulation IDs override the required Player, Pawn and Mover role defaults. Values are unique, case-sensitive GLB mesh node names. Multiple IDs can use one node. The example includes the observed Lighthouse player ID. IDs use unsigned 64-bit FNV-1a of the actor’s ANSI object name, excluding the terminator. They are scoped to one map. Dynamically assigned names can change across different spawn orders.

Set `Diagnostics = 1` for local tests only. The worker overwrites `System/plugins/EngineBridge.csv` at startup and flushes each observed capture. This can grow rapidly. See [measurements and harness instructions](../../docs/engine-bridge.md).

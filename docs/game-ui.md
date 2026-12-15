# Optional game UI presenter

## Setup

Build Release Win32 as for the [engine bridge](engine-bridge.md). Use a matched runtime
built from the engine's eng/gameui branch. Install EnhancedSCCT.asi and EnhancedSCCT.ini
under System\plugins. Keep the mod's Enhanced data in System\Enhanced.

```ini
[EngineBridge]
GameUI = 1
Channel = EnhancedEngine
```

GameUI defaults to zero. Enabled controls the separate simulation scene stream and may
stay zero. No scene mapping is needed. Start EnhancedRuntime.exe with
`--game-ui EnhancedEngine` before starting the game in windowed or borderless mode.
Use the same channel on both sides. Start Lighthouse from System with
`splintercell3.exe 01_lighthouse -windowed`.

The runtime follows the game client. Use Tab to change the briefing speaker, the wheel
to scroll, Space to pause or resume video, 1–3 to select and Enter to confirm.
Click targets cover the transcript, video, loadout rows and confirmation strip.
Escape cancels presentation. Return GameUI to zero and restart the game to disable it.

## Data flow

GameUI installs its load and present hooks only when enabled.
The ASI vendors src/vendor/enhanced_engine/gamelink and the packed protocol from the engine.
The worker owns the Phase 5 transport under a separate UI channel. It checks the receiver
process and heartbeat independently of the loading game thread. No game pointers cross
the link other than the HWND value. The presenter receives copied strings and pixels.
A new connection can join the next eligible load.

The Steam Win32 LoadMap entry provides the normalized map name. The adapter checks for a
solo briefing in Enhanced\Data\Maps, enumerates supported loadout sections and reads the
localized title, briefing lines and row labels with the game's localization function.
Progress reports map entry, world package work, mission options, menu setup and LoadMap
exit. Stages are equally weighted. They are not byte counts.

The media thread reads the map icon and portraits from the installed dynamic-pc.umd
directory and decodes DDS with Windows Imaging Component. The already loaded binkw32.dll
decodes the map intro from Data\Videos. The current slots support six images and video
up to 640×480 pixels. Media failures leave the text and selection usable. No extraction
or game assets are required in either source checkout.

## Applying the choice

The game keeps its loading and briefing pages. A shown presenter can advance an armed
loading prompt via its normal event. The existing briefing tick checks for a live,
active page and issues the normal LOADOUT click only after a confirmed choice and
successful level load. The loadout's return pointer must identify that briefing.
The mod checks the solo menu mode, difficulty, available types and mission manager.
When the selected row changes it invokes the same inventory refresh as the native list.
Only a matching manager type allows the normal acceptance function to run. No custom
save file fields or inventory patches are used. Present calls drive the handover.

A missing receiver, unmatched hook signature, unsupported map, save restore, timedemo,
exclusive fullscreen or co-op keeps the stock path. Elite falls back at the briefing.
A lost process, timeout, invalid state or Escape discards pending choices. The game
never waits on an IPC response. The worker drops silent peers after 1.5 seconds.
A missing SHOWN acknowledgement has a two-second deadline. Present callbacks also
cancel after 60 seconds without LoadMap exit, five seconds without a briefing after
exit or two seconds after confirmation if the stock page cannot apply the choice.
There is no deadline for a responsive presenter while the user reads the briefing. The main menu, HUD and in-game menus remain native.

## Verification status

Release Win32 build passed with the existing GameInput delay-load linker warning. The change scan against 3ef4b44 scored 100/100 with zero diagnostics. An offline Win32 media probe against a backup
decoded the Lighthouse map icon, five portraits and changing intro frames. The engine's
fake producer tests passed without any game data, including resize, focus, crash and reconnect. Live game timing and save persistence
are pending. See docs/gameui.md in the engine checkout for the wire contract and tests.

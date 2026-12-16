# Optional game UI presenter

## State

The presenter reads the native menu cursor and uses the same visibility
decision as Magma. Mode, Solo and pause snapshots carry native controls,
including action buttons and the active controller prompt labels. Load, Save
and Missions preserve the native preview and mission details.
Save Game takes timestamps from the second native list column and sends
the selection state with both fields.

Music List uses the native two-column formatter for mission and track names.

Path tracing persists [PathTracing] Enabled in the plugins copy of
EnhancedSCCT.ini. Startup configures the game's renderer and reads that
value before installing the tracing device. EnhancedSCCT_PathTracing.ini
holds per-map tracing values. The saved renderer selection is shown in
Graphics with its restart timing. The first-use notice and renderer-file
prompt use the active settings controller, including from the Solo and
pause menus.

Quick inventory and interactions (2026-12-16)

The presenter leaves both quick inventory pages native. Ctrl and the
right stick button retain the game's cursor targets, icon layout, counts,
attachment navigation and release handling. On Lighthouse both held
pages advanced level time at normal speed with input depth one.
The presenter resumes when the page closes. The old inventory rendering
path remains for compatibility with earlier producers.

Short D-pad presses moved from Airfoil Round to Sticky Camera. With
NumPad0 held, Escape opened Pause and discarded the hovered replacement.
After resume the presenter now gives each equipped name its own line
above the counts. The hidden test checks both labels and both counts.

The HUD reads the first column of every interaction row in native order.
The current index persists at rest. The row marker activates on held Use.
An incomplete, oversized or unrecognized list keeps the native HUD.
Lighthouse verified both sides of a door, computer, Grab Character,
Interrogate and Body. Bank verified keypad, locked door and no action
list at the ladder. Wheel down, down, up with Space held and D-pad down
with B held matched the original. Live captures used 2560x1440, with
1920x1080 covered by the hidden HUD render test. Local comparison index
is D:/SCCT-w4a/index.html.

After a Release Win32 build, run the interaction regression from the
mod root in an x86 VS prompt. It links the production HUD reader and
menu label decoder with a synthetic Magma page. It checks row order,
inactive and active selection, invalid columns, packet capacity, and
native inventory fallback. Keep assertions enabled.

```bat
set obj=build\EnhancedSCCT\Release
cl /nologo /std:c++latest /O2 /MT /EHsc /utf-8 /Isrc tools\game_ui_interaction_test.cpp /Fobuild\interaction.obj %obj%\game_ui_hud.obj %obj%\game_ui_menu.obj %obj%\stdafx.obj /Fe:build\interaction.exe /link /LTCG /OPT:REF
build\interaction.exe
```
### OPSAT, computer files and devices (2026-12-16)

State on mod/u2-opsat. game_ui_opsat.cpp uses the page's localized strings and real Magma list indices. Longer
labels continue in adjacent records. DeviceSnapshot reads only visible gameplay state, including the typed code,
selected key, indicator lights, candidate addresses, scanned columns and timer. The game retains its interaction
and pause logic. The menu layout and projected device centres are shared with eng/u2-opsat. show_hud.cpp hides
chrome during DrawStack. game_ui_layer.cpp moves the isolated content to its presenter rectangle. The map uses
the pre-Magma scene. The map compass uses the controller yaw in Unreal rotation units. For the selected objective
the mission manager's detail key is localized in its section and package. On keypads, LinkedLowRes and LinkedDoor
identify the terminal. The attempts number counts transitions into granted or denied during this interaction.
There is no lifetime limit inferred from the number. See the engine's docs/gameui.md for live captures.

### Conversation box, OPSAT and mission end (2026-12-16)

Branch gameui-opsat-dialog pairs with engine eng/gameui-opsat-dialog. SpeechSnapshot in game_ui_hud.cpp reads P_hud
A_Communications L_Text only while the game opens the box: back_black grows from zero height (top 39, bottom 39)
to bottom 110. Between transmissions the element stays visible with its .mgm placeholder, which must never be shown.
HUD frames send the text in a slot-backed hud::Extra block, so it never competes with the 448-byte inline record.
Speech changes and box opening and closing are logged. The live Displace log shows the game revealing the line one
character at a time, which the presenter follows. The subsequent OPSAT pass supersedes the native device pages. P_endmission,
P_MenuGameOver, P_GameOverOnline and, during a mission, P_SavingScreen and the training pop-ups stay native.
Evidence and limits are in the engine's docs/gameui.md State.

### Phase 10 state

The completion pass on integration/gameui2 pairs with eng/gameui2.
The 1.2 batch at D:\SCCT-ui2\semantic3 verified the main menu,
profile, save names, difficulty, menu-started gameplay, native starts,
HUD notice fade and held inventory. The original Bink region had 90
distinct frames and 67 exact stock RGB matches. The stand-in passed
pages, flow and crash recovery in semantic2. All 876 files matched
after restoration.

The canvas movie branch normally skips camera dispatch. While the
presenter shows Graphics on a paused viewport, draw selects the world
path for that viewport. The native input stack and pause stay in place.
Diagnostics = 1 under EngineBridge enables per-interval tracing.
The 60 to 75 FPS change showed fresh world renders behind Graphics.
Level time stayed at 12.795899 with input depth 1 through W and mouse
input. Position and rotation held through release. Depth returned to
zero and the clock advanced on resume.

D:\SCCT-ui2\watch2 records the watched Displace run. The paused camera
rendered 4,820 times at level time 2.102948. Changing shadows from 512 to
2048 changed 232,969 world pixels, 54,660 by at least 10 in an RGB channel.
Returning to 512 restored the world exactly. A second sweep verified the
color and depth targets at every power of two from 512 through 16384,
with filter widths 256, 256, 256, 512, 1024 and 2048. Every saved index
matched. The final restored frame differed by at most 2 per channel.
A failed resize keeps the previous targets and dimensions.

The same run changed brightness from 50 to 85 and contrast from 50 to
75 separately. The changes affected 2,101,874 and 2,043,426 pixels
outside the panel and both restored exactly. A 75 brightness setting
also shifted gameplay world pixels by about 64 levels. Lighthouse held
the clock at 12.801446 across 826 paused world draws, including held W
and mouse input. All 90 menu video samples were distinct and 80 matched
stock RGB hashes at 2560 x 1440. The restore check matched 876 files.

The original briefing Bink, mission image and speaker portraits are
installed mission content. The new layout uses them directly at runtime.
The game supplies semantic labels, values and selection for controls.
No old menu surfaces, control textures or screenshots are used as artwork.

The watched Lighthouse run in D:\SCCT-ui2\watch1 found the native
brightness and contrast commands had no effect in borderless mode.
Graphics now stores BorderlessBrightness and BorderlessContrast as
percentages under [Graphics]. A D3D9 pass adjusts the world texture
before the presenter draws the interface. At 50/50 it bypasses that
pass. Exclusive fullscreen retains the original commands. Hidden tests
check action bindings and save columns by native record index, including
gaps. D:\SCCT-ui2\table3\pages shows four aligned movement bindings,
focus advancing to Up and scrolling to the Actions group. Load and
next-save show one highlight across both name and time. The last visible
action may store its key on the next native line. The producer now reads
that extra key slot. D:\SCCT-ui2\table4\pages shows V and NumPad .
beside Whistle both at the scroll boundary and after scrolling.

In D:\SCCT-ui2\semantic3\on, Bink held frame 154 for 1,625 ms. After
subtracting that pause the range of elapsed time minus track time across
five markers was 19.42 ms. The game session audio meter was active before
and after the hold. It combines all audio, so this check cannot establish
the exact speaker-to-display offset.

The Steam batch in D:\SCCT-ui2\screen\evidence.json records matching
accepted and mission manager values on ten direct starts. These were
Lighthouse, Cargo Ship, Bank, Penthouse, Displace, Hokkaido, Battery,
Seoul One, Bath House and Kokubo Sosho. The original Seoul Two and
menu-started Lighthouse entries in that file were incomplete. The later
D:\SCCT-ui2\semantic3 batch reached gameplay on both. Seoul Two and
a disposable Lighthouse NoBriefing variant kept the native start and
showed the new HUD without a loadout prompt.

A live SetRes 1280x720 request kept both visible windows at the required
2560x1440 borderless size. Hidden tests resized the stand-in surface.
No visible smaller window or monitor mode switch was tested. The SDL3
virtual pad passed the Win32 input test. No physical pad was connected.

D:\SCCT-ui2\table4\pad and padload used an isolated Win32 test build
with a process-local SDL virtual joystick. The production ASI remained
separate. A opened Solo and Settings, D-pad moved to Frame limit, RB
and LB changed groups, X opened joystick controls and B returned to
the keyboard list. For the briefing the harness used keyboard input to
start New Game. RB advanced to Grim, X paused and resumed frame 83,
the left stick selected Stealth and A confirmed it. The in-game manager
reported loadout 1. The joystick list now has one binding column, a
wider label and one copy of each setting.

D:\SCCT-ui2\pad5\pad verifies the long joystick action and the single
controller column. The disposable default profile binds Escape to
PauseMenu and Start to SwitchHandZoom. No binding was changed to force
Start to pause. In D:/SCCT-ui2/pad8, Esc opened Pause and D-pad and A
opened Graphics. Both sticks were held for 2.4 seconds. The game
dispatched 272 world draws at level time 6.174916 with input depth 1.
The mod routed B to one native Escape while the right stick was still
held. The first press returned to Pause and the next resumed play.
Input depth returned to zero and the clock advanced to 9.224916.
Position stayed at 4578.2998, 2253, -697.5662 and rotation at -372, 860
through resume. All 876 files matched after restoration.

The production ASI yielded 26 matched Lighthouse comparisons under
D:/SCCT-ui2/warm. HDR output was unavailable. The replay failed to
confirm the HUD in both color trials even after a separate retry.

The 2560x1440 HDR multisampling trials in D:\SCCT-ui2\aa confirmed 2x,
4x and 8x back buffers and scene targets for native indices 1, 2 and 3.
Index 4 also produced 8x in costs2. Graphics uses the native index and
clamps older out-of-range values for display.

Triangle relief failed twice at the default eight-million triangle budget.
D:\SCCT-ui2\costs2\triangles logged CommandList::Close 8007000E and
disabled tracing. The separate ReliefTrianglePixels run at 4 px produced
a Visual C++ runtime error at 20:40:37. The watcher recorded the dialog
and the harness stopped without clicking it. The clean restore matched
876 files. Both trials are excluded. The process had 530 to 531 MB free
in its 32-bit address space after scene buffers, with a largest block of
176 MB. These figures do not measure free GPU memory. The two failures
have no confirmed common cause. No lower-budget result is claimed.

D:\SCCT-ui2\comparison-resume.log compares 1c51994 and GameUI off.
Seven of 90 animated mode frames matched at the same index and 71
matched exact RGB hashes in sequence. All 60 loading pairs differed
within the randomized tip text. Every pixel outside the tip region
matched across every pair.

The localized loadout inventory test passed all 32 selections against
the mission data and engine renderer. D:\SCCT-ui2\watch2\direct shows
the selected inventory name and count. The 39 Graphics settings use six
groups. Page Up and Page Down switch groups. The controller shoulders follow
the native settings tabs. Arrow keys or the D-pad select and adjust options. The page shows the
running renderer's restrictions even when the saved path tracing or relief
choice is pending a restart. Emissive lighting forces the traced light meter.
The shared header's availability checks passed in the hidden x86 stand-in.

Use `-borderless` for all visible tests, optionally after a solo map argument.
User windowed mode follows the game client.
The first load can use DISPLAY before the game creates its HWND. The native
mission callback and manager checks still control loadout acceptance. The presenter
checks the Enhanced map INI first. A [General] Flag=NoBriefing bypasses the
entire briefing and loadout session even when the map has speakers and kits.
This leaves the native start intact and shows the new HUD for Seoul Two and direct starts
with UseCustomEquipment=false.
The movie thread opens Bink track 0 after the popup appears, using BinkWait
and BinkPause for audio and picture. An optional native loading video stays
muted while the presenter has the briefing. The D-pad and left stick select a loadout
or scroll. A or Start confirms, B cancels, X pauses and the shoulders select a
speaker. An intro skip button held into the briefing needs to be released.

The standalone virtual pad regression passed with SDL3 on Win32. From an
x86 Visual Studio developer prompt at the mod root, run

```bat
cl /std:c++latest /O2 /MT /EHsc /Isrc /Iexternal\SDL3\include tools\game_ui_pad_test.cpp /Fobuild\pad.obj external\SDL3\SDL3-static.lib user32.lib advapi32.lib version.lib bcrypt.lib gdi32.lib winmm.lib imm32.lib ole32.lib oleaut32.lib uuid.lib setupapi.lib shell32.lib cfgmgr32.lib ws2_32.lib iphlpapi.lib delayimp.lib winhttp.lib /Fe:build\pad.exe
build\pad.exe
```

See docs/gameui.md in the engine for the presenter tests and measurement method.

## Historical setup and results for 1.0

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
Use the same channel on both sides. Start splintercell3.exe -borderless from System,
then choose Solo, New Game and a non-Elite difficulty. Play or skip the intro.
Version 1.0 kept the stock UI on direct loads before window creation.
The current version supports these loads. Set Diagnostics to 1 under [EngineBridge] for a periodic log of the live
mission manager type after a presented selection. Leave it at zero for normal play.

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
decodes the map intro from Data\Videos. The native intro precedes LoadMap.
During loading the presenter replays the clip, skipping the initial two-second
black fade on Lighthouse. The current slots support six images and video
up to 640×480 pixels. Media failures leave the text and selection usable. No extraction
or game assets are required in either source checkout.

## Applying the choice

The game keeps its loading and briefing pages. A shown presenter can advance an armed
loading prompt via its normal event. A page must remain at the top for consecutive
menu updates. Firing inside LoadingDone can leave the dark loading page over gameplay. The existing briefing tick checks for a live,
active page and issues the normal LOADOUT click only after a confirmed choice and
successful level load. The loadout's return pointer must identify that briefing.
The mod checks the solo menu mode, difficulty, available types and mission manager.
When the selected row changes it invokes the same inventory refresh as the native list.
Only a matching manager type allows the normal acceptance function to run. No custom
save file fields or inventory patches are used. The first Present after the
gameplay input update triggers handover.

A missing receiver, unmatched hook signature, unsupported map, save restore, timedemo,
exclusive fullscreen or co-op keeps the stock path. Elite falls back at the briefing.
A lost process, timeout, invalid state or Escape discards pending choices. The game
never waits on an IPC response. The worker drops silent peers after 1.5 seconds.
A missing SHOWN acknowledgement has a two-second deadline. Present callbacks also
cancel after 60 seconds without LoadMap exit, five seconds without a briefing after
exit or two seconds after confirmation if the stock page cannot apply the choice.
There is no deadline for a responsive presenter while the user reads the briefing. Only the 1.0 build kept all menus and the HUD native. The live 1.2 tests are in State.

## Verification on Lighthouse

Release Win32 passed with the existing GameInput delay-load linker warning.
The Steam Win32 game ran windowed at 1024x768 with a disposable copy of the default profile.
In the save4 run the presenter received Stealth while the game loaded, displayed a second
briefing speaker and moving video, and confirmed the choice by 60% progress.
The log showed type 1 before acceptance and again in gameplay. F5 wrote a fresh QuickSave.en0.
After movement down the beach, F8 returned the player to the saved position. Type 1
remained in the in-game log after reload.

The off and missing runs reached gameplay via native loading, briefing and selection.
The killed run returned to native loading after terminating the presenter at 20%.
In alt2 the presenter hid while another application had focus. Refocusing the game
restored the selected row and accepting it reached gameplay. The x86 fake game covered
resize and reconnect. The State section records the subsequent campaign,
borderless, input and media results.

Local evidence is under D:\SCCT-gameui-snapshot. Each run folder contains events.json,
EnhancedSCCT.log and frames. The adjacent run transcript records the restore comparison.
See docs/gameui.md in the engine checkout for timing, gates and the wire contract.

The three-run median from process launch to the first gameplay interaction marker
was 12.875 s with the presenter and 16.469 s off. This includes scripted menu input.
The disabled and enabled runs dismissed the original intro at 12 seconds.
Receiver startup was outside the timer. The final restore matched all 876 entries.
The final mod change scan against 3ef4b44 scored 99/100. The four non-fixable warnings
are in the existing button_prompts.cpp and cover file length, Screen parameter count,
MenusTick and FEATURE length. The patch adds an include and two callbacks there.

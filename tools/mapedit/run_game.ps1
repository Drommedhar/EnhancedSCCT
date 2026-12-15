# Map editing tests (tools/mapedit), adapted from test_saves\tools\run_game_test.ps1: the test install
# (game_install.ps1 -Install) only, the map redirect (-Remake), Sam's position in the log (Debug.TraceSam), a quicksave and
# quickload after the walk (-SaveLoad), no dumps without path tracing. Never pipe this through Select-Object -First.
param(
    [string]$Map = "01_lighthouse",
    [switch]$Direct,
    [string]$TraceStops = "",
    # [MapRemake] Enabled: the game opens Data\Maps\<RemakeFolder>\<map>.scl when it exists
    [int]$Remake = 0,
    [string]$RemakeFolder = "Remake",
    # After the walk: F5, the keys of SaveLoadWalk, F8, and Sam's position again
    [switch]$SaveLoad,
    [string]$SaveLoadWalk = "s:1500",
    # Debug.TraceAI: every this many milliseconds, the pawns that followed a navmesh path and where (0 off)
    [int]$TraceAI = 1000,
    # Seconds to wait at the level start before anything is sent (the briefing camera, the first objective)
    [int]$SettleSec = 4,
    [string]$Demo = "01_lighthouse.dem",
    [int]$DebugView = 5,
    [int]$DumpFrame = 120,
    [int]$Bounces = 2,
    [int]$Samples = 1,
    [int]$Denoiser = 1,
    [float]$Exposure = 1.0,
    [float]$LightScale = 1.0,
    [int]$PathTracing = 0,
    [string]$Upscaler = "auto",
    [string]$Quality = "quality",
    [int]$DisplayMode = 0,
    [string]$Label = "baseline_lighthouse_split",
    [int]$TimeoutSec = 45,
    [int]$FpsLimit = 60,
    [int]$RasterAlbedo = 1,
    [int]$NativeWaterGlass = 0,
    [int]$Parity = 0,
    [int]$Timing = 0,
    [int]$Sky = 0,
    # [PathTracing] Relief: off, on, triangles (1 and 0 still mean on and off)
    [Alias("Displacement")][string]$Relief = "off",
    # More [PathTracing] lines for the test ini, e.g. "LightingMode = emissive"
    [Alias("ExtraGraphics")][string]$ExtraPathTracing = "",
    # More [PathTracingDev] lines for the test ini, e.g. "FogSurvey = 1"
    [string]$ExtraDev = "",
    # Another build of the plugin to deploy (default: the repo bin Release)
    [string]$Asi = "",
    # The helper to deploy with it (default: the repo bin Release)
    [string]$Helper = "",
    # Keys that walk the main menu into the map when no demo is played (s s s space space); "" sends none
    [string]$MenuKeys = "auto",
    # Sent once the level is in, e.g. "~" for the Pause key (the mod's ambient toggle)
    [string]$LevelKeys = "",
    # Unused: the second dump (the game's glass and water) was dropped
    [string]$SecondPre = '$',
    # Loads the user's quicksave (F8) once the level is in, then dumps with F11 (pt_dump_*.bmp): $Label.traced\ in the
    # captures folder
    [switch]$QuickLoad,
    # As QuickLoad, but dumps at the level start without loading the save
    [switch]$LevelStart,
    # Also dumps again 2 s after the first dump: $Label.traced2\ (what moves)
    [switch]$Motion,
    # With QuickLoad: after the dumps, turns the camera in four sweeps of 90 mouse moves of this many counts
    [int]$Turn = 0,
    [switch]$Interactive,
    # Walk takes comma-separated steps, e.g. w:900,use:2000,mouse:-100,click:400,shot:0.
    # Hold W/A/S/D in ms, turn in relative mouse units, or wait in ms after use/click or before a shot.
    [string]$Walk = "",
    # With Walk: milliseconds after the walk before the "after" screenshot (ripples fade: keep it short)
    [int]$AfterMs = 2000,
    # With QuickLoad: grabs this many small screenshots in a row ($Label.burst\NNN.png), then ends without the dumps
    [int]$Burst = 0,
    # With Burst: turns the camera by this many mouse counts first (negative: left), in steps of 10
    [int]$PreTurn = 0,
    # With QuickLoad: looks up by this many mouse counts first (negative: down), in steps of 10, before the burst or dumps
    [int]$PrePitch = 0,
    [int]$TurnOffScale = 8,
    # Copies the repo's EnhancedSCCT_PathTracing.ini over the game's (default: the game's, the user's edits, stays)
    [switch]$RepoLevelIni,
    # With Burst: turns the camera by this many mouse counts before each frame
    [int]$BurstTurn = 0,
    # With BurstTurn: turns only before the first this many frames, then holds still (0: all)
    [int]$BurstTurnFor = 0,
    # With Burst: looks up by this many mouse counts before each frame (negative: down)
    [int]$BurstPitch = 0,
    # With BurstPitch: the tilt turns round every this many frames (down, then up, ...; 0: never)
    [int]$BurstPitchFlip = 0,
    # With Burst: movement keys held during the frames, "key:frames" in turn, e.g. "w:20,s:20" (forward for 20 frames,
    # then back for 20); after the last, still
    [string]$BurstWalk = "",
    # With Burst: after the frames, dumps (F11) where the burst ended
    [switch]$BurstDump,
    # With Burst: keeps this full-resolution crop "x,y,w,h" of each frame instead of the small whole screen
    [string]$BurstCrop = "",
    # With Burst: milliseconds between the frames (0: as fast as they come)
    [int]$BurstGapMs = 0,
    # With QuickLoad: milliseconds to wait after F8 before the walk, burst or dumps
    [int]$AfterLoadMs = 7000,
    # Seconds to wait, after the load, for the diced relief (virtual geometry) to be in before any frame is taken; 0: no wait
    [int]$ReliefWaitSec = 60,
    # With QuickLoad: more saves of the same map, each loaded with F8 in the same game after the one before (copied over
    # QuickSavePath), their frames and log under NextLabels
    [string[]]$NextSaves = @(),
    [string[]]$NextLabels = @(),
    [string]$QuickSavePath = "",
    # ...and their maps' identities (run_saves.ps1 $mapIds), set in the profile's QuickSave record (ProfilePath) before each
    [int[]]$NextMapIds = @(),
    [string]$ProfilePath = "",
    # With QuickLoad: keys sent after the load (and the relief wait), before the walk, burst or dumps; "%" is F9 (the
    # path tracing editor)
    [string]$AfterLoadKeys = "",
    # ...then left clicks at these screen points, "x,y;x,y", 700 ms apart (the editor's controls)
    [string]$AfterLoadClicks = ""
)
. "$PSScriptRoot\quicksave_map.ps1"
if ($Relief -eq '1') { $Relief = 'on' } elseif ($Relief -eq '0') { $Relief = 'off' }
$ErrorActionPreference = 'Stop'

$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$sys = "D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\System"
$outDir = "$repo\build\mapedit\game"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

if (-not (Test-Path 'D:\SCCT-mapedit-snapshot\installed.txt')) { throw 'the test install is not in place (game_install.ps1 -Install)' }
$lock = 'D:\git\EnhancedSCCT\.wt\game.lock'
if (Test-Path $lock) { Write-Output "ABORTED: the shared game lock $lock is held"; exit 2 }
New-Item -ItemType Directory $lock | Out-Null
# Never kill a game session the user is playing
if (Get-Process splintercell3 -ErrorAction SilentlyContinue) {
    [IO.Directory]::Delete($lock)
    Write-Output "ABORTED: splintercell3.exe is already running (user session)"
    exit 2
}
Get-Process EnhancedSCCT_Reconstruct64 -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 300

# -RepoLevelIni: the user's per-level values are put back at the end (2026-12-15: the repo's ini stayed in the install
# after a run). Kept on disk until restored, as EnhancedSCCT.ini's backup below
$levelIniFile = "$sys\plugins\EnhancedSCCT_PathTracing.ini"
$levelIniBackupFile = "$outDir\EnhancedSCCT_PathTracing.user.ini"
$userLevelIni = $null
if ($RepoLevelIni) {
    if (Test-Path $levelIniBackupFile) { $userLevelIni = [IO.File]::ReadAllBytes($levelIniBackupFile) }
    elseif (Test-Path $levelIniFile) { $userLevelIni = [IO.File]::ReadAllBytes($levelIniFile); [IO.File]::WriteAllBytes($levelIniBackupFile, $userLevelIni) }
}
# Sync latest binaries & data to both Steam install and workspace game-validation
foreach ($targetSys in @($sys)) {
    if (Test-Path "$targetSys\plugins") {
        Copy-Item $(if ($Asi) { $Asi } else { "$repo\bin\Release\EnhancedSCCT.asi" }) "$targetSys\plugins\EnhancedSCCT.asi" -Force
        $helperExe = if ($Helper) { $Helper } else { "$repo\bin\Release\EnhancedSCCT_Reconstruct64.exe" }
        if (Test-Path $helperExe) {
            Copy-Item $helperExe "$targetSys\plugins\EnhancedSCCT_Reconstruct64.exe" -Force
        }
        # The user's own per-level values stay: the repo's are copied only with -RepoLevelIni or where there are none
        if ($RepoLevelIni -or -not (Test-Path "$targetSys\plugins\EnhancedSCCT_PathTracing.ini")) {
            Copy-Item "$repo\data\System\plugins\EnhancedSCCT_PathTracing.ini" "$targetSys\plugins\EnhancedSCCT_PathTracing.ini" -Force
        }
        Remove-Item "$targetSys\plugins\EnhancedSCCT_Fog.ini" -Force -ErrorAction SilentlyContinue
        if (Test-Path "$repo\data\System\plugins\EnhancedSCCT_Ocean.ini") { Copy-Item "$repo\data\System\plugins\EnhancedSCCT_Ocean.ini" "$targetSys\plugins\EnhancedSCCT_Ocean.ini" -Force }
    }
    if (Test-Path "$targetSys\Enhanced\Data\Magma\DataPC") {
        Copy-Item "$repo\data\System\Enhanced\Data\Magma\DataPC\options_PC.mgm" "$targetSys\Enhanced\Data\Magma\DataPC\options_PC.mgm" -Force
    }
    if (Test-Path "$targetSys\Enhanced\Data\System\Localization") {
        Copy-Item "$repo\data\System\Enhanced\Data\System\Localization\Enhanced.*" "$targetSys\Enhanced\Data\System\Localization\" -Force
    }
}

# Write EnhancedSCCT.ini (user's ini is backed up and restored at the end)
$ini = "$sys\plugins\EnhancedSCCT.ini"
# Kept on disk until restored, so a run that dies early leaves the user's ini recoverable by the next run
$iniBackupFile = "$outDir\EnhancedSCCT.user.ini"
$userIniBackup = $null
if (Test-Path $iniBackupFile) { $userIniBackup = [IO.File]::ReadAllText($iniBackupFile) }
elseif (Test-Path $ini) { $userIniBackup = [IO.File]::ReadAllText($ini); [IO.File]::WriteAllText($iniBackupFile, $userIniBackup) }
$iniContent = @"
[General]
SkipIntro = 1
UnlockAllMissions = 1
RandomizeLockpick = 1
FPSLimit = $FpsLimit
LocalDirectSound = 1

[Display]
DisplayMode = $DisplayMode
WidescreenMenus = 1
LoadingVideos = 0

[HUD]
ShowHUD = 1
ShowGoggleBorder = 1
XboxTeammateHUD = 0

[Graphics]
SMAA = 0
TurnOffDistanceScale = $TurnOffScale

[PathTracing]
Enabled = $PathTracing
Bounces = $Bounces
SamplesPerPixel = $Samples
Denoiser = $Denoiser
Upscaler = $Upscaler
UpscalerQuality = $Quality
Exposure = $Exposure
PlacedLightBrightness = $LightScale
GameShadedSurfaces = $RasterAlbedo
PhysicalSky = $Sky
Relief = $Relief
GameDrawsWaterAndGlass = $NativeWaterGlass
$ExtraPathTracing

[PathTracingDev]
DebugView = $DebugView
DumpFrame = $DumpFrame
Parity = $Parity
Timing = $Timing
$ExtraDev

[Input]
LookSensitivity = 1.0
NormalizeMovement = 1

[Controller]
BackgroundInput = 0
Rumble = 0
Sensitivity = 50

[Debug]
EnableConsole = 1
AllowMultipleInstances = 1
TraceSam = 200
TraceStops = $TraceStops
TraceAI = $TraceAI
TraceObjectives = 1

[MapRemake]
Enabled = $Remake
Folder = $RemakeFolder
"@
[IO.File]::WriteAllText($ini, $iniContent)

Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public class DialogGuard {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder sb, int max);
    public static string FindDialog(int targetPid) {
        string found = null;
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (pid == (uint)targetPid) {
                var cls = new StringBuilder(128); GetClassName(h, cls, 128);
                if (cls.ToString() == "#32770") {
                    var sb = new StringBuilder(512); GetWindowText(h, sb, 512);
                    var msg = new StringBuilder();
                    msg.Append(sb.ToString());
                    EnumChildWindows(h, (ch, cl) => {
                        var csb = new StringBuilder(1024); GetWindowText(ch, csb, 1024);
                        if (csb.Length > 0) msg.Append(" | ").Append(csb.ToString());
                        return true;
                    }, IntPtr.Zero);
                    found = msg.ToString();
                    return false;
                }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
"@

Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Threading;
public class MenuKeys {
    [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
    struct Bounds { public int Left, Top, Right, Bottom; }
    struct Monitor { public int Size; public Bounds Area, Work; public int Flags; }
    [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr hwnd, int flags);
    [DllImport("user32.dll")] static extern bool GetMonitorInfoW(IntPtr monitor, ref Monitor info);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hwnd, out Bounds rect);
    [DllImport("user32.dll")] static extern uint GetWindowLongW(IntPtr hwnd, int index);
    public static bool Borderless(IntPtr hwnd) {
        Monitor info = new Monitor { Size = System.Runtime.InteropServices.Marshal.SizeOf(typeof(Monitor)) };
        Bounds rect;
        return GetMonitorInfoW(MonitorFromWindow(hwnd, 2), ref info) &&
            GetWindowRect(hwnd, out rect) && rect.Equals(info.Area) &&
            (GetWindowLongW(hwnd, -16) & 0x80C00000u) == 0x80000000u;
    }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags, int dx, int dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    // A left click at a screen point, in the game's window (the path tracing editor's controls)
    public static bool Click(IntPtr game, int x, int y) {
        if (!Focus(game)) return false;
        SetCursorPos(x, y);
        mouse_event(0x0001, 1, 0, 0, UIntPtr.Zero);
        Thread.Sleep(120);
        mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
        Thread.Sleep(80);
        mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
        Thread.Sleep(120);
        return true;
    }
    public static bool LeftClick(IntPtr game) {
        if (!Focus(game)) return false;
        mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
        Thread.Sleep(100);
        mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
        return true;
    }
    // Relative mouse moves into the game's window: steps of dx every ms milliseconds
    public static bool Turn(IntPtr game, int dx, int steps, int ms) {
        if (!Focus(game)) return false;
        for (int i = 0; i < steps; ++i) {
            if (GetForegroundWindow() != game) return false;
            mouse_event(0x0001, dx, 0, 0, UIntPtr.Zero);
            Thread.Sleep(ms);
        }
        return true;
    }
    // The same up and down: steps of dy (negative: up)
    public static bool Pitch(IntPtr game, int dy, int steps, int ms) {
        if (!Focus(game)) return false;
        for (int i = 0; i < steps; ++i) {
            if (GetForegroundWindow() != game) return false;
            mouse_event(0x0001, 0, dy, 0, UIntPtr.Zero);
            Thread.Sleep(ms);
        }
        return true;
    }
    // Holds a movement key (W A S D, by scan code) in the game's window for ms milliseconds
    public static bool Hold(IntPtr game, char c, int ms) {
        if (!Focus(game)) return false;
        char u = Char.ToUpper(c);
        byte scan = u == 'W' ? (byte)0x11 : u == 'A' ? (byte)0x1E : u == 'S' ? (byte)0x1F : (byte)0x20;
        keybd_event((byte)u, scan, 0x8, UIntPtr.Zero);
        Thread.Sleep(ms);
        keybd_event((byte)u, scan, 0x8 | 0x2, UIntPtr.Zero);
        Thread.Sleep(500);
        return true;
    }
    // A movement key down or up (W A S D, by scan code), for a burst taken while walking
    public static bool Move(IntPtr game, char c, bool down) {
        if (!Focus(game)) return false;
        char u = Char.ToUpper(c);
        byte scan = u == 'W' ? (byte)0x11 : u == 'A' ? (byte)0x1E : u == 'S' ? (byte)0x1F : (byte)0x20;
        keybd_event((byte)u, scan, down ? 0x8u : 0xAu, UIntPtr.Zero);
        return true;
    }
    public static bool Focus(IntPtr game) {        IntPtr fg = GetForegroundWindow();
        if (fg == game) return true;
        uint pid; uint fgThread = GetWindowThreadProcessId(fg, out pid); uint me = GetCurrentThreadId();
        AttachThreadInput(me, fgThread, true);
        // An Alt tap lifts the foreground lock that refuses SetForegroundWindow after other input
        keybd_event(0x12, 0x38, 0, UIntPtr.Zero); keybd_event(0x12, 0x38, 0x2, UIntPtr.Zero);
        SetForegroundWindow(game);
        AttachThreadInput(me, fgThread, false);
        Thread.Sleep(150);
        return GetForegroundWindow() == game;
    }
    // Only into the game's own window: nothing goes to whatever else has the focus
    public static bool Send(IntPtr game, string keys) {
        foreach (char c in keys) {
            if (!Focus(game)) return false;
            byte vk = c == ' ' ? (byte)0x20 : c == '~' ? (byte)0x13 : c == '^' ? (byte)0x21 : c == '$' ? (byte)0x23 : c == '!' ? (byte)0x77 : c == '#' ? (byte)0x7A : c == '%' ? (byte)0x78 : c == '&' ? (byte)0x74 : (byte)Char.ToUpper(c);
            byte scan = c == ' ' ? (byte)0x39 : c == '~' ? (byte)0x45 : c == '^' ? (byte)0x49 : c == '$' ? (byte)0x4F : c == '!' ? (byte)0x42 : c == '#' ? (byte)0x57 : c == '%' ? (byte)0x43 : c == '&' ? (byte)0x3F : (byte)0x1F;
            uint ext = (c == '^' || c == '$') ? 0x1u : 0u;
            keybd_event(vk, scan, 0x8 | ext, UIntPtr.Zero);
            Thread.Sleep(30);
            keybd_event(vk, scan, 0x8 | 0x2 | ext, UIntPtr.Zero);
            Thread.Sleep(350);
        }
        return true;
    }
}
"@
if ($Direct) { $MenuKeys = ""; $LevelStart = $true }
if ($LevelStart) { $QuickLoad = $true }
# A quick load walks the menu into the map: never the timedemo
if ($QuickLoad) { $Demo = "" }
if ($MenuKeys -eq "auto") { $MenuKeys = if ($QuickLoad) { "ssssssssss  " } elseif ($Demo -eq "") { "sss  " } else { "" } }
$menuSent = !$Direct -and $MenuKeys -eq ""
$menuTries = 0
# The level is in: the path tracer's first frame, or without it the game's first interaction view
$levelIn = if ($PathTracing -ne 0) { "PtCapture: first frame" } else { "ButtonPrompts: interaction view" }
$levelSent = $LevelKeys -eq ""
$quickDone = $false
$firstMark = $null

$bmp = "$sys\plugins\pt_frame.bmp"
$log = "$sys\plugins\EnhancedSCCT.log"
if (Test-Path $bmp) { Remove-Item $bmp -Force }
foreach ($extra in @("pt_frame_orig.bmp", "pt_frame_albedo.bmp", "pt_frame_reflection.bmp", "pt_frame_effects.bmp", "pt_frame_unlit.bmp", "pt_frame_normal.bmp", "pt_frame_specular.bmp", "pt_frame_final.bmp")) { if (Test-Path "$sys\plugins\$extra") { Remove-Item "$sys\plugins\$extra" -Force } }
if (Test-Path $log) { Remove-Item $log -Force }
# Old dumps go first: a dump that fails must not leave an earlier run's images to be copied
Remove-Item "$sys\plugins\pt_dump_*.bmp" -Force -ErrorAction SilentlyContinue

# After a save is loaded: the relief wait, the walk, the turns, the burst and the dumps, under $lbl in $outDir. False
# when a burst without dumps ends the run (BurstDump off)
function Invoke-AfterLoad([string]$lbl, [int]$from = 0) {
    # The diced relief (virtual geometry) starts only once the relief bakes have gone quiet, well after a quick load, and
    # a frame taken before it shows no relief at all (every frame of the runs up to 2026-12-12 did). Wait until its
    # first sections are diced and the log has had no bake, batch or dicing line for 6 s (dicing logs every 300 frames)
    if ($PathTracing -ne 0 -and $Relief -eq 'triangles' -and $ReliefWaitSec -gt 0) {
        $reliefFrom = Get-Date
        $reliefIn = $false
        while (((Get-Date) - $reliefFrom).TotalSeconds -lt $ReliefWaitSec -and !$proc.HasExited) {
            $lines = @(Select-String -Path $log -Pattern 'virtual geometry diced|virtual geometry batch of|virtual geometry reads back|PathTracing: relief of \d+ meshes' | Where-Object { $_.LineNumber -gt $from })
            if (@($lines | Where-Object { $_.Line -match 'virtual geometry diced' }).Count -gt 0 -and $lines[-1].Line -match '^\[(\d\d):(\d\d):(\d\d)\.') {
                $lastAt = (Get-Date).Date.AddHours([int]$Matches[1]).AddMinutes([int]$Matches[2]).AddSeconds([int]$Matches[3])
                if (((Get-Date) - $lastAt).TotalSeconds -ge 6) { $reliefIn = $true; break }
            }
            # A chained load ($from: the log's line count before it) dices the relief again, of the same map too (the user,
            # 2026-12-14): only lines after it count
            Start-Sleep -Milliseconds 500
        }
        Write-Output "RELIEF: diced=$reliefIn after $([int]((Get-Date) - $reliefFrom).TotalSeconds) s"
    }
    if ($AfterLoadKeys -ne "") {
        Write-Output "AFTER_LOAD_KEYS: sent=$([MenuKeys]::Send($proc.MainWindowHandle, $AfterLoadKeys))"
        Start-Sleep -Milliseconds 800
    }
    foreach ($point in ($AfterLoadClicks.Split(';') | Where-Object { $_ })) {
        $xy = $point.Split(',')
        Write-Output "CLICK $point : $([MenuKeys]::Click($proc.MainWindowHandle, [int]$xy[0], [int]$xy[1]))"
        Start-Sleep -Milliseconds 700
    }
    if ($Walk -ne "" -or $Interactive -or $SaveLoad) {
        Add-Type -AssemblyName System.Drawing, System.Windows.Forms
        $grab = {
            param($name)
            if ($proc.HasExited) {
                if (Test-Path $log) { Copy-Item $log "$outDir\$lbl.log" -Force }
                if (Test-Path "$sys\SplinterCell3_0.log") {
                    Copy-Item "$sys\SplinterCell3_0.log" "$outDir\$lbl.script.log" -Force
                }
                throw "Game exited before capture $name with code $($proc.ExitCode)"
            }
            $hwnd = $proc.MainWindowHandle
            if ($DisplayMode -eq 1 -and ![MenuKeys]::Borderless($hwnd)) {
                if (!$proc.HasExited) { $proc.Kill(); $proc.WaitForExit() }
                throw 'Lost borderless fullscreen before capture'
            }
            $r = [System.Windows.Forms.Screen]::FromHandle($hwnd).Bounds
            $bm = New-Object System.Drawing.Bitmap $r.Width, $r.Height
            $g = [System.Drawing.Graphics]::FromImage($bm)
            try {
                $g.CopyFromScreen($r.Location, [System.Drawing.Point]::Empty, $r.Size)
                $bm.Save("$outDir\$lbl.$name.png")
            } finally { $g.Dispose(); $bm.Dispose() }
        }
    }
    if ($Walk -ne "" -or $Interactive) {
        & $grab "before"
        $shot = 0
        foreach ($step in ($Walk.Split(',') | Where-Object { $_ })) {
            $kv = $step.Split(':')
            if ($kv[0] -eq 'visit') {
                if (!$TraceStops -or ![MenuKeys]::Send($proc.MainWindowHandle, '^^')) { throw 'Stop failed' }
                Start-Sleep -Milliseconds ([int]$kv[1])
                continue
            }
            if ($kv[0] -eq 'mouse') {
                Write-Output "MOUSE: $([MenuKeys]::Turn($proc.MainWindowHandle, [int]$kv[1], 1, 150))"
                continue
            }
            if ($kv[0] -eq 'click') {
                Write-Output "CLICK: $([MenuKeys]::LeftClick($proc.MainWindowHandle))"
                Start-Sleep -Milliseconds ([int]$kv[1])
                continue
            }
            if ($kv[0] -eq 'shot') {
                Start-Sleep -Milliseconds ([int]$kv[1])
                $shot++
                & $grab "step$shot"
                continue
            }
            if ($kv[0] -eq 'use') {
                Write-Output "USE: $([MenuKeys]::Send($proc.MainWindowHandle, ' '))"
                Start-Sleep -Milliseconds ([int]$kv[1])
                continue
            }
            Write-Output "WALK $step : $([MenuKeys]::Hold($proc.MainWindowHandle, $kv[0][0], [int]$kv[1]))"
        }
        if ($Interactive) {
            if ($proc.WaitForExit($AfterMs)) { return $false }
        } else { Start-Sleep -Milliseconds $AfterMs }
        & $grab "after"
    }
    if ($PrePitch -ne 0) {
        Write-Output "PREPITCH $PrePitch : $([MenuKeys]::Pitch($proc.MainWindowHandle, -[Math]::Sign($PrePitch) * 10, [int]([Math]::Abs($PrePitch) / 10), 16))"
        Start-Sleep -Seconds 1
    }
    if ($PreTurn -ne 0) {
        Add-Type -AssemblyName System.Drawing, System.Windows.Forms
        [MenuKeys]::Focus($proc.MainWindowHandle) | Out-Null
    $r0 = [System.Windows.Forms.Screen]::FromHandle($proc.MainWindowHandle).Bounds
    $bm0 = New-Object System.Drawing.Bitmap $r0.Width, $r0.Height
    $g0 = [System.Drawing.Graphics]::FromImage($bm0); $g0.CopyFromScreen($r0.Location, [System.Drawing.Point]::Empty, $r0.Size); $g0.Dispose()
    $bm0.Save("$outDir\$lbl.start.png"); $bm0.Dispose()
        Write-Output "PRETURN $PreTurn : $([MenuKeys]::Turn($proc.MainWindowHandle, [Math]::Sign($PreTurn) * 10, [int]([Math]::Abs($PreTurn) / 10), 16))"
        Start-Sleep -Seconds 1
    }
    if ($Burst -gt 0) {
        Add-Type -AssemblyName System.Drawing, System.Windows.Forms
        [MenuKeys]::Focus($proc.MainWindowHandle) | Out-Null
        $burstDir = "$outDir\$lbl.burst"
        New-Item -ItemType Directory -Force -Path $burstDir | Out-Null
        $r = [System.Windows.Forms.Screen]::FromHandle($proc.MainWindowHandle).Bounds
        $frames = @()
        # BurstWalk: the key of each frame
        $walkKeys = @()
        foreach ($part in ($BurstWalk.Split(',') | Where-Object { $_ })) { $kv = $part.Split(':'); $walkKeys += @($kv[0][0]) * [int]$kv[1] }
        $held = $null
        $t0 = Get-Date
        for ($i = 0; $i -lt $Burst; $i++) {
            $want = if ($i -lt $walkKeys.Count) { $walkKeys[$i] } else { $null }
            if ($want -ne $held) {
                if ($held) { [MenuKeys]::Move($proc.MainWindowHandle, $held, $false) | Out-Null }
                if ($want) { [MenuKeys]::Move($proc.MainWindowHandle, $want, $true) | Out-Null }
                $held = $want
            }
            if ($BurstGapMs -gt 0 -and $i -gt 0) { Start-Sleep -Milliseconds $BurstGapMs }
            if ($BurstTurn -ne 0 -and ($BurstTurnFor -le 0 -or $i -lt $BurstTurnFor)) { [MenuKeys]::Turn($proc.MainWindowHandle, $BurstTurn, 1, 0) | Out-Null }
            if ($BurstPitch -ne 0) {
                $sign = if ($BurstPitchFlip -gt 0 -and ([Math]::Floor($i / $BurstPitchFlip) % 2) -eq 1) { -1 } else { 1 }
                [MenuKeys]::Pitch($proc.MainWindowHandle, -$BurstPitch * $sign, 1, 0) | Out-Null
            }
            $bm = New-Object System.Drawing.Bitmap $r.Width, $r.Height
            $g = [System.Drawing.Graphics]::FromImage($bm)
            $g.CopyFromScreen($r.Location, [System.Drawing.Point]::Empty, $r.Size)
            $g.Dispose()
            if ($BurstCrop -ne "") { $c = $BurstCrop.Split(',') | % { [int]$_ }; $small = $bm.Clone((New-Object System.Drawing.Rectangle $c[0], $c[1], $c[2], $c[3]), $bm.PixelFormat) }
            else { $small = New-Object System.Drawing.Bitmap $bm, 640, 360 }
            $bm.Dispose()
            $frames += ,@($small, ((Get-Date) - $t0).TotalMilliseconds)
        }
        if ($held) { [MenuKeys]::Move($proc.MainWindowHandle, $held, $false) | Out-Null }
        for ($i = 0; $i -lt $frames.Count; $i++) {
            $frames[$i][0].Save(("$burstDir\{0:D3}_{1:F0}ms.png" -f $i, $frames[$i][1]))
            $frames[$i][0].Dispose()
        }
        Write-Output "BURST: $($frames.Count) frames in $burstDir"
        if (-not $BurstDump) { return $false }
    }
    if ($SaveLoad) {
        Add-Type -AssemblyName System.Drawing, System.Windows.Forms
        Write-Output "QUICKSAVE: sent=$([MenuKeys]::Send($proc.MainWindowHandle, '&'))"
        Start-Sleep -Seconds 6
        foreach ($step in $SaveLoadWalk.Split(',') | Where-Object { $_ }) {
            $kv = $step.Split(':')
            Write-Output "WALK_AFTER_SAVE $step : $([MenuKeys]::Hold($proc.MainWindowHandle, $kv[0][0], [int]$kv[1]))"
        }
        & $grab "moved"
        Write-Output "QUICKLOAD: sent=$([MenuKeys]::Send($proc.MainWindowHandle, '!'))"
        Start-Sleep -Seconds 12
        [MenuKeys]::Hold($proc.MainWindowHandle, 'd', 250) | Out-Null
        & $grab "loaded"
    }
    if ($PathTracing -eq 0) { return $true }
    $shots = @(@{ name = "traced"; pre = "" })
    if ($Motion) { $shots += @{ name = "traced2"; pre = ""; wait = 2 } }
    foreach ($shot in $shots) {
        if ($shot.wait) { Start-Sleep -Seconds $shot.wait }
        if ($shot.pre -ne "") { [MenuKeys]::Send($proc.MainWindowHandle, $shot.pre) | Out-Null; Start-Sleep -Seconds 3 }
        $before = Get-Date
        $final = "$sys\plugins\pt_dump_final.bmp"
        # The asi polls F11 once a frame: a press that comes and goes while a frame stalls (the DumpFrame shots being
        # written take most of a second) is never seen, so the key goes again while no dump has come
        foreach ($try in 1..3) {
            [MenuKeys]::Send($proc.MainWindowHandle, '#') | Out-Null
            $until = (Get-Date).AddSeconds(5 * $try)
            while ((Get-Date) -lt $until -and !((Test-Path $final) -and (Get-Item $final).LastWriteTime -ge $before)) { Start-Sleep -Milliseconds 250 }
            if ((Test-Path $final) -and (Get-Item $final).LastWriteTime -ge $before) { break }
            Write-Output "DUMP_KEY: no dump after try $try"
        }
        Start-Sleep -Milliseconds 500
        $dir = "$outDir\$lbl.$($shot.name)"
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
        Copy-Item "$sys\plugins\pt_dump_*.bmp" $dir -Force
        Write-Output "DUMPED: $dir"
    }
    # Turns the camera in sweeps (mouse moves), pausing between them, for the hitch log
    if ($Turn -gt 0) {
        foreach ($sweep in 1..4) {
            $dx = if ($sweep % 2 -eq 1) { $Turn } else { -$Turn }
            Write-Output "TURN $sweep : $([MenuKeys]::Turn($proc.MainWindowHandle, $dx, 90, 16))"
            Start-Sleep -Seconds 2
        }
        Start-Sleep -Seconds 4
    }
    return $true
}
$argsList = @($Map)
if ($Demo -ne "") { $argsList += "-playtimedemo=$Demo" }

$missionBytes = $null
try {
if ($Direct) {
    if ($TraceStops -and $TraceStops -notmatch '^[0-9 .-]+$') { throw 'Invalid test coordinates' }
    if ($Map -notmatch '^[A-Za-z0-9_]+$') { throw 'Expected a mission name' }
    $missionFile = "$sys\Enhanced\Data\Maps\$Map.ini"
    $missionBytes = [IO.File]::ReadAllBytes($missionFile)
    $text = [Text.Encoding]::Latin1.GetString($missionBytes)
    if ($text -notmatch '(?im)^\[General\]\r?$') { throw 'Missing mission settings' }
    $text = $text -replace '(?im)^Flag=.*\n','' -replace '(?im)^UseCustomEquipment=.*\n',''
    $text = $text -replace '(?im)^\[General\]', "[General]`r`nFlag=NoBriefing`r`nUseCustomEquipment=false"
    [IO.File]::WriteAllBytes($missionFile, [Text.Encoding]::Latin1.GetBytes($text))
}
$start = Get-Date
$proc = Start-Process -FilePath "$sys\splintercell3.exe" -WorkingDirectory $sys -ArgumentList $argsList -PassThru

$captured = $false
$dialogMsg = $null
$deadline = $start.AddSeconds($TimeoutSec)
while ((Get-Date) -lt $deadline -and !$proc.HasExited) {
    $dlg = [DialogGuard]::FindDialog($proc.Id)
    if ($dlg) {
        $dialogMsg = $dlg
        break
    }
    # The main menu is up once the HUD is set up; give it a moment, then walk it into the map
    if (!$menuSent -and (Test-Path $log) -and (Select-String -Path $log -Pattern "WidescreenHUD:" -Quiet)) {
        Start-Sleep -Seconds 4
        $proc.Refresh()
        if ($proc.MainWindowHandle -ne [IntPtr]::Zero) {
            if ($Direct) {
                $menuSent = [MenuKeys]::Focus($proc.MainWindowHandle)
                Write-Output "DIRECT: map=$Map focus=$menuSent"
            } else {
                $menuSent = [MenuKeys]::Send($proc.MainWindowHandle, $MenuKeys)
                Write-Output "MENU_KEYS: sent=$menuSent"
            }
            $menuTries++
            if ($menuTries -ge 5) { $menuSent = $true }
        }
    }
    # Quick load (F8) once the map is in (after the briefing and equip screens the menu keys walk), then wait for the save's level
    if ($QuickLoad -and (!$Direct -or $menuSent) -and !$quickDone -and (Test-Path $log) -and (Select-String -Path $log -Pattern $levelIn -Quiet)) {
        if ($DisplayMode -eq 1) {
            if (![MenuKeys]::Borderless($proc.MainWindowHandle)) {
                $proc.Kill()
                $proc.WaitForExit()
                throw 'Expected a borderless fullscreen game on the entire monitor'
            }
            Write-Output 'BORDERLESS FULLSCREEN: monitor bounds and WS_POPUP verified'
        }
        $quickDone = $true
        Start-Sleep -Milliseconds 1500
        $proc.Refresh()
        if ($LevelStart) { Start-Sleep -Seconds $SettleSec } else {
        Write-Output "QUICKLOAD: sent=$([MenuKeys]::Send($proc.MainWindowHandle, '!'))"
        # A quick load logs no level change: give it time to load and settle
        Start-Sleep -Milliseconds $AfterLoadMs }
        $res = @(Invoke-AfterLoad $Label); $res | Select-Object -SkipLast 1; $go = $res[-1]
        if ($go) {
        # More saves of the same map with the same settings (run_saves.ps1 chains them): each copied over the quicksave and
        # loaded with F8 in the running game, its frames and its part of the log under its own label
        for ($n = 0; $n -lt $NextSaves.Count; $n++) {
            $mark = @(Get-Content $log).Count
            if ($n -eq 0) { $firstMark = $mark }
            Copy-Item $NextSaves[$n] $QuickSavePath -Force
            if ($ProfilePath -and $n -lt $NextMapIds.Count) { Set-QuickSaveMap $NextMapIds[$n] $ProfilePath }
            Write-Output "QUICKLOAD_NEXT $($NextLabels[$n]): sent=$([MenuKeys]::Send($proc.MainWindowHandle, '!'))"
            # The game loads a save of another map too: wait for its level (the capture's level change), then settle
            $until = (Get-Date).AddSeconds(90)
            while ((Get-Date) -lt $until -and !$proc.HasExited -and
                   -not (Get-Content $log | Select-Object -Skip $mark | Select-String -Pattern 'PtCapture: level changed' -Quiet)) { Start-Sleep -Milliseconds 500 }
            Start-Sleep -Milliseconds $AfterLoadMs
            if ($proc.HasExited) { Write-Output "NEXT_FAILED $($NextLabels[$n]): the game closed"; break }
            $res = @(Invoke-AfterLoad $NextLabels[$n] $mark); $res | Select-Object -SkipLast 1; $go = $res[-1]
            Get-Content $log | Select-Object -Skip $mark | Set-Content "$outDir\$($NextLabels[$n]).log"
            Write-Output "NEXT_DONE $($NextLabels[$n])"
            if (-not $go) { break }
        }
        }
        break
    }
    if (!$levelSent -and (Test-Path $log) -and (Select-String -Path $log -Pattern "PtCapture: first frame" -Quiet)) {
        Start-Sleep -Seconds 2
        $proc.Refresh()
        $levelSent = $true
        Write-Output "LEVEL_KEYS: sent=$([MenuKeys]::Send($proc.MainWindowHandle, $LevelKeys))"
    }
    if ($PathTracing -eq 1 -and (Test-Path $bmp)) {
        $item = Get-Item $bmp -ErrorAction SilentlyContinue
        if ($item -and $item.Length -gt 1024 -and $item.LastWriteTime -ge $start) {
            Start-Sleep -Milliseconds 500
            $captured = $true
            break
        }
    }
    Start-Sleep -Milliseconds 250
}

if (!$proc.HasExited) {
    $proc.Kill()
    $proc.WaitForExit(5000) | Out-Null
}
# The game can come back under another process (a Steam relaunch): close only the ones this run started
Get-Process splintercell3 -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $start } | ForEach-Object {
    Write-Output "CLOSING leftover test game $($_.Id)"
    $_.Kill(); $_.WaitForExit(5000) | Out-Null
}
Start-Sleep -Milliseconds 600
Get-Process EnhancedSCCT_Reconstruct64 -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 200
if ($null -ne $userIniBackup) { [IO.File]::WriteAllText($ini, $userIniBackup); Remove-Item $iniBackupFile -Force -ErrorAction SilentlyContinue }
if ($null -ne $userLevelIni) { [IO.File]::WriteAllBytes($levelIniFile, $userLevelIni); Remove-Item $levelIniBackupFile -Force -ErrorAction SilentlyContinue }

# The first save's part of the log: up to the first chained load
if (Test-Path $log) {
    if ($null -ne $firstMark) { Get-Content $log | Select-Object -First $firstMark | Set-Content "$outDir\$Label.log" }
    else { Copy-Item $log "$outDir\$Label.log" -Force }
}
$recLog = "$sys\plugins\EnhancedSCCT_Reconstruct64.log"
if (Test-Path $recLog) {
    Copy-Item $recLog "$outDir\$Label.reconstruct.log" -Force
}

if ($dialogMsg) {
    Write-Output "MODAL_DIALOG: $dialogMsg"
} elseif ($captured) {
    Copy-Item $bmp "$outDir\$Label.bmp" -Force
    Add-Type -AssemblyName System.Drawing
    $img = [System.Drawing.Image]::FromFile("$outDir\$Label.bmp")
    $img.Save("$outDir\$Label.png", [System.Drawing.Imaging.ImageFormat]::Png)
    $img.Dispose()
    Write-Output "CAPTURED: $outDir\$Label.png"
    foreach ($extra in @("orig", "albedo", "reflection", "effects", "unlit", "normal", "specular", "final")) {
        $src = "$sys\plugins\pt_frame_$extra.bmp"
        if (Test-Path $src) {
            $img = [System.Drawing.Image]::FromFile($src)
            $img.Save("$outDir\$Label.$extra.png", [System.Drawing.Imaging.ImageFormat]::Png)
            $img.Dispose()
            Write-Output "CAPTURED: $outDir\$Label.$extra.png"
        }
    }
} else {
    Write-Output "NOT_CAPTURED (ExitCode=$($proc.ExitCode))"
}

if (Test-Path "$sys\SplinterCell3_0.log") {
    Copy-Item "$sys\SplinterCell3_0.log" "$outDir\$Label.script.log" -Force
}
if (Test-Path "$outDir\$Label.log") {
    Write-Output "=== EnhancedSCCT.log ==="
    Select-String -Path "$outDir\$Label.log" -Pattern 'PathTracing|PtCapture|HdrMsaa|Reconstruct|error|warning' | Select-Object -Last 35
}
if (Test-Path "$outDir\$Label.reconstruct.log") {
    Write-Output "=== EnhancedSCCT_Reconstruct64.log ==="
    Get-Content "$outDir\$Label.reconstruct.log" | Select-Object -Last 30
}
} catch {
    if ($proc -and $proc.HasExited) { Write-Output "NOT_CAPTURED (ExitCode=$($proc.ExitCode))" }
    throw
} finally {
    if ($null -ne $missionBytes) { [IO.File]::WriteAllBytes($missionFile, $missionBytes) }
    if (Test-Path $lock) { [IO.Directory]::Delete($lock) }
}

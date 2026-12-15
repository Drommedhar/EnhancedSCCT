# Runs UnrealEd console commands in SCCTEd (the editor the release ships) through the plugin's [Editor] CommandFile and
# collects the logs. The install must be the test install (game_install.ps1 -Install). Adapted from
# tools/run_editor_map_commands.ps1: the plugin and its ini are not backed up here, the snapshot restores them.
param(
    [Parameter(Mandatory)][string]$CommandFile,
    [string]$Label = 'editor',
    [string]$Out = "$(Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)\build\mapedit",
    [int]$TimeoutSec = 600,
    # The plugin to run (copied over the test install's on each run)
    [string]$Asi = "$(Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)\bin\Release\EnhancedSCCT.asi"
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\paths.ps1"
$paths = Get-ScctPaths
$sys = $paths.System
$plugins = "$sys\plugins"
$lock = $paths.Lock
$artifact = Join-Path $Out $Label
$commandPath = "$plugins\EditorCommands.txt"
$done = "$commandPath.done"; $failed = "$done.failed"; $running = "$commandPath.running"
New-Item -ItemType Directory -Force $artifact | Out-Null
$installKind = Install-ScctReady $paths
# A launcher install keeps the user's settings: the editor's ini is put back after the run
$userIni = $null

Add-Type @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class MapEditDialogs {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr parent, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    public class Dialog {
        public IntPtr Handle; public string Title = ""; public string Text = ""; public bool Modal;
        public Dictionary<string, IntPtr> Buttons = new Dictionary<string, IntPtr>();
    }
    static readonly HashSet<string> BoxButtons = new HashSet<string> { "OK", "&OK", "Cancel", "&Yes", "&No", "&Retry", "&Abort", "&Ignore", "&Help" };
    // The process's visible dialogs (#32770). Modal: a message box (only static text, an icon and message box buttons)
    public static List<Dialog> Scan(int targetPid) {
        var found = new List<Dialog>();
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (pid != (uint)targetPid || !IsWindowVisible(h)) return true;
            var cls = new StringBuilder(128); GetClassName(h, cls, cls.Capacity);
            if (cls.ToString() != "#32770") return true;
            var d = new Dialog { Handle = h };
            var title = new StringBuilder(512); GetWindowText(h, title, title.Capacity); d.Title = title.ToString();
            var text = new StringBuilder(); bool onlyBoxParts = true; int children = 0;
            EnumChildWindows(h, (c, cl) => {
                var t = new StringBuilder(1024); GetWindowText(c, t, 1024);
                var k = new StringBuilder(64); GetClassName(c, k, k.Capacity);
                children++;
                if (t.Length > 0) text.Append(" | ").Append(t.ToString());
                if (k.ToString() == "Button") { if (!d.Buttons.ContainsKey(t.ToString())) d.Buttons[t.ToString()] = c; if (!BoxButtons.Contains(t.ToString())) onlyBoxParts = false; }
                else if (k.ToString() != "Static") onlyBoxParts = false;
                return true;
            }, IntPtr.Zero);
            d.Text = text.ToString();
            d.Modal = onlyBoxParts && d.Buttons.Count > 0 && children <= 8;
            found.Add(d);
            return true;
        }, IntPtr.Zero);
        return found;
    }
    public static void Close(IntPtr h) { PostMessage(h, 0x0010, IntPtr.Zero, IntPtr.Zero); }
    public static bool Click(Dialog d, string button) {
        IntPtr b; if (!d.Buttons.TryGetValue(button, out b)) return false;
        PostMessage(b, 0x00F5, IntPtr.Zero, IntPtr.Zero); return true;
    }
}
'@

# SCCTEd's dialogs, answered by rule so a run never waits on one:
# - Progress windows are left alone.
# - Modal message boxes:
#   - The first start after game_install.ps1 -Install asks to extract dynamic-pc.umd (Yes/No, which ignores WM_CLOSE):
#     Yes (the restore removes the extracted files again). Its "Extraction complete" box: OK.
#   - ACTOR DELETE on a selection with bIsSpecial actors asks to continue. SCCT sets bIsSpecial on most static CSG
#     brushes (202 of Lighthouse's 211) and on a few gameplay actors. Yes only when the delete's selection is
#     ACTOR SELECT OFCLASS CLASS=Brush, the new-map step that removes the source map's BSP brushes on purpose
#     (bundle.py apply; the builder brush cannot be deleted). Otherwise No, which keeps the whole selection.
#   - Any other modal dialog fails the run: its text is logged and the editor is closed.
# - SCCTEd's modeless tool windows (Startup Tip, Map Check, Geometry Tools, the untitled navmesh panels, ...) are
#   closed: the plugin only runs the command file while no dialog is visible.
# - Any other dialog fails the run the same way.
$toolWindows = @('', 'Startup Tip', 'Set Surface Types', 'Select Static Meshes', 'Select Lights', 'Search for Actors',
    'Scale Lights', 'Map Check', 'Geometry Tools', 'Find')
# The last selection command the plugin executed (EnhancedSCCT.log), for the bIsSpecial question
function Get-LastSelection {
    try {
        $stream = [IO.File]::Open("$plugins\EnhancedSCCT.log", 'Open', 'Read', 'ReadWrite')
        try { $log = [IO.StreamReader]::new($stream).ReadToEnd() } finally { $stream.Dispose() }
    } catch { return '' }
    $found = [regex]::Matches($log, "EditorCommands: executing '((?:ACTOR )?SELECT [^']*)'")
    if ($found.Count) { return $found[$found.Count - 1].Groups[1].Value }
    return ''
}
function Resolve-EditorDialogs([int]$editorId) {
    foreach ($d in [MapEditDialogs]::Scan($editorId)) {
        $line = "$($d.Title)$($d.Text)"
        $key = "$($d.Handle)|$line"
        $seen = $script:dialogsSeen.Contains($key)
        if (-not $seen) { [void]$script:dialogsSeen.Add($key); Add-Content "$artifact\dialogs.txt" $line }
        if ($d.Title -eq 'Progress') { continue }
        if (-not $d.Modal -and $toolWindows -contains $d.Title) {
            if (-not $seen) { Write-Output "CLOSED_TOOL_WINDOW: $($d.Title)" }
            [MapEditDialogs]::Close($d.Handle)
        } elseif (-not $d.Modal) {
            Write-Output "DIALOG_UNKNOWN: $($line -replace '\s+', ' ')"
            $script:unknownDialog = $line
            return
        } elseif ($line -match 'extract dynamic-pc\.umd') {
            if (-not $seen) { Write-Output 'DIALOG_UMD_EXTRACT: Yes' }
            [void][MapEditDialogs]::Click($d, '&Yes')
        } elseif ($line -match 'Extraction complete') {
            if (-not $seen) { Write-Output "DIALOG_UMD_EXTRACTED: OK"; $script:umdExtracted = $true }
            [MapEditDialogs]::Close($d.Handle)
        } elseif ($line -match 'flaged bIsSpecial') {
            $selection = Get-LastSelection
            if ($selection -eq 'ACTOR SELECT OFCLASS CLASS=Brush') {
                if (-not $seen) { Write-Output "DIALOG_SPECIAL_DELETE: Yes (after '$selection': the source map's CSG brushes)" }
                [void][MapEditDialogs]::Click($d, '&Yes')
            } else {
                if (-not $seen) { Write-Output "DIALOG_SPECIAL_DELETE: No (after '$selection': bIsSpecial actors are kept, the selection is left)" }
                [void][MapEditDialogs]::Click($d, '&No')
            }
        } else {
            Write-Output "DIALOG_UNKNOWN: $($line -replace '\s+', ' ')"
            $script:unknownDialog = $line
            return
        }
    }
}

$heldLock = $false
$result = 1
$started = Get-Date
try {
    try { New-Item -ItemType Directory $lock -ErrorAction Stop | Out-Null; $heldLock = $true }
    catch { throw "the shared game lock $lock is held by another run" }
    if (Get-Process splintercell3, UnrealEd -ErrorAction SilentlyContinue) { throw 'the game or the editor is already running' }

    Copy-Item $Asi "$plugins\EnhancedSCCT.asi" -Force
    if ($installKind -eq 'launcher' -and (Test-Path "$plugins\EnhancedSCCT.ini")) { $userIni = [IO.File]::ReadAllBytes("$plugins\EnhancedSCCT.ini") }
    [IO.File]::WriteAllText("$plugins\EnhancedSCCT.ini", @"
[General]
SkipIntro = 1
FPSLimit = 60

[Display]
DisplayMode = 2
LoadingVideos = 0

[Editor]
Enabled = 1
CommandFile = EditorCommands.txt

[MapRemake]
Enabled = 0
Folder = Remake
"@)
    foreach ($p in @($done, $failed, $running, "$plugins\EnhancedSCCT.log", "$plugins\SCCTEd.log")) { if (Test-Path $p) { Remove-Item $p -Force } }
    Copy-Item $CommandFile "$artifact\EditorCommands.txt" -Force
    $text = [IO.File]::ReadAllText((Resolve-Path $CommandFile))
    [IO.File]::WriteAllText($commandPath, $text, [Text.UTF8Encoding]::new($false))

    Start-Process -FilePath "$sys\UnrealEd.exe" -WorkingDirectory $sys | Out-Null
    $deadline = $started.AddSeconds($TimeoutSec)
    $launched = $started
    $editor = $null
    $restarted = $false
    $dialogsSeen = [Collections.Generic.HashSet[string]]::new()
    $umdExtracted = $false
    $unknownDialog = $null
    while ((Get-Date) -lt $deadline) {
        $editor = Get-Process splintercell3 -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $launched } | Select-Object -First 1
        if ($editor) {
            Resolve-EditorDialogs $editor.Id
            if ($unknownDialog) { break }
            # After the first start's extraction the plugin never dispatches the command file in that session, so
            # start the editor once more
            if (-not $restarted -and $umdExtracted) {
                $restarted = $true
                Write-Output 'UMD_EXTRACTED: restarting the editor for the command file'
                Start-Sleep -Seconds 3
                Get-Process splintercell3, UnrealEd -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $started } | ForEach-Object { $_.Kill(); $_.WaitForExit(10000) | Out-Null }
                foreach ($p in @($done, $failed, $running)) { if (Test-Path $p) { Remove-Item $p -Force } }
                [IO.File]::WriteAllText($commandPath, $text, [Text.UTF8Encoding]::new($false))
                $launched = Get-Date
                $deadline = $launched.AddSeconds($TimeoutSec)
                Start-Process -FilePath "$sys\UnrealEd.exe" -WorkingDirectory $sys | Out-Null
                continue
            }
        }
        if ((Test-Path $done) -or (Test-Path $failed)) { Start-Sleep -Seconds 2; break }
        if (-not $editor -and (Get-Date) -gt $launched.AddSeconds(20)) { Write-Output 'EDITOR_EXITED'; break }
        Start-Sleep -Milliseconds 250
    }
    if ($unknownDialog) { Write-Output "EDITOR_COMMANDS_FAILED: $Label (an unknown modal dialog; see dialogs.txt)" }
    elseif ((Test-Path $done) -and -not (Test-Path $failed)) { $result = 0; Write-Output "EDITOR_COMMANDS_DONE: $Label" }
    elseif (Test-Path $failed) { Write-Output "EDITOR_COMMANDS_FAILED: $Label" }
    else { Write-Output "EDITOR_COMMANDS_TIMEOUT: $Label" }
} finally {
    # QUIT posts a quit message; anything still open after a few seconds is closed
    $until = (Get-Date).AddSeconds(15)
    while ((Get-Process splintercell3 -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $started }) -and (Get-Date) -lt $until) { Start-Sleep -Milliseconds 500 }
    Get-Process splintercell3, UnrealEd -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $started } | ForEach-Object { $_.Kill(); $_.WaitForExit(10000) | Out-Null }
    foreach ($f in 'EnhancedSCCT.log', 'SCCTEd.log', 'EditorCommands.txt.done', 'EditorCommands.txt.done.failed') {
        if (Test-Path "$plugins\$f") { Copy-Item "$plugins\$f" $artifact -Force }
    }
    if (Test-Path "$sys\SplinterCell3_0.log") { Copy-Item "$sys\SplinterCell3_0.log" $artifact -Force }
    foreach ($p in @($commandPath, $done, $failed, $running)) { if (Test-Path $p) { Remove-Item $p -Force } }
    if ($null -ne $userIni) { [IO.File]::WriteAllBytes("$plugins\EnhancedSCCT.ini", $userIni) }
    if ($heldLock -and (Test-Path $lock)) { [IO.Directory]::Delete($lock) }
}
Write-Output "ARTIFACTS: $artifact"
exit $result

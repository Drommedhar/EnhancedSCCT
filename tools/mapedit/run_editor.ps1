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
$sys = 'D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\System'
$plugins = "$sys\plugins"
$lock = 'D:\git\EnhancedSCCT\.wt\game.lock'
$artifact = Join-Path $Out $Label
$commandPath = "$plugins\EditorCommands.txt"
$done = "$commandPath.done"; $failed = "$done.failed"; $running = "$commandPath.running"
New-Item -ItemType Directory -Force $artifact | Out-Null
if (-not (Test-Path 'D:\SCCT-mapedit-snapshot\installed.txt')) { throw 'the test install is not in place (game_install.ps1 -Install)' }

Add-Type @'
using System;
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
    // Closes the process's visible dialogs (startup tips, questions, errors) and returns their title and text
    public static string Close(int targetPid) {
        var found = new StringBuilder();
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (pid != (uint)targetPid || !IsWindowVisible(h)) return true;
            var cls = new StringBuilder(128); GetClassName(h, cls, cls.Capacity);
            if (cls.ToString() != "#32770") return true;
            var title = new StringBuilder(512); GetWindowText(h, title, title.Capacity);
            found.Append(title.ToString());
            var text = new StringBuilder(); IntPtr yes = IntPtr.Zero;
            EnumChildWindows(h, (c, cl) => {
                var t = new StringBuilder(1024); GetWindowText(c, t, 1024);
                if (t.Length > 0) text.Append(" | ").Append(t.ToString());
                if (t.ToString() == "&Yes") yes = c;
                return true;
            }, IntPtr.Zero);
            found.Append(text).Append("\n");
            // The first start's "extract dynamic-pc.umd?" question is Yes/No, which ignores WM_CLOSE: answer Yes so
            // the stock packages are on disk (the restore removes them again)
            if (yes != IntPtr.Zero && text.ToString().Contains("extract dynamic-pc.umd")) PostMessage(yes, 0x00F5, IntPtr.Zero, IntPtr.Zero);
            else PostMessage(h, 0x0010, IntPtr.Zero, IntPtr.Zero);
            return true;
        }, IntPtr.Zero);
        return found.ToString();
    }
}
'@

$heldLock = $false
$result = 1
$started = Get-Date
try {
    try { New-Item -ItemType Directory $lock -ErrorAction Stop | Out-Null; $heldLock = $true }
    catch { throw "the shared game lock $lock is held by another run" }
    if (Get-Process splintercell3, UnrealEd -ErrorAction SilentlyContinue) { throw 'the game or the editor is already running' }

    Copy-Item $Asi "$plugins\EnhancedSCCT.asi" -Force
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
    while ((Get-Date) -lt $deadline) {
        $editor = Get-Process splintercell3 -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $launched } | Select-Object -First 1
        if ($editor) {
            $closed = [MapEditDialogs]::Close($editor.Id)
            if ($closed) { Add-Content "$artifact\dialogs.txt" $closed; Write-Output "CLOSED_DIALOG: $($closed.Trim())" }
            # The first start after game_install.ps1 -Install extracts dynamic-pc.umd (run_editor answers Yes
            # above); the plugin never dispatches the command file in that session, so start the editor once more
            if (-not $restarted -and $closed -match 'Extraction complete') {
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
    if ((Test-Path $done) -and -not (Test-Path $failed)) { $result = 0; Write-Output "EDITOR_COMMANDS_DONE: $Label" }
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
    if ($heldLock -and (Test-Path $lock)) { [IO.Directory]::Delete($lock) }
}
Write-Output "ARTIFACTS: $artifact"
exit $result

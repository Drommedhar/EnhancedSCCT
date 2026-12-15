param(
    [string]$Asi = "$(Split-Path $PSScriptRoot -Parent)\bin\Release\EnhancedSCCT.asi",
    [string]$CommandFile = "",
    [string[]]$Commands = @(
        'MAP LOAD FILE=..\Data\Maps\01_Lighthouse.scl',
        'MAP SAVE FILE=..\Data\Maps\Remake\01_Lighthouse.scl',
        'QUIT'
    ),
    [string]$Label = 'editor_map_commands',
    [int]$TimeoutSec = 180
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$system = 'D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\System'
$plugins = Join-Path $system 'plugins'
$installIni = Join-Path $plugins 'EnhancedSCCT.ini'
$installAsi = Join-Path $plugins 'EnhancedSCCT.asi'
$installLog = Join-Path $plugins 'EnhancedSCCT.log'
$lock = 'D:\git\EnhancedSCCT\.wt\game.lock'
$artifact = Join-Path $repo "artifacts\map-remake\$Label"
$commandPath = Join-Path $plugins 'EditorCommands.txt'
$remakeMap = 'D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\Data\Maps\Remake\01_Lighthouse.scl'

New-Item -ItemType Directory -Force $artifact | Out-Null
$backupIni = Join-Path $artifact 'EnhancedSCCT.ini.original'
$backupAsi = Join-Path $artifact 'EnhancedSCCT.asi.original'
$backupLog = Join-Path $artifact 'EnhancedSCCT.log.original'
$commandResult = "$commandPath.done"
$commandFailed = "$commandResult.failed"
$commandRunning = "$commandPath.running"
$heldLock = $false
$started = Get-Date
$gameProcess = $null
$result = 1

Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class EditorDialogGuard {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    public static string CloseDialogs(int targetPid) {
        string found = null;
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (pid == (uint)targetPid) {
                var cls = new StringBuilder(128); GetClassName(h, cls, cls.Capacity);
                if (cls.ToString() == "#32770") {
                    var title = new StringBuilder(512); GetWindowText(h, title, title.Capacity);
                    found = title.ToString();
                    PostMessage(h, 0x0010, IntPtr.Zero, IntPtr.Zero);
                }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
'@

function Restore-Install {
    foreach ($pair in @(
        @($backupAsi, $installAsi),
        @($backupIni, $installIni),
        @($backupLog, $installLog)
    )) {
        if (-not (Test-Path $pair[0])) { continue }
        $deadline = (Get-Date).AddSeconds(30)
        while ($true) {
            try {
                Copy-Item $pair[0] $pair[1] -Force -ErrorAction Stop
                break
            } catch {
                if ((Get-Date) -ge $deadline) { throw }
                Start-Sleep -Milliseconds 500
            }
        }
    }
}

try {
    $lockDeadline = (Get-Date).AddMinutes(30)
    while ((Get-Date) -lt $lockDeadline) {
        try {
            New-Item -ItemType Directory $lock -ErrorAction Stop | Out-Null
            $heldLock = $true
            break
        } catch {
            Start-Sleep -Seconds 60
        }
    }
    if (-not $heldLock) { throw 'Timed out waiting for the shared game lock.' }

    $alreadyRunning = Get-Process splintercell3 -ErrorAction SilentlyContinue
    if ($alreadyRunning) { throw "splintercell3.exe is already running (PID $($alreadyRunning[0].Id))." }

    Copy-Item $installAsi $backupAsi -Force
    Copy-Item $installIni $backupIni -Force
    if (Test-Path $installLog) { Copy-Item $installLog $backupLog -Force }
    Copy-Item $Asi $installAsi -Force

    $iniText = @'
[Editor]
Enabled = 1
CommandFile = EditorCommands.txt

[MapRemake]
Enabled = 0
Folder = Remake
'@
    [IO.File]::WriteAllText($installIni, $iniText)

    if ($CommandFile) {
        $commandText = [IO.File]::ReadAllText((Resolve-Path $CommandFile))
    } else {
        $commandText = ($Commands -join "`r`n") + "`r`n"
    }
    [IO.File]::WriteAllText($commandPath, $commandText, [Text.UTF8Encoding]::new($false))
    if (Test-Path $commandResult) { [IO.File]::Delete($commandResult) }
    if (Test-Path $commandFailed) { [IO.File]::Delete($commandFailed) }
    if (Test-Path $commandRunning) { [IO.File]::Delete($commandRunning) }

    New-Item -ItemType Directory -Force (Split-Path $remakeMap) | Out-Null
    $start = Get-Date
    Start-Process -FilePath (Join-Path $system 'UnrealEd.exe') -WorkingDirectory $system | Out-Null
    $deadline = $start.AddSeconds($TimeoutSec)
    $lastDialog = $null
    while ((Get-Date) -lt $deadline) {
        $gameProcess = Get-Process splintercell3 -ErrorAction SilentlyContinue |
            Where-Object { $_.StartTime -ge $start } | Select-Object -First 1

        if ($gameProcess) {
            $dialog = [EditorDialogGuard]::CloseDialogs($gameProcess.Id)
            if ($dialog -and $dialog -ne $lastDialog) {
                Write-Output "CLOSED_EDITOR_DIALOG: $dialog"
                $lastDialog = $dialog
            }
        }

        if (Test-Path $commandResult) {
            Copy-Item $commandResult (Join-Path $artifact 'EditorCommands.txt.done') -Force
            if (-not $gameProcess) { break }
        }
        if (Test-Path $commandFailed) {
            Copy-Item $commandFailed (Join-Path $artifact 'EditorCommands.txt.failed') -Force
            break
        }
        if (-not $gameProcess -and (Get-Date) -gt $start.AddSeconds(10)) { break }
        Start-Sleep -Milliseconds 250
    }

    if ($gameProcess) {
        Stop-Process -Id $gameProcess.Id -Force -ErrorAction SilentlyContinue
        Wait-Process -Id $gameProcess.Id -Timeout 10 -ErrorAction SilentlyContinue
    }
    $processDeadline = (Get-Date).AddSeconds(30)
    while ((Get-Process splintercell3 -ErrorAction SilentlyContinue) -and (Get-Date) -lt $processDeadline) {
        Start-Sleep -Milliseconds 500
    }

    if (Test-Path $installLog) { Copy-Item $installLog (Join-Path $artifact 'EnhancedSCCT.log') -Force }
    $engineLog = Join-Path $system 'SplinterCell3_0.log'
    if (Test-Path $engineLog) { Copy-Item $engineLog (Join-Path $artifact 'SplinterCell3_0.log') -Force }

    if ((Test-Path $commandResult) -and -not (Test-Path $commandFailed)) {
        $result = 0
        Write-Output "EDITOR_COMMANDS_DONE: $commandResult"
        if (Test-Path $remakeMap) {
            Write-Output "REMAKE_MAP: $remakeMap ($((Get-Item $remakeMap).Length) bytes)"
        }
    } else {
        Write-Output "EDITOR_COMMANDS_INCOMPLETE: done=$(Test-Path $commandResult), map=$(Test-Path $remakeMap)"
        Write-Output "ARTIFACTS: $artifact"
    }
} catch {
    Write-Error $_
} finally {
    $gameProcess = Get-Process splintercell3 -ErrorAction SilentlyContinue |
        Where-Object { $_.StartTime -ge $started } | Select-Object -First 1
    if ($gameProcess) { Stop-Process -Id $gameProcess.Id -Force -ErrorAction SilentlyContinue }
    Restore-Install
    foreach ($path in @($commandPath, $commandResult, $commandFailed, $commandRunning)) {
        if (Test-Path $path) { [IO.File]::Delete($path) }
    }
    if ($heldLock -and (Test-Path $lock)) { [IO.Directory]::Delete($lock) }
}

exit $result

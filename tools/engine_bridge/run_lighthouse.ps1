param(
    [Parameter(Mandatory)] [string] $System,
    [Parameter(Mandatory)] [string] $Output,
    [string] $Runtime,
    [switch] $Capture,
    [switch] $MenuOnly,
    [string] $Channel = 'EnhancedEngine'
)
# Requires a staged test installation and disposable profile. No deployment or INI writes.
$ErrorActionPreference = 'Stop'
if (Get-Process splintercell3 -ErrorAction SilentlyContinue) { throw 'Game already running' }
if (!(Test-Path "$System\01_lighthouse.dem")) { throw 'Missing Lighthouse recording' }
if (Test-Path $Output) { throw 'Use a new output directory for each run' }
New-Item $Output -ItemType Directory | Out-Null
$log = "$System\plugins\EnhancedSCCT.log"
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class BridgeWindow {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] static extern bool AdjustWindowRect(ref Rect rect, uint style, bool menu);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr window, out Rect rect);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int width, int height, uint flags);
    public static int[] Size() {
        var r = new Rect { Right=640, Bottom=480 };
        if (!AdjustWindowRect(ref r, 0xCF0000, false)) throw new InvalidOperationException();
        return new int[] { r.Right-r.Left, r.Bottom-r.Top };
    }
}
"@
$size = [BridgeWindow]::Size()
function Start-Receiver {
    Start-Process -FilePath $Runtime -WorkingDirectory (Split-Path $Runtime) -PassThru -ArgumentList @(
        '--bridge', $Channel, '--alignment', '--width', $size[0], '--height', $size[1], '--sim-root', ('"' + $PSScriptRoot + '"'))
}
function Stop-Child($Child) {
    if ($Child -and !$Child.HasExited) {
        $Child.Kill()
        if (!$Child.WaitForExit(5000)) { throw 'Child process did not exit' }
    }
}
function Save-ReceiverLog($Name) {
    $source = Join-Path (Split-Path $Runtime) 'simulation.log'
    if (Test-Path $source) { Copy-Item $source "$Output\$Name.log" }
}
$start = Get-Date
try {
    if ($Runtime) { $receiver = Start-Receiver }
    $launch = @('01_lighthouse')
    if (!$MenuOnly) { $launch += '-playtimedemo=01_lighthouse.dem' }
    $marker = if ($MenuOnly) { 'WidescreenHUD:' } else { 'ButtonPrompts: interaction view' }
    $game = Start-Process "$System\splintercell3.exe" -WorkingDirectory $System -PassThru -ArgumentList $launch
    $loaded = 0
    $phase = 0
    $captured = $false
    while (!$game.HasExited -and (Get-Date) -lt $start.AddSeconds(35)) {
        $now = [Environment]::TickCount64
        $game.Refresh()
        "$now,$($game.WorkingSet64),$($game.PrivateMemorySize64),$phase" | Add-Content "$Output\memory.csv"
        if (!$loaded -and (Test-Path $log) -and (Select-String $marker $log -Quiet)) {
            $loaded = $now
            "loaded $now" | Tee-Object "$Output/events.txt" -Append
        }
        if ($loaded) {
            $elapsed = $now - $loaded
            if ($Capture -and !$captured -and $elapsed -gt $(if ($MenuOnly) { 4000 } else { 1250 })) {
                $captured = $true
                foreach ($window in @($game, $receiver)) {
                    if (!$window) { continue }
                    $window.Refresh()
                    $handle = $window.MainWindowHandle
                    $rect = New-Object BridgeWindow+Rect
                    if (!$handle -or ![BridgeWindow]::GetClientRect($handle, [ref]$rect)) { throw 'No client area' }
                    "$($window.Name) $($rect.Right)x$($rect.Bottom)"
                    if (![BridgeWindow]::SetWindowPos($handle, [IntPtr](-1), 0, 0, 0, 0, 0x13)) { throw 'Cannot show test window' }
                    Start-Sleep -Milliseconds 120
                    python -c "from PIL import ImageGrab; import sys; ImageGrab.grab(window=int(sys.argv[1])).save(sys.argv[2])" $handle.ToInt64() "$Output\$($window.Name).png"
                    if ($LASTEXITCODE) { throw "Window capture failed" }
                }
            }
            if ($MenuOnly) {
                if ($elapsed -gt 5000) { break }
                Start-Sleep -Milliseconds 100
                continue
            }
            if ($Runtime -and $phase -eq 0 -and $elapsed -gt 4500) {
                "kill $now" | Tee-Object "$Output/events.txt" -Append
                Stop-Child $receiver
                Save-ReceiverLog first
                $phase = 1
            }
            if ($Runtime -and $phase -eq 1 -and $elapsed -gt 6500) {
                "restart $now" | Tee-Object "$Output/events.txt" -Append
                $receiver = Start-Receiver
                $phase = 2
            }
            if ($elapsed -gt 11000) { break }
        }
        Start-Sleep -Milliseconds 100
    }
    if (!$loaded -or $game.HasExited) { throw 'Game exited or did not reach test state' }
    "game exited $($game.HasExited)"
} finally {
    Stop-Child $game
    Get-Process splintercell3 -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $start } |
        ForEach-Object { Stop-Child $_ }
    Stop-Child $receiver
    if ($Runtime) { Save-ReceiverLog last }
    foreach ($path in @($log, "$System\plugins\EngineBridge.csv", "$System\SplinterCell3.log")) {
        if (Test-Path $path) { Copy-Item $path $Output }
    }
}

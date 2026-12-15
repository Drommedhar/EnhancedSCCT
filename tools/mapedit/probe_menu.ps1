# Starts the game on a map and takes a screenshot after each step ("seconds:keys", keys as run_game.ps1 sends them),
# to see what the menu does. The test install only; the game is closed at the end.
param([string]$Map = "01_lighthouse", [string[]]$Steps = @("15:", "3:s", "3:s"), [string]$Label = "menu", [int]$Remake = 1)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$sys = "D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory\System"
$out = "$repo\build\mapedit\game\$Label"
New-Item -ItemType Directory -Force $out | Out-Null
if (-not (Test-Path 'D:\SCCT-mapedit-snapshot\installed.txt')) { throw 'the test install is not in place' }
$lock = 'D:\git\EnhancedSCCT\.wt\game.lock'
if (Test-Path $lock) { throw "lock $lock held" }
New-Item -ItemType Directory $lock | Out-Null
try {
    [IO.File]::WriteAllText("$sys\plugins\EnhancedSCCT.ini", "[General]`r`nSkipIntro = 1`r`nUnlockAllMissions = 1`r`nFPSLimit = 60`r`n[Display]`r`nDisplayMode = 0`r`nLoadingVideos = 0`r`n[Debug]`r`nEnableConsole = 1`r`nTraceSam = 200`r`n[MapRemake]`r`nEnabled = $Remake`r`nFolder = Remake`r`n")
    . "$PSScriptRoot\run_game_keys.ps1"
    Add-Type -AssemblyName System.Drawing, System.Windows.Forms
    $proc = Start-Process -FilePath "$sys\splintercell3.exe" -WorkingDirectory $sys -ArgumentList @($Map) -PassThru
    $i = 0
    foreach ($step in $Steps) {
        $sec, $keys = $step.Split(':', 2)
        Start-Sleep -Seconds ([int]$sec)
        $proc.Refresh()
        if ($keys) { Write-Output "KEYS $keys : $([MenuKeys]::Send($proc.MainWindowHandle, $keys))" }
        Start-Sleep -Milliseconds 800
        $r = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
        $bm = New-Object System.Drawing.Bitmap $r.Width, $r.Height
        $g = [System.Drawing.Graphics]::FromImage($bm); $g.CopyFromScreen($r.Location, [System.Drawing.Point]::Empty, $r.Size); $g.Dispose()
        $small = New-Object System.Drawing.Bitmap $bm, 960, 540; $bm.Dispose()
        $small.Save(("$out\{0:D2}.jpg" -f $i), [System.Drawing.Imaging.ImageFormat]::Jpeg); $small.Dispose()
        $i++
    }
} finally {
    Get-Process splintercell3 -ErrorAction SilentlyContinue | ForEach-Object { $_.Kill(); $_.WaitForExit(10000) | Out-Null }
    Copy-Item "$sys\plugins\EnhancedSCCT.log" "$out\EnhancedSCCT.log" -ErrorAction SilentlyContinue
    [IO.Directory]::Delete($lock)
}

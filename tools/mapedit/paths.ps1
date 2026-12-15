# Where the game, its profile and the shared settings are, for every map editing script (dot-source it).
#
# One settings file holds anything that cannot be found: %LOCALAPPDATA%\EnhancedSCCT\config.json, or the file named by
# ENHANCED_SCCT_CONFIG. The engine's EnhancedLauncher.exe writes it; every key is optional:
#   game      the Steam install (default: the Steam registry entries and libraryfolders.vdf)
#   profile   the game profile (default: %ProgramData%\Ubisoft\Tom Clancy's Splinter Cell Chaos Theory)
#   release   the Enhanced SCCT release folder with System\ (default: Downloads\Enhanced-SCCT-v*)
#   textures  extract_textures.py output (default: <mod>\build\extracted_textures)
#   backup    the launcher's backup folder with manifest.json (default: %LOCALAPPDATA%\EnhancedSCCT\backup)
#   lock      the folder taken while a script uses the install (default: %LOCALAPPDATA%\EnhancedSCCT\game.lock)
#   snapshot  a development test install made by game_install.ps1 (no default)
# Install-ScctReady accepts either a launcher install (manifest state "installed") or the test install
# (<snapshot>\installed.txt).

function Get-ScctConfigFile {
    if ($env:ENHANCED_SCCT_CONFIG) { return $env:ENHANCED_SCCT_CONFIG }
    return Join-Path $env:LOCALAPPDATA 'EnhancedSCCT\config.json'
}

function Get-ScctConfig {
    $file = Get-ScctConfigFile
    if (Test-Path -LiteralPath $file) { return Get-Content -LiteralPath $file -Raw | ConvertFrom-Json }
    return [pscustomobject]@{}
}

# The Steam folders from the registry; ENHANCED_SCCT_STEAM (';' separated) replaces them in the engine's tests
function Get-ScctSteamRoots {
    if ($env:ENHANCED_SCCT_STEAM) { return @($env:ENHANCED_SCCT_STEAM -split ';' | Where-Object { $_ }) }
    $steam = @()
    foreach ($key in 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam', 'HKLM:\SOFTWARE\Valve\Steam') {
        $value = (Get-ItemProperty -LiteralPath $key -Name InstallPath -ErrorAction Ignore).InstallPath
        if ($value) { $steam += $value }
    }
    $user = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction Ignore).SteamPath
    if ($user) { $steam += $user -replace '/', '\' }
    return $steam
}

# Splinter Cell Chaos Theory is Steam app 13570; its library is in libraryfolders.vdf
function Find-ScctSteamGame {
    $libraries = [Collections.Generic.List[string]]::new()
    foreach ($root in Get-ScctSteamRoots) {
        $libraries.Add($root)
        $vdf = Join-Path $root 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf) {
            foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw -Encoding UTF8), '"path"\s+"([^"]+)"')) {
                $libraries.Add(($m.Groups[1].Value -replace '\\\\', '\'))
            }
        }
    }
    foreach ($library in $libraries) {
        $folder = 'Splintercell Chaos Theory'
        $manifest = Join-Path $library 'steamapps\appmanifest_13570.acf'
        if (Test-Path -LiteralPath $manifest) {
            $m = [regex]::Match((Get-Content -LiteralPath $manifest -Raw -Encoding UTF8), '"installdir"\s+"([^"]+)"')
            if ($m.Success) { $folder = $m.Groups[1].Value }
        }
        $game = Join-Path $library "steamapps\common\$folder"
        if (Test-Path -LiteralPath "$game\System\splintercell3.exe") { return $game }
    }
    return $null
}

function Get-ScctPaths {
    $config = Get-ScctConfig
    $mod = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
    # The backup and the lock live beside the settings file
    $data = Split-Path (Get-ScctConfigFile) -Parent
    $game = if ($config.game) { $config.game } else { Find-ScctSteamGame }
    if (-not $game -or -not (Test-Path -LiteralPath "$game\System\splintercell3.exe")) {
        throw "Splinter Cell Chaos Theory was not found through Steam; set ""game"" in $(Get-ScctConfigFile)"
    }
    $release = $config.release
    if (-not $release) {
        $release = Get-ChildItem -Directory -ErrorAction Ignore (Join-Path $env:USERPROFILE 'Downloads') -Filter 'Enhanced-SCCT-v*' |
            Where-Object { Test-Path -LiteralPath "$($_.FullName)\System\plugins\SCCTEd.dll" } |
            Sort-Object Name -Descending | Select-Object -First 1 -ExpandProperty FullName
    }
    [pscustomobject]@{
        Game     = $game
        System   = Join-Path $game 'System'
        Profile  = if ($config.profile) { $config.profile } else { Join-Path $env:ProgramData "Ubisoft\Tom Clancy's Splinter Cell Chaos Theory" }
        Release  = $release
        Textures = if ($config.textures) { $config.textures } else { Join-Path $mod 'build\extracted_textures' }
        Backup   = if ($config.backup) { $config.backup } else { Join-Path $data 'backup' }
        Lock     = if ($config.lock) { $config.lock } else { Join-Path $data 'game.lock' }
        Snapshot = $config.snapshot
        Mod      = $mod
    }
}

# 'test' (game_install.ps1 -Install), 'launcher' (EnhancedLauncher.exe installed the mod) or $null
function Get-ScctInstallKind($paths) {
    if ($paths.Snapshot -and (Test-Path -LiteralPath (Join-Path $paths.Snapshot 'installed.txt'))) { return 'test' }
    $manifest = Join-Path $paths.Backup 'manifest.json'
    if (Test-Path -LiteralPath $manifest) {
        if ((Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json).state -eq 'installed') { return 'launcher' }
    }
    return $null
}

function Install-ScctReady($paths) {
    $kind = Get-ScctInstallKind $paths
    if (-not $kind) { throw 'the mod is not installed (EnhancedLauncher.exe Install, or game_install.ps1 -Install for tests)' }
    New-Item -ItemType Directory -Force (Split-Path $paths.Lock -Parent) | Out-Null
    return $kind
}

# Where the game, its profile and the shared settings are, for every map editing script (dot-source it).
#
# One settings file holds anything that cannot be found: %LOCALAPPDATA%\EnhancedSCCT\config.json, or the file named by
# ENHANCED_SCCT_CONFIG. The engine's EnhancedLauncher.exe writes it; every key is optional:
#   game      the Steam install (default: the Steam registry entries and libraryfolders.vdf)
#   profile   the game profile (default: %ProgramData%\Ubisoft\Tom Clancy's Splinter Cell Chaos Theory)
#   release   the folder with the Enhanced SCCT release (default: %LOCALAPPDATA%\EnhancedSCCT\release\v1.0, where
#             EnhancedLauncher.exe caches Enhanced-SCCT-v1.0.7z from GitHub). Either the cached 7z, which
#             Get-ScctReleaseSystem checks and unpacks, or an unpacked release with System\ for another build.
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
    $release = if ($config.release) { $config.release } else { Join-Path $env:LOCALAPPDATA 'EnhancedSCCT\release\v1.0' }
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

# The release users get: EnhancedLauncher.exe downloads this file from GitHub (src/launcher/release.cpp pins it too)
$ScctRelease = [pscustomobject]@{
    Url    = 'https://github.com/Joshhhuaaa/EnhancedSCCT/releases/download/v1.0/Enhanced-SCCT-v1.0.7z'
    File   = 'Enhanced-SCCT-v1.0.7z'
    Sha256 = 'ec72317e5a34282b7134a65e601943801ac7a0b09a583ad3ce44216bc28a5f22'
    Bytes  = 85109461
    # SCCTEd.dll inside it; another SCCTEd.dll is a build users never get
    Editor = 'ba8ffd08f0e5f1a84cc8fc13766e246462ac4e56336ba0e62e935a66c6922227'
}

# The release's System folder. An unpacked release in "release" is used as it is (with a warning when its SCCTEd.dll is
# not the GitHub build). Otherwise the cached 7z is downloaded when missing, checked against the pinned size and
# SHA-256, and unpacked once with Windows' tar into <release>\unpacked-<sha>.
function Get-ScctReleaseSystem {
    [CmdletBinding()]
    param($paths)
    $folder = $paths.Release
    $editor = { param($system)
        $hash = (Get-FileHash -LiteralPath "$system\plugins\SCCTEd.dll" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($hash -ne $ScctRelease.Editor) {
            Write-Warning "$system\plugins\SCCTEd.dll is not the GitHub release's build ($hash); users get $($ScctRelease.Editor)"
        }
    }
    if (Test-Path -LiteralPath "$folder\System\plugins\SCCTEd.dll") {
        & $editor "$folder\System"
        return "$folder\System"
    }
    $unpacked = Join-Path $folder ('unpacked-' + $ScctRelease.Sha256.Substring(0, 12))
    if ((Test-Path -LiteralPath "$unpacked\complete.txt") -and (Test-Path -LiteralPath "$unpacked\System\plugins\SCCTEd.dll")) {
        return "$unpacked\System"
    }
    New-Item -ItemType Directory -Force $folder | Out-Null
    $archive = Join-Path $folder $ScctRelease.File
    if (-not (Test-Path -LiteralPath $archive)) {
        $download = Join-Path $folder ('download-' + [guid]::NewGuid().ToString('N'))
        New-Item -ItemType Directory $download | Out-Null
        $part = Join-Path $download $ScctRelease.File
        Write-Output "downloading $($ScctRelease.Url)" | Out-Host
        & "$env:SystemRoot\System32\curl.exe" -L --fail --silent --show-error -o $part $ScctRelease.Url | Out-Host
        if ($LASTEXITCODE) { Remove-Item -LiteralPath $download -Recurse -Force; throw "the release download failed (curl exit $LASTEXITCODE)" }
        Move-Item -LiteralPath $part $archive
        Remove-Item -LiteralPath $download -Recurse -Force
    }
    $item = Get-Item -LiteralPath $archive
    $hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($item.Length -ne $ScctRelease.Bytes -or $hash -ne $ScctRelease.Sha256) {
        throw "$archive is not the pinned release ($($item.Length) bytes, SHA-256 $hash); delete it so it is downloaded again"
    }
    # A new empty folder for the archive's files, renamed into place once it is complete
    $stage = Join-Path $folder ('unpack-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory $stage | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $archive -C $stage | Out-Host
    if ($LASTEXITCODE -or -not (Test-Path -LiteralPath "$stage\System\plugins\SCCTEd.dll")) {
        Remove-Item -LiteralPath $stage -Recurse -Force
        throw "unpacking $archive failed (tar exit $LASTEXITCODE)"
    }
    & $editor "$stage\System"
    Set-Content -LiteralPath "$stage\complete.txt" $hash
    if (Test-Path -LiteralPath $unpacked) { Remove-Item -LiteralPath $unpacked -Recurse -Force }
    Rename-Item -LiteralPath $stage (Split-Path $unpacked -Leaf)
    return "$unpacked\System"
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

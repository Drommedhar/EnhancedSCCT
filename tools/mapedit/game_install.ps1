# Installs the Enhanced SCCT release, this worktree's plugin and its data into the Steam install for map editing tests,
# with a disposable copy of the game profile, and puts everything back afterwards.
#
#   game_install.ps1 -Install    needs a snapshot (snapshot.py save) taken while the install was untouched; its folder is
#                                -Snapshot or "snapshot" in the settings file (paths.ps1)
#   game_install.ps1 -Install -ProfileOnly    reserve the snapshot and park the profile for a launcher test
#   game_install.ps1 -Restore    closes the game and the editor, puts the profile back, restores and verifies the snapshot
#
# The snapshot covers the install and the profile (every entry's size, mtime and SHA-256 plus a full copy).
param(
    [switch]$Install,
    [switch]$Restore,
    [switch]$ProfileOnly,
    [string]$Snapshot = '',
    [string]$Release = '',
    [string]$Asi = "$(Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)\bin\Release\EnhancedSCCT.asi"
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
. "$PSScriptRoot\paths.ps1"
$paths = Get-ScctPaths
if (-not $Snapshot) { $Snapshot = $paths.Snapshot }
if (-not $Snapshot) { throw "no test snapshot: pass -Snapshot or set ""snapshot"" in $(Get-ScctConfigFile)" }
# The release users get (the GitHub 7z EnhancedLauncher.exe caches), unless -Release names another System folder
if (-not $Release -and $Install -and -not $ProfileOnly) { $Release = Get-ScctReleaseSystem $paths }
$game = $paths.Game
$sys = "$game\System"
$profilePath = $paths.Profile
$original = "$profilePath.mapedit-original"
$marker = "$Snapshot\installed.txt"

function Get-InstallProcesses {
    Get-Process splintercell3, UnrealEd, EnhancedSCCT_Reconstruct64 -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -and $_.Path.StartsWith("$sys\", [StringComparison]::OrdinalIgnoreCase) }
}

function Stop-Game {
    Get-InstallProcesses | ForEach-Object {
        Write-Output "stopping $($_.Name) $($_.Id)"
        $_.Kill()
        $_.WaitForExit(10000) | Out-Null
    }
}

if ($Install) {
    if (-not (Test-Path "$Snapshot\snapshot.json")) { throw "no snapshot in $Snapshot" }
    if (Test-Path $marker) { throw 'already installed (installed.txt exists); restore first' }
    if (Get-InstallProcesses) { throw 'the game or the editor is running' }
    if (Test-Path $original) { throw "$original exists" }
    if (Get-ScctInstallKind $paths) { throw 'the launcher has the mod installed; restore it first (EnhancedLauncher.exe)' }
    if (-not $ProfileOnly -and (-not $Release -or -not (Test-Path "$Release\plugins\SCCTEd.dll"))) { throw 'no Enhanced SCCT release: pass -Release <release>\System or set "release" in the settings file' }
    python "$Snapshot\snapshot.py" verify
    if ($LASTEXITCODE) { throw 'the install differs from the snapshot; not touching it' }
    Set-Content $marker (Get-Date -Format o)
    # The profile: the original moves aside, the game gets a copy that is thrown away
    [IO.Directory]::Move($profilePath, $original)
    Copy-Item $original $profilePath -Recurse
    if ($ProfileOnly) {
        Write-Output 'PROFILE READY: launcher will install the mod'
        return
    }
    # The release (with its editor), this repository's data, then this worktree's plugin
    Copy-Item "$Release\*" $sys -Recurse -Force
    Copy-Item "$repo\data\System\*" $sys -Recurse -Force
    Copy-Item $Asi "$sys\plugins\EnhancedSCCT.asi" -Force
    # Path tracing (the level dump) needs the 64-bit helper and the FidelityFX runtime
    Copy-Item "$repo\bin\Release\EnhancedSCCT_Reconstruct64.exe" "$sys\plugins" -Force -ErrorAction SilentlyContinue
    Copy-Item "$repo\external\fidelityfx\Kits\FidelityFX\signedbin\amd_fidelityfx_*_dx12.dll" "$sys\plugins" -Force -ErrorAction SilentlyContinue
    New-Item "$sys\plugins\EnhancedSCCT_first_boot.bin" -ItemType File -Force | Out-Null
    New-Item -ItemType Directory -Force "$game\Data\Maps\Remake" | Out-Null
    Write-Output "INSTALLED: release, data, $Asi; profile copy in place"
}

if ($Restore) {
    Stop-Game
    if (Test-Path $original) {
        if (Test-Path $profilePath) { Remove-Item -LiteralPath $profilePath -Recurse -Force }
        [IO.Directory]::Move($original, $profilePath)
    }
    python "$Snapshot\snapshot.py" restore
    if ($LASTEXITCODE) { throw 'RESTORE FAILED: the install differs from the snapshot' }
    Remove-Item $marker -ErrorAction SilentlyContinue
    Write-Output 'RESTORED: install and profile match the snapshot'
}

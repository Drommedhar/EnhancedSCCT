# Applies an edits bundle from the engine editor (edits.json, paste.t3d, meshes\*.ase; engine docs/map-bundle.md) in
# SCCTEd: loads the source map (a new map deletes its actors first), imports the meshes, pastes the actors, rebuilds
# BSP when brushes changed, applies lighting and saves a SEPARATE map file under Data\Maps\<Folder>\ (the original maps
# stay untouched). With -After it reloads the saved map and exports it as T3D for checks. The test install must be in
# place (game_install.ps1 -Install). Never pipe this through Select-Object -First.
param(
    [Parameter(Mandatory)][string]$Edits,
    # Data\Maps\<Folder>\<Name>.scl; [MapRemake] Folder=<Folder> makes the game load it in place of the stock map
    [string]$Folder = 'Remake',
    [string]$Name = '',
    [string]$StartAt = '',
    [string]$After = '',
    # Rebuild existing navigation meshes. Automatic for authored patrols.
    [switch]$Paths,
    # The source map's level.t3d; a new map deletes its world class by class (default: export_bundle.ps1's bundle)
    [string]$Level = '',
    [string]$Label = 'apply'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
# Windows PowerShell leaves $PSScriptRoot empty in a child script's parameter defaults: pass them
$runnerArgs = @('-Out', "$repo\build\mapedit", '-Asi', "$repo\bin\Release\EnhancedSCCT.asi")
$game = 'D:\SteamLibrary\steamapps\common\Splintercell Chaos Theory'
$Edits = [IO.Path]::GetFullPath($Edits)
if ($Folder -match '\.\.|^[\\/]|:') { throw 'Folder must be a subfolder of Data\Maps' }
New-Item -ItemType Directory -Force "$game\Data\Maps\$Folder" | Out-Null
$commands = "$Edits\apply_commands.txt"
$extra = @('--folder', $Folder)
if ($Name) { $extra += @('--name', $Name) }
if ($After) { $extra += @('--after', [IO.Path]::GetFullPath($After)) }
if ($StartAt) { $extra += @('--start', [IO.Path]::GetFullPath($StartAt)) }
if ($Paths) { $extra += '--paths' }
if (-not $Level) {
    $source = (Get-Content "$Edits\edits.json" -Raw | ConvertFrom-Json).sourceMap
    $Level = "$repo\build\mapedit\bundle\$source\level.t3d"
}
if (Test-Path $Level) { $extra += @('--level', [IO.Path]::GetFullPath($Level)) }
python (Join-Path $PSScriptRoot 'bundle.py') apply $Edits $commands @extra
if ($LASTEXITCODE) { throw 'writing the command file failed' }
& powershell -NoProfile -File (Join-Path $PSScriptRoot 'run_editor.ps1') @runnerArgs -CommandFile $commands -Label $Label
exit $LASTEXITCODE

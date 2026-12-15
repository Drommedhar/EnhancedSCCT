# Exports a map as a map bundle for the engine editor (engine docs/map-bundle.md): the level as T3D (every actor), every
# static mesh it references as ASE, the base textures of their materials and bundle.json with hashes. Two SCCTEd runs
# through run_editor.ps1; the test install must be in place (game_install.ps1 -Install). Never pipe this through
# Select-Object -First.
param(
    [string]$Map = '01_Lighthouse',
    [string]$Out = "$(Split-Path (Split-Path $PSScriptRoot -Parent) -Parent)\build\mapedit\bundle\01_Lighthouse",
    # extract_textures.py output (all_mesh_textures.csv and the PNGs; default: "textures" in the settings file, else
    # build\extracted_textures when it exists); empty skips textures
    [string]$Textures = 'auto',
    # A level material for new meshes (must resolve in SCCTEd)
    [string]$Material = '',
    [string]$Label = 'bundle'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
# Windows PowerShell leaves $PSScriptRoot empty in a child script's parameter defaults: pass them
$runnerArgs = @('-Out', "$repo\build\mapedit", '-Asi', "$repo\bin\Release\EnhancedSCCT.asi")
. "$PSScriptRoot\paths.ps1"
$paths = Get-ScctPaths
$game = $paths.Game
if ($Textures -eq 'auto') { $Textures = if (Test-Path -LiteralPath "$($paths.Textures)\all_mesh_textures.csv") { $paths.Textures } else { '' } }
$helper = Join-Path $PSScriptRoot 'bundle.py'
$runner = Join-Path $PSScriptRoot 'run_editor.ps1'
$Out = [IO.Path]::GetFullPath($Out)
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
New-Item -ItemType Directory -Force "$Out\meshes" | Out-Null
$cmds = "$Out\cmds"
New-Item -ItemType Directory -Force $cmds | Out-Null

# Pass 1: the whole level as T3D (EDIT COPY of every actor, captured by the plugin)
@"
MAP LOAD FILE=..\Data\Maps\$Map.scl
ACTOR SELECT ALL
PLUGIN COPYT3D FILE="$Out\level.t3d"
QUIT
"@ | Set-Content "$cmds\t3d.txt" -Encoding utf8
& powershell -NoProfile -File $runner @runnerArgs -CommandFile "$cmds\t3d.txt" -Label "$Label`_t3d"
if ($LASTEXITCODE -or -not (Test-Path "$Out\level.t3d")) { throw 'the T3D export failed' }

# Pass 2: every referenced static mesh as ASE
python $helper meshes "$Out\level.t3d" $Out "$Map.scl" "$cmds\meshes.txt"
if ($LASTEXITCODE) { throw 'listing the meshes failed' }
& powershell -NoProfile -File $runner @runnerArgs -CommandFile "$cmds\meshes.txt" -Label "$Label`_meshes" -TimeoutSec 900
if ($LASTEXITCODE) { throw 'the mesh export failed' }

# Textures and bundle.json
$extra = @()
if ($Textures) { $extra += @('--textures', $Textures) }
if ($Material) { $extra += @('--material', $Material) }
python $helper manifest $Out $Map "$Map.scl" --game $game @extra
if ($LASTEXITCODE) { throw 'writing bundle.json failed' }
Write-Output "BUNDLE: $Out"

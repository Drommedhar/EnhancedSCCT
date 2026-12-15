param(
    [Parameter(Mandatory)][string]$Edits,
    [string]$Level = "$PSScriptRoot\..\..\build\mapedit\bundle\01_Lighthouse\level.t3d",
    [switch]$ValidateOnly,
    [int]$PlaySeconds = 120,
    [string]$Walk = ''
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$work = "$root\build\mapedit"
$label = "play_$PID"
$log = "$Edits\play.log"
$marker = "$Edits\verified"
Remove-Item -LiteralPath $marker -ErrorAction SilentlyContinue
try {
    $data = Get-Content "$Edits\edits.json" -Raw | ConvertFrom-Json
    if ($data.sourceMap -notmatch '^[0-9]{2}_[A-Za-z0-9_]+$' -or ($data.mode -ne 'new' -and !(Test-Path -LiteralPath $Level))) {
        throw 'Play requires a mission name and its source level.t3d'
    }
    . "$PSScriptRoot\paths.ps1"
    $installKind = Get-ScctInstallKind (Get-ScctPaths)
    if (!$installKind) { throw 'Install the mod first (EnhancedLauncher.exe Install)' }
    if (Get-Process splintercell3,UnrealEd -ErrorAction Ignore) { throw 'Close the game and SCCTEd first' }
    $folder = if ($data.mode -eq 'new') { 'Template' } else { 'Remake' }
    $after = "$Edits\reload.t3d"
    'Applying through SCCTEd' | Set-Content $log
    & "$PSScriptRoot\apply_edits.ps1" -Edits $Edits -Folder $folder -Name $data.sourceMap -Level $Level -After $after -StartAt "$Edits\camera.txt" -Label $label -Paths >> $log
    if ($LASTEXITCODE -or !(Select-String -Quiet 'EDITOR_COMMANDS_DONE' $log)) {
        if ($installKind -eq 'test' -and (Select-String -Quiet 'EDITOR_EXITED|COMMANDS_TIMEOUT' $log)) {
            & "$PSScriptRoot\game_install.ps1" -Restore > "$work\$label.restore"
        }
        throw "Apply failed. See $work\$label"
    }
    $nav = Select-String 'NavMesh build .*: (\d+) nav meshes, (\d+) rebuilt, 0 NavMeshActors without one' "$work\$label\SCCTEd.log" | Select-Object -Last 1
    if (!$nav -or $nav.Matches[0].Groups[1].Value -ne $nav.Matches[0].Groups[2].Value -or
        $nav.Matches[0].Groups[1].Value -eq '0') { throw 'Could not verify navigation rebuild' }
    $nav.Line | Add-Content $log
    'SCCTEd saved and checked the separate map' | Set-Content $marker
    if ($ValidateOnly) { exit 0 }
    "Starting $($data.sourceMap) at the authored player start" | Add-Content $log
    & pwsh -NoProfile -File "$PSScriptRoot\run_game.ps1" -Direct -Map $data.sourceMap -Demo '' -Remake 1 -RemakeFolder $folder -TraceAI 150 -DisplayMode 1 -SettleSec 20 -TimeoutSec 300 -Label $label -Walk $Walk -AfterMs ($PlaySeconds * 1000) -Interactive >> $log
    if (Select-String -Quiet 'ExitCode=-(?!1\))' $log) {
        if ($installKind -eq 'test') { & "$PSScriptRoot\game_install.ps1" -Restore > "$work\$label.restore" }
        throw "Game crashed. See $work\game\$label.log"
    }
    $trace = "$work\game\$label.log"
    if ($LASTEXITCODE -or !(Select-String -Quiet 'TraceSam: Sam at' $trace) -or
        !(Select-String -Quiet 'ButtonPrompts: interaction view' $trace) -or
        !(Select-String -Quiet 'MapRemake: .* -> ' $trace)) { throw 'Edited gameplay did not start' }
    Select-String 'Trace(AI|Trigger|Device|Objectives|Sam):|MapRemake:' $trace | ForEach-Object Line | Set-Content "$Edits\trace.txt"
}
catch {
    $_.Exception.Message | Add-Content $log
    exit 1
}

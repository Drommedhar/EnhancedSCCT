# Tests Get-ScctReleaseSystem (paths.ps1) offline with a small archive in place of the pinned GitHub release.
#   powershell -File tools\mapedit\test_release_cache.ps1 [-Archive <Enhanced-SCCT-v1.0.7z>]
# -Archive also unpacks the real cached release into a temporary folder and checks its SCCTEd.dll is the GitHub build.
param([string]$Archive = '')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\paths.ps1"
$failures = 0
function Check($ok, $what) {
    if ($ok) { Write-Output "PASS $what" } else { Write-Output "FAIL $what"; $script:failures++ }
}
function Sha($file) { (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() }

$root = Join-Path ([IO.Path]::GetTempPath()) ('scct-release-test-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $root | Out-Null
$pinned = $ScctRelease
try {
    # A stand-in release: System\plugins\SCCTEd.dll in a zip, pinned by its size and SHA-256
    $tree = Join-Path $root 'tree'
    New-Item -ItemType Directory -Force "$tree\System\plugins" | Out-Null
    Set-Content -LiteralPath "$tree\System\plugins\SCCTEd.dll" 'not a dll' -NoNewline
    $zip = Join-Path $root 'fixture.zip'
    & "$env:SystemRoot\System32\tar.exe" -a -cf $zip -C $tree System
    $script:ScctRelease = [pscustomobject]@{
        Url = 'http://127.0.0.1:9/unused'; File = 'Enhanced-SCCT-v1.0.7z'; Sha256 = (Sha $zip)
        Bytes = (Get-Item -LiteralPath $zip).Length; Editor = (Sha "$tree\System\plugins\SCCTEd.dll")
    }

    # The cached archive is checked and unpacked once
    $cache = Join-Path $root 'cache'
    New-Item -ItemType Directory $cache | Out-Null
    Copy-Item -LiteralPath $zip (Join-Path $cache 'Enhanced-SCCT-v1.0.7z')
    $paths = [pscustomobject]@{ Release = $cache }
    $system = Get-ScctReleaseSystem $paths
    Check ($system -eq (Join-Path $cache "unpacked-$($ScctRelease.Sha256.Substring(0, 12))\System")) 'the cache unpacks to unpacked-<sha>\System'
    Check (Test-Path -LiteralPath "$system\plugins\SCCTEd.dll") 'the unpacked release has SCCTEd.dll'
    Check (Test-Path -LiteralPath "$system\..\complete.txt") 'the unpacked release is marked complete'
    Check (-not (Get-ChildItem -LiteralPath $cache -Directory -Filter 'unpack-*')) 'no staging folder is left'
    $stamp = (Get-Item -LiteralPath "$system\plugins\SCCTEd.dll").LastWriteTimeUtc
    Start-Sleep -Milliseconds 50
    Check ((Get-ScctReleaseSystem $paths) -eq $system -and (Get-Item -LiteralPath "$system\plugins\SCCTEd.dll").LastWriteTimeUtc -eq $stamp) 'the second call reuses the unpacked release'

    # An unpacked folder without complete.txt (an interrupted unpack) is replaced
    Remove-Item -LiteralPath "$system\..\complete.txt"
    Remove-Item -LiteralPath "$system\plugins\SCCTEd.dll"
    $again = Get-ScctReleaseSystem $paths
    Check ((Test-Path -LiteralPath "$again\plugins\SCCTEd.dll") -and (Test-Path -LiteralPath "$again\..\complete.txt")) 'an incomplete unpack is redone'

    # A cached archive that is not the pinned release is refused, and nothing is unpacked from it
    $bad = Join-Path $root 'bad'
    New-Item -ItemType Directory $bad | Out-Null
    Set-Content -LiteralPath (Join-Path $bad 'Enhanced-SCCT-v1.0.7z') 'corrupt' -NoNewline
    $refused = $false
    try { Get-ScctReleaseSystem ([pscustomobject]@{ Release = $bad }) | Out-Null } catch { $refused = $_.Exception.Message -match 'not the pinned release' }
    Check $refused 'a corrupt cached archive is refused'
    Check (-not (Get-ChildItem -LiteralPath $bad -Directory)) 'nothing is unpacked from a corrupt archive'

    # A configured unpacked release is used as it is; another SCCTEd.dll build gets a warning
    $other = Join-Path $root 'other'
    New-Item -ItemType Directory -Force "$other\System\plugins" | Out-Null
    Set-Content -LiteralPath "$other\System\plugins\SCCTEd.dll" 'another build' -NoNewline
    $warnings = $null
    $used = Get-ScctReleaseSystem ([pscustomobject]@{ Release = $other }) -WarningVariable warnings -WarningAction SilentlyContinue
    Check ($used -eq "$other\System") 'an unpacked release folder is used as it is'
    Check ($warnings -and "$warnings" -match 'not the GitHub release') 'another SCCTEd.dll build is warned about'

    # No Downloads lookup: Get-ScctPaths defaults to the launcher's cache
    $config = Join-Path $root 'config.json'
    Set-Content -LiteralPath $config '{"game": "C:\\nowhere"}'
    $saved = $env:ENHANCED_SCCT_CONFIG
    $env:ENHANCED_SCCT_CONFIG = $config
    try {
        $threw = $false
        try { Get-ScctPaths | Out-Null } catch { $threw = $true }
        Check $threw 'a missing game still fails first'
    } finally { $env:ENHANCED_SCCT_CONFIG = $saved }
    $source = Get-Content -LiteralPath "$PSScriptRoot\paths.ps1" -Raw
    Check ($source -cnotmatch "'Downloads'|USERPROFILE") 'paths.ps1 does not look in Downloads'
    Check ($source -match [regex]::Escape("Join-Path `$env:LOCALAPPDATA 'EnhancedSCCT\release\v1.0'")) 'the default release folder is the launcher cache'

    # The real release, when given
    if ($Archive) {
        $script:ScctRelease = $pinned
        $real = Join-Path $root 'real'
        New-Item -ItemType Directory $real | Out-Null
        Copy-Item -LiteralPath $Archive (Join-Path $real 'Enhanced-SCCT-v1.0.7z')
        $warnings = $null
        $system = Get-ScctReleaseSystem ([pscustomobject]@{ Release = $real }) -WarningVariable warnings
        Check ((Sha "$system\plugins\SCCTEd.dll") -eq $pinned.Editor -and -not $warnings) 'the GitHub release unpacks with its SCCTEd.dll build'
    }
}
finally {
    $script:ScctRelease = $pinned
    Remove-Item -LiteralPath $root -Recurse -Force -ErrorAction SilentlyContinue
}
if ($failures) { Write-Output "RELEASE CACHE TEST FAILED ($failures)"; exit 1 }
Write-Output 'RELEASE CACHE TEST PASSED'

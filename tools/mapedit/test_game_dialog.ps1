param([string]$VerifiedImage)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\game_dialog.ps1"

function New-SplashFixture {
    $bounds = [GameDialog+Rect]@{Left=960; Top=480; Right=1600; Bottom=960}
    return [GameDialog]@{
        ClassName='#32770'; Owner=[IntPtr]::Zero; Title=''
        ChildCount=1; ChildClass='Static'; ChildId=1024
        ChildTitle=''; ChildStyle=0x5000000e; Bounds=$bounds; ChildBounds=$bounds
    }
}

if (!(New-SplashFixture).IsSplashLayout()) { throw 'Verified splash layout rejected' }
$changes = @{
    ClassName='Other'; Owner=[IntPtr]1; Title='Error'; ChildCount=2
    ChildClass='Button'; ChildId=0; ChildTitle='OK'; ChildStyle=0x50000000
    Bounds=[GameDialog+Rect]::new(); ChildBounds=[GameDialog+Rect]::new()
}
foreach ($key in $changes.Keys) {
    $dialog = New-SplashFixture
    $dialog.$key = $changes[$key]
    if ($dialog.IsSplashLayout()) { throw "Accepted unexpected $key" }
}
$empty = New-SplashFixture
$empty.ChildCount = 0
if ($empty.IsSplashLayout()) { throw 'Accepted an empty dialog' }
$bitmap = [Drawing.Bitmap]::new(640, 480)
try {
    if (Test-GameSplashPixels $bitmap) { throw 'Accepted blank pixels' }
} finally { $bitmap.Dispose() }
if ($VerifiedImage) {
    $image = [Drawing.Bitmap]::new((Resolve-Path $VerifiedImage).Path)
    try {
        if (!(Test-GameSplashPixels $image)) { throw 'Rejected verified image' }
        $pixel = $image.GetPixel(10, 10)
        $image.SetPixel(10, 10, [Drawing.Color]::FromArgb(($pixel.R -bxor 1), $pixel.G, $pixel.B))
        if (Test-GameSplashPixels $image) { throw 'Accepted a one-bit difference' }
    } finally { $image.Dispose() }
}
function Test-GameSplashWindow([GameDialog]$Dialog) {
    return $Dialog.IsSplashLayout()
}
$known = New-SplashFixture
if (Get-GameDialogState @()) { throw 'Reported a nonexistent dialog' }
if ((Get-GameDialogState @($known)) -ne 'VerifiedSplash') { throw 'Did not wait for splash' }
if ((Get-GameDialogState @($known, $empty)) -notlike 'HWND=*') { throw 'Splash hid blank unknown dialog' }
Write-Output 'Game dialog tests passed'

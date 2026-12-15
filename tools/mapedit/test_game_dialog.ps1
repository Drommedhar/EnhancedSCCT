param([string]$VerifiedImage)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\game_dialog.ps1"

function New-SplashFixture {
    $bounds = [GameDialog+Rect]@{Left=960; Top=480; Right=1600; Bottom=960}
    return [GameDialog]@{
        ClassName='#32770'; Owner=[IntPtr]::Zero; Title=''
        ProcessId=16140; ChildProcessId=16140; ThreadId=42608; ChildThreadId=42608
        Module=0x10900000; ChildModule=0x10900000
        ChildCount=1; ChildClass='Static'; ChildId=1024
        ChildTitle=''; ChildStyle=0x5000000e; Bounds=$bounds; ChildBounds=$bounds
    }
}

if (!(New-SplashFixture).IsSplashLayout()) { throw 'Verified splash layout rejected' }
$changes = @{
    ClassName='Other'; Owner=[IntPtr]1; Title='Error'; ChildCount=2
    ChildProcessId=1; ChildThreadId=1; ChildModule=1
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
$loading = New-SplashFixture
$loading.ChildBounds = [GameDialog+Rect]@{Left=960; Top=480; Right=983; Bottom=501}
if (!$loading.IsSplashCandidate() -or $loading.IsSplashLayout()) { throw 'Incorrect startup bounds check' }
if (Confirm-GameSplash $loading) { throw 'Accepted unfinished bitmap without proof' }
$loading.ChildBounds = [GameDialog+Rect]@{Left=960; Top=480; Right=984; Bottom=501}
if ($loading.IsSplashCandidate()) { throw 'Accepted arbitrary bitmap bounds' }
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class SplashFixture {
    [DllImport("kernel32.dll")] public static extern IntPtr GetModuleHandleW(IntPtr name);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr CreateWindowExW(uint ex,string cls,string title,uint style,int x,int y,int w,int h,IntPtr parent,IntPtr menu,IntPtr module,IntPtr lp);
    [DllImport("user32.dll")] public static extern bool DestroyWindow(IntPtr h);
}
"@
$module=[SplashFixture]::GetModuleHandleW([IntPtr]::Zero)
$h=[SplashFixture]::CreateWindowExW(0,'#32770','',0x80000000u,0,0,640,480,0,0,$module,0)
try {
    $child=[SplashFixture]::CreateWindowExW(0,'Static','',0x5000000eu,0,0,640,480,$h,1024,$module,0)
    $d=[GameDialog]::Find($PID) | Where-Object Handle -eq $h
    if ($d.Module -ne $module.ToInt64()) { throw "Truncated window module" }
    if (!$d.IsSplashLayout()) {throw 'Expected hidden splash fixture'}
    if (Test-GameSplashWindow $d) { throw 'Blank bitmap passed' }
} finally { [void][SplashFixture]::DestroyWindow($h) }

function Test-GameSplashWindow([GameDialog]$Dialog) {
    return $Dialog.IsSplashLayout()
}
$known = New-SplashFixture
if (Get-GameDialogState @()) { throw 'Reported a nonexistent dialog' }
if ((Get-GameDialogState @($known)) -ne 'VerifiedSplash') { throw 'Did not wait for splash' }
if ((Get-GameDialogState @($known, $empty)) -notlike 'HWND=*') { throw 'Splash hid blank unknown dialog' }
Write-Output 'Game dialog tests passed'

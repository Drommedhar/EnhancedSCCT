Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Collections.Generic;
using System.Text;
using System.Runtime.InteropServices;
public class GameDialog {
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc p, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumProc p, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder sb, int max);
    [DllImport("user32.dll")] static extern IntPtr GetWindow(IntPtr h, uint which);
    [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowLongW(IntPtr h, int index);
    [DllImport("user32.dll")] static extern IntPtr GetWindowLongPtrW(IntPtr h, int index);
    static long Instance(IntPtr h) {
        return IntPtr.Size == 8 ? GetWindowLongPtrW(h, -6).ToInt64() : GetWindowLongW(h, -6);
    }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out Rect bounds);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    public struct Rect { public int Left, Top, Right, Bottom; }
    public IntPtr Handle, Owner;
    public uint ProcessId, ThreadId, ChildProcessId, ChildThreadId;
    public long Module, ChildModule;
    public IntPtr ChildHandle;
    public Rect Bounds, ChildBounds;
    public int ChildCount, ChildId;
    public uint ChildStyle;
    public string ClassName, Title, ChildClass, ChildTitle;
    static string Read(IntPtr h, bool cls) {
        var sb = new StringBuilder(1024);
        if (cls) GetClassName(h, sb, sb.Capacity);
        else GetWindowText(h, sb, sb.Capacity);
        return sb.ToString();
    }
    public bool IsSplashCandidate() {
        return ClassName == "#32770" && Owner == IntPtr.Zero && Title == "" &&
            ProcessId != 0 && ProcessId == ChildProcessId && ThreadId != 0 && ThreadId == ChildThreadId &&
            Module != 0 && Module == ChildModule &&
            ChildCount == 1 && ChildClass == "Static" && ChildId == 1024 &&
            ChildTitle == "" && (ChildStyle & 0x1f) == 0x0e &&
            Bounds.Right-Bounds.Left == 640 && Bounds.Bottom-Bounds.Top == 480 &&
            (Bounds.Equals(ChildBounds) ||
             (ChildBounds.Left == Bounds.Left && ChildBounds.Top == Bounds.Top &&
              ChildBounds.Right-ChildBounds.Left == 23 && ChildBounds.Bottom-ChildBounds.Top == 21));
    }
    public bool IsSplashLayout() {
        return IsSplashCandidate() && Bounds.Equals(ChildBounds);
    }
    public static GameDialog[] Find(uint targetPid) {
        var dialogs = new List<GameDialog>();
        EnumWindows((h, l) => {
            uint pid; uint tid = GetWindowThreadProcessId(h, out pid);
            if (pid != targetPid || Read(h, true) != "#32770") return true;
            var d = new GameDialog { Handle=h, ProcessId=pid, ThreadId=tid, Module=Instance(h), Owner=GetWindow(h, 4), ClassName="#32770", Title=Read(h, false) };
            GetWindowRect(h, out d.Bounds);
            EnumChildWindows(h, (child, cl) => {
                d.ChildCount++;
                d.ChildHandle=child;
                d.ChildThreadId=GetWindowThreadProcessId(child, out d.ChildProcessId);
                d.ChildModule=Instance(child);
                d.ChildClass=Read(child, true);
                d.ChildTitle=Read(child, false);
                d.ChildId=GetDlgCtrlID(child);
                d.ChildStyle=GetWindowLongW(child, -16);
                GetWindowRect(child, out d.ChildBounds);
                return true;
            }, IntPtr.Zero);
            dialogs.Add(d);
            return true;
        }, IntPtr.Zero);
        return dialogs.ToArray();
    }
}
"@

function Test-GameSplashPixels([Drawing.Bitmap]$Bitmap) {
    if ($Bitmap.Width -ne 640 -or $Bitmap.Height -ne 480) { return $false }
    $rect = [Drawing.Rectangle]::new(0, 0, 640, 480)
    $data = $Bitmap.LockBits($rect, 'ReadOnly', 'Format24bppRgb')
    try {
        if ($data.Stride -ne 1920) { return $false }
        $bytes = [byte[]]::new(1920 * 480)
        [Runtime.InteropServices.Marshal]::Copy($data.Scan0, $bytes, 0, $bytes.Length)
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            # GDI stores the verified splintercell3logo.bmp pixels in BGR order.
            $digest = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-', '')
            return $digest -eq '782baa7b6e5d964f8562d325048f46ab6325373017caceccc4cd7ac3fd1290e2'
        } finally { $sha.Dispose() }
    } finally { $Bitmap.UnlockBits($data) }
}

function Test-GameSplashWindow([GameDialog]$Dialog) {
    if (!$Dialog.IsSplashLayout()) { return $false }
    $image = [Drawing.Bitmap]::new(640, 480)
    try {
        $graphics = [Drawing.Graphics]::FromImage($image)
        try {
            $dc = $graphics.GetHdc()
            try { $ok = [GameDialog]::PrintWindow($Dialog.Handle, $dc, 2) }
            finally { $graphics.ReleaseHdc($dc) }
        } finally { $graphics.Dispose() }
        return $ok -and (Test-GameSplashPixels $image)
    } finally { $image.Dispose() }
}

function Write-SplashObservation([GameDialog]$Dialog, [bool]$Verified, [string]$Log) {
    if (!$Log) { return }
    [ordered]@{
        time = [datetime]::Now.ToString('o')
        hwnd = $Dialog.Handle.ToInt64()
        child = $Dialog.ChildHandle.ToInt64()
        pid = $Dialog.ProcessId
        tid = $Dialog.ThreadId
        module = $Dialog.Module
        owner = $Dialog.Owner.ToInt64()
        childPid = $Dialog.ChildProcessId
        childTid = $Dialog.ChildThreadId
        childModule = $Dialog.ChildModule
        childCount = $Dialog.ChildCount
        childClass = $Dialog.ChildClass
        bounds = $Dialog.Bounds
        childBounds = $Dialog.ChildBounds
        childStyle = $Dialog.ChildStyle
        childId = $Dialog.ChildId
        exactImage = $Verified
    } | ConvertTo-Json -Compress | Add-Content -LiteralPath $Log
}

function Confirm-GameSplash([GameDialog]$Dialog, [string]$Log) {
    if (!$Dialog.IsSplashCandidate()) {
        Write-SplashObservation $Dialog $false $Log
        return $false
    }
    $ok = Test-GameSplashWindow $Dialog
    Write-SplashObservation $Dialog $ok $Log
    if ($ok) { return $true }
    # The bitmap control starts at 23 by 21 before the resource sets its final bounds.
    Start-Sleep -Milliseconds 60
    foreach ($current in [GameDialog]::Find($Dialog.ProcessId)) {
        if ($current.Handle -eq $Dialog.Handle -and $current.ChildHandle -eq $Dialog.ChildHandle) {
            $ok = Test-GameSplashWindow $current
            Write-SplashObservation $current $ok $Log
            return $ok
        }
    }
    return $false
}

function Get-GameDialogState([GameDialog[]]$Dialogs, [string]$Log) {
    foreach ($dialog in $dialogs) {
        if (!(Confirm-GameSplash $dialog $Log)) {
            return "HWND=$($dialog.Handle) title=$($dialog.Title) children=$($dialog.ChildCount) child=$($dialog.ChildTitle)"
        }
    }
    if ($dialogs.Length) { return 'VerifiedSplash' }
}

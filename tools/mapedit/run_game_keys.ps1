# The MenuKeys type of run_game.ps1 (keys and mouse moves into the game window only)
if (-not ("MenuKeys" -as [type])) {
Add-Type @"
using System;
using System.Runtime.InteropServices;
using System.Threading;
public class MenuKeys {
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool attach);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags, int dx, int dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    // A left click at a screen point, in the game's window (the path tracing editor's controls)
    public static bool Click(IntPtr game, int x, int y) {
        if (!Focus(game)) return false;
        SetCursorPos(x, y);
        mouse_event(0x0001, 1, 0, 0, UIntPtr.Zero);
        Thread.Sleep(120);
        mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
        Thread.Sleep(80);
        mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
        Thread.Sleep(120);
        return true;
    }
    // Relative mouse moves into the game's window: steps of dx every ms milliseconds
    public static bool Turn(IntPtr game, int dx, int steps, int ms) {
        if (!Focus(game)) return false;
        for (int i = 0; i < steps; ++i) {
            if (GetForegroundWindow() != game) return false;
            mouse_event(0x0001, dx, 0, 0, UIntPtr.Zero);
            Thread.Sleep(ms);
        }
        return true;
    }
    // The same up and down: steps of dy (negative: up)
    public static bool Pitch(IntPtr game, int dy, int steps, int ms) {
        if (!Focus(game)) return false;
        for (int i = 0; i < steps; ++i) {
            if (GetForegroundWindow() != game) return false;
            mouse_event(0x0001, 0, dy, 0, UIntPtr.Zero);
            Thread.Sleep(ms);
        }
        return true;
    }
    // Holds a movement key (W A S D, by scan code) in the game's window for ms milliseconds
    public static bool Hold(IntPtr game, char c, int ms) {
        if (!Focus(game)) return false;
        char u = Char.ToUpper(c);
        byte scan = u == 'W' ? (byte)0x11 : u == 'A' ? (byte)0x1E : u == 'S' ? (byte)0x1F : (byte)0x20;
        keybd_event((byte)u, scan, 0x8, UIntPtr.Zero);
        Thread.Sleep(ms);
        keybd_event((byte)u, scan, 0x8 | 0x2, UIntPtr.Zero);
        Thread.Sleep(500);
        return true;
    }
    // A movement key down or up (W A S D, by scan code), for a burst taken while walking
    public static bool Move(IntPtr game, char c, bool down) {
        if (!Focus(game)) return false;
        char u = Char.ToUpper(c);
        byte scan = u == 'W' ? (byte)0x11 : u == 'A' ? (byte)0x1E : u == 'S' ? (byte)0x1F : (byte)0x20;
        keybd_event((byte)u, scan, down ? 0x8u : 0xAu, UIntPtr.Zero);
        return true;
    }
    public static bool Focus(IntPtr game) {        IntPtr fg = GetForegroundWindow();
        if (fg == game) return true;
        uint pid; uint fgThread = GetWindowThreadProcessId(fg, out pid); uint me = GetCurrentThreadId();
        AttachThreadInput(me, fgThread, true);
        SetForegroundWindow(game);
        AttachThreadInput(me, fgThread, false);
        Thread.Sleep(150);
        return GetForegroundWindow() == game;
    }
    // Only into the game's own window: nothing goes to whatever else has the focus
    public static bool Send(IntPtr game, string keys) {
        foreach (char c in keys) {
            if (!Focus(game)) return false;
            byte vk = c == ' ' ? (byte)0x20 : c == '~' ? (byte)0x13 : c == '^' ? (byte)0x21 : c == '$' ? (byte)0x23 : c == '!' ? (byte)0x77 : c == '#' ? (byte)0x7A : c == '%' ? (byte)0x78 : c == '&' ? (byte)0x74 : (byte)Char.ToUpper(c);
            byte scan = c == ' ' ? (byte)0x39 : c == '~' ? (byte)0x45 : c == '^' ? (byte)0x49 : c == '$' ? (byte)0x4F : c == '!' ? (byte)0x42 : c == '#' ? (byte)0x57 : c == '%' ? (byte)0x43 : c == '&' ? (byte)0x3F : (byte)0x1F;
            if (c == '@') { vk = 13; scan = 28; } // Enter
            if (c == '>') { vk = 40; scan = 80; } // Down
            if (c == '[') { vk = 37; scan = 75; } // Left
            if (c == ']') { vk = 39; scan = 77; } // Right
            if (c == '+') { vk = 9; scan = 15; } // Tab
            uint ext = (c == '^' || c == '$' || c == '>' || c == '[' || c == ']') ? 0x1u : 0u;
            keybd_event(vk, scan, 0x8 | ext, UIntPtr.Zero);
            Thread.Sleep(c == '@' || c == '>' ? 95 : 30);
            keybd_event(vk, scan, 0x8 | 0x2 | ext, UIntPtr.Zero);
            Thread.Sleep(350);
        }
        return true;
    }
}
"@
}

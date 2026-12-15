// Compiled with the runner's MapEditDialogs. Keep startup and modal windows on the same private desktop.
public static partial class MapEditDialogs {
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    struct Startup {
        public int size;
        public string reserved, desktop, title;
        public int x, y, width, height, columns, rows, fill, flags;
        public short show, bytes;
        public IntPtr data, input, output, error;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct ProcessHandles {
        public IntPtr process, thread;
        public int pid, tid;
    }
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern bool CreateProcess(string app, StringBuilder line, IntPtr processAttributes,
        IntPtr threadAttributes, bool inherit, int flags, IntPtr environment, string directory,
        ref Startup startup, out ProcessHandles handles);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr handle);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr CreateDesktop(string name, IntPtr device, IntPtr mode, int flags, uint access, IntPtr attributes);
    [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr desktop);
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr desktop, EnumProc callback, IntPtr data);
    static readonly string Name = "SCCT_" + Guid.NewGuid().ToString("N");
    static IntPtr desktop;

    public static void Start(string folder) {
        if (desktop == IntPtr.Zero) desktop = CreateDesktop(Name, IntPtr.Zero, IntPtr.Zero, 0, 0x10000000, IntPtr.Zero);
        if (desktop == IntPtr.Zero) throw new System.ComponentModel.Win32Exception();
        var startup = new Startup { size = Marshal.SizeOf(typeof(Startup)), desktop = Name };
        var app = System.IO.Path.Combine(folder, "SplinterCell3.exe");
        var line = new StringBuilder("\"" + app + "\" -editor -eehidden");
        ProcessHandles handles;
        if (!CreateProcess(app, line, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, folder, ref startup, out handles))
            throw new System.ComponentModel.Win32Exception();
        CloseHandle(handles.thread);
        CloseHandle(handles.process);
    }

    public static void Release() {
        if (desktop != IntPtr.Zero) CloseDesktop(desktop);
        desktop = IntPtr.Zero;
    }
}

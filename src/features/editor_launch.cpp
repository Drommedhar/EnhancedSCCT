#include "stdafx.h"
#include <cstring>
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "editor_command_file.hpp"

#include <deque>

// Launches the editor through SCCTEd.dll when GIsEditor is set.
// The editor needs the game's GIsEditor store disabled, shared viewport device release skipped,
// and the splash redirected to EdSplash.bmp.

static Config::Value bEditor("Editor", "Enabled", false);
static Config::String sEditorCommandFile("Editor", "CommandFile", "EditorCommands.txt");

namespace
{
    bool CommandLineHas(const wchar_t* flag)
    {
        const wchar_t* cmd = GetCommandLineW();
        if (!cmd)
            return false;

        std::wstring line(cmd);
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(flag) != std::wstring::npos;
    }

    using RegisterFn = void* (__cdecl*)();
    using ReportFn   = int   (__cdecl*)();
    using DispatchMessageW_t = LRESULT (WINAPI*)(const MSG* message);
    using EditorExec_t = int (__thiscall*)(void* self, const wchar_t* command, void* output);

    constexpr size_t EditorEngineExecThisOffset = 40;
    constexpr size_t EditorEngineExecSlot = 0;
    constexpr uintptr_t EditorEngineExecRva = 0x15C60;
    constexpr uintptr_t EditorEngineGlobalRva = 0x27F90C;
    constexpr UINT EditorCommandMessage = WM_APP + 0x3A1;

    constexpr size_t    GIsEditorStoreSize = 6;                        // MOV [GIsEditor], ESI
    uintptr_t           g_gIsEditorStore = 0;

    bool DisableGIsEditorStore()
    {
        auto pattern = hook::pattern("F7 D8 1B C0 40 8B F7 A3 ? ? ? ? 89 35 ? ? ? ? 89 1D ? ? ? ? 74 1D");
        if (pattern.size() != 1 || *pattern.get_first<int*>(14) != &scct::GIsEditor)
        {
            spdlog::error("EditorLaunch: pattern for the GIsEditor store not found - not patched");
            return false;
        }

        auto at = pattern.get_first<uint8_t>(12);
        g_gIsEditorStore = reinterpret_cast<uintptr_t>(at);

        DWORD previous = 0;
        if (!VirtualProtect(at, GIsEditorStoreSize, PAGE_EXECUTE_READWRITE, &previous))
            return false;
        std::fill(at, at + GIsEditorStoreSize, 0x90);
        VirtualProtect(at, GIsEditorStoreSize, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), at, GIsEditorStoreSize);
        return true;
    }

    constexpr size_t    ViewportDeviceReleaseJz = 5;                   // the JZ over the release
    uintptr_t           g_viewportDeviceRelease = 0;                   // WM_DESTROY's release of the shared device

    bool SkipViewportDeviceRelease()
    {
        auto pattern = hook::pattern("8B 4E 60 85 C9 74 05 8B 11 FF 52 6C");
        if (pattern.size() != 1)
        {
            spdlog::error("EditorLaunch: pattern for the WM_DESTROY RenDev release not found - not patched");
            return false;
        }

        auto at = pattern.get_first<uint8_t>(0);
        g_viewportDeviceRelease = reinterpret_cast<uintptr_t>(at);

        DWORD previous = 0;
        if (!VirtualProtect(at + ViewportDeviceReleaseJz, 1, PAGE_EXECUTE_READWRITE, &previous))
            return false;
        at[ViewportDeviceReleaseJz] = 0xEB;                            // JZ +5 -> JMP +5
        VirtualProtect(at + ViewportDeviceReleaseJz, 1, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), at + ViewportDeviceReleaseJz, 1);
        return true;
    }

    const wchar_t       EdSplashName[] = L"EdSplash.bmp";
    const wchar_t       EmptyName[]    = L"";
    uintptr_t           g_splashLogoPush = 0;
    uintptr_t           g_splashPackagePush = 0;

    bool UseEditorSplash()
    {
        auto pattern = hook::pattern("68 ? ? ? ? 8D 4D 8C 8B F8 E8 ? ? ? ? 50 8D 45 AC 50 68 ? ? ? ? 8D 4D 9C E8");
        if (pattern.size() != 1 || wcscmp(*pattern.get_first<const wchar_t*>(1), L"Logo.bmp") != 0)
        {
            spdlog::error("EditorLaunch: pattern for the splash-name pushes not found - splash left as the game's");
            return false;
        }

        auto logo = pattern.get_first<uint8_t>(0);
        auto pkg  = pattern.get_first<uint8_t>(0x14);
        g_splashLogoPush    = reinterpret_cast<uintptr_t>(logo);
        g_splashPackagePush = reinterpret_cast<uintptr_t>(pkg);

        auto patch = [](uint8_t* at, const wchar_t* text)
        {
            DWORD previous = 0;
            if (!VirtualProtect(at + 1, 4, PAGE_EXECUTE_READWRITE, &previous))
                return false;
            const uint32_t value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(text));
            std::memcpy(at + 1, &value, 4);
            VirtualProtect(at + 1, 4, previous, &previous);
            FlushInstructionCache(GetCurrentProcess(), at + 1, 4);
            return true;
        };
        return patch(logo, EdSplashName) && patch(pkg, EmptyName);
    }

    HMODULE   g_editorDll = nullptr;
    ReportFn  g_report    = nullptr;
    DispatchMessageW_t g_dispatchMessageW = nullptr;
    std::mutex g_commandMutex;
    std::deque<std::wstring> g_commands;
    std::filesystem::path g_commandRunningPath;
    std::filesystem::path g_commandDonePath;
    std::atomic<bool> g_commandFileClaimed = false;

    std::string Utf8(const std::wstring& text)
    {
        int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string result(size > 0 ? static_cast<size_t>(size) : 0, '\0');
        if (size > 0)
            WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
        return result;
    }

    struct WindowSearch { DWORD pid; HWND window; int64_t area; };

    BOOL CALLBACK FindEditorWindow_Hook(HWND window, LPARAM data)
    {
        auto& search = *reinterpret_cast<WindowSearch*>(data);
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        if (pid != search.pid || !IsWindowVisible(window) || GetParent(window))
            return TRUE;

        wchar_t className[128]{};
        GetClassNameW(window, className, static_cast<int>(std::size(className)));
        if (wcscmp(className, L"#32770") == 0)
            return TRUE;

        RECT rect{};
        if (!GetWindowRect(window, &rect))
            return TRUE;

        auto area = static_cast<int64_t>(rect.right - rect.left) * (rect.bottom - rect.top);
        if (area > search.area)
        {
            search.window = window;
            search.area = area;
        }
        return TRUE;
    }

    HWND FindEditorWindow()
    {
        WindowSearch search{ GetCurrentProcessId(), nullptr, 0 };
        EnumWindows(FindEditorWindow_Hook, reinterpret_cast<LPARAM>(&search));
        return search.window;
    }

    BOOL CALLBACK FindEditorDialog_Hook(HWND window, LPARAM data)
    {
        auto& search = *reinterpret_cast<WindowSearch*>(data);
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        if (pid != search.pid || !IsWindowVisible(window))
            return TRUE;

        wchar_t className[128]{};
        GetClassNameW(window, className, static_cast<int>(std::size(className)));
        if (wcscmp(className, L"#32770") == 0)
        {
            search.window = window;
            return FALSE;
        }
        return TRUE;
    }

    bool HasEditorDialog()
    {
        WindowSearch search{ GetCurrentProcessId(), nullptr, 0 };
        EnumWindows(FindEditorDialog_Hook, reinterpret_cast<LPARAM>(&search));
        return search.window != nullptr;
    }

    bool ReadEditorCommandFile(const std::filesystem::path& path, std::vector<std::wstring>& commands)
    {
        std::error_code ec;
        auto size = std::filesystem::file_size(path, ec);
        if (ec || size > 1 * 1024 * 1024)
        {
            spdlog::error("EditorCommands: cannot read {} (size {}, error {})", path, size, ec.message());
            return false;
        }

        std::ifstream input(path, std::ios::binary);
        std::string bytes(static_cast<size_t>(size), '\0');
        if (!input || !input.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        {
            spdlog::error("EditorCommands: read failed for {}", path);
            return false;
        }
        if (bytes.starts_with("\xEF\xBB\xBF"))
            bytes.erase(0, 3);

        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
        if (chars <= 0 && !bytes.empty())
        {
            spdlog::error("EditorCommands: {} is not valid UTF-8", path);
            return false;
        }

        std::wstring wide(chars > 0 ? static_cast<size_t>(chars) : 0, L'\0');
        if (chars > 0)
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), wide.data(), chars);
        commands = EditorCommandFile::Parse(wide);
        return true;
    }

    EditorExec_t EditorExec(void* engine)
    {
        auto module = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"SCCTEd.dll"));
        auto* execInterface = static_cast<uint8_t*>(engine) + EditorEngineExecThisOffset;
        auto vtable = reinterpret_cast<uintptr_t*>(scct::VTableOf(execInterface));
        if (!module || !scct::IsReadable(vtable, (EditorEngineExecSlot + 1) * sizeof(uintptr_t)))
        {
            spdlog::error("EditorCommands: GEngine vtable is unavailable");
            return nullptr;
        }

        auto exec = vtable[EditorEngineExecSlot];
        auto expected = module + EditorEngineExecRva;
        if (exec != expected || !scct::IsReadable(reinterpret_cast<void*>(exec), 1))
        {
            spdlog::error("EditorCommands: UEditorEngine::Exec interface offset {} slot {} is {:08X}; expected SCCTEd+{:X} at {:08X}",
                EditorEngineExecThisOffset,
                EditorEngineExecSlot, exec, EditorEngineExecRva, expected);
            return nullptr;
        }
        return reinterpret_cast<EditorExec_t>(exec);
    }

    void* EditorEngineObject()
    {
        auto module = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"SCCTEd.dll"));
        auto global = reinterpret_cast<void**>(module + EditorEngineGlobalRva);
        return module && scct::IsReadable(global, sizeof(*global)) ? *global : nullptr;
    }

    void* EditorOutputDevice()
    {
        auto pattern = hook::pattern("8B 4D 14 8B 55 18 8B 45 1C 89 0D ? ? ? ?");
        if (pattern.size() != 1)
            return nullptr;

        auto* global = *pattern.get_first<void**>(0x0B);
        return global && scct::IsReadable(global, sizeof(*global)) ? *global : nullptr;
    }

    void FinishEditorCommandFile(bool success)
    {
        auto resultPath = std::filesystem::path(g_commandDonePath.wstring() + (success ? L"" : L".failed"));
        if (!g_commandRunningPath.empty() && !MoveFileExW(g_commandRunningPath.c_str(), resultPath.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            spdlog::error("EditorCommands: could not move {} to {} (error {})",
                g_commandRunningPath, resultPath, GetLastError());
        else
            spdlog::info("EditorCommands: command file {} as {}", success ? "completed" : "failed", resultPath);
        g_commandRunningPath.clear();
        g_commandDonePath.clear();
        g_commandFileClaimed = false;
    }

    void RunEditorCommand(HWND window)
    {
        std::wstring command;
        {
            std::lock_guard lock(g_commandMutex);
            if (g_commands.empty())
            {
                FinishEditorCommandFile(true);
                return;
            }
            command = std::move(g_commands.front());
            g_commands.pop_front();
        }

        if (_wcsicmp(command.c_str(), L"QUIT") == 0)
        {
            spdlog::info("EditorCommands: closing editor after command file");
            FinishEditorCommandFile(true);
            PostQuitMessage(0);
            return;
        }

        void* engine = EditorEngineObject();
        auto exec = engine ? EditorExec(engine) : nullptr;
        auto output = EditorOutputDevice();
        auto outputVtable = output && scct::IsReadable(output, sizeof(uintptr_t))
            ? *static_cast<uintptr_t*>(output)
            : 0;
        auto outputSerialize = outputVtable && scct::IsReadable(reinterpret_cast<void*>(outputVtable), sizeof(uintptr_t))
            ? *reinterpret_cast<uintptr_t*>(outputVtable)
            : 0;
        if (!exec || !output)
        {
            spdlog::error("EditorCommands: GEditor, Exec, or GLog is unavailable; command '{}' was not executed", Utf8(command));
            {
                std::lock_guard lock(g_commandMutex);
                g_commands.clear();
            }
            FinishEditorCommandFile(false);
            PostMessageW(window, WM_CLOSE, 0, 0);
            return;
        }

        spdlog::info("EditorCommands: executing '{}' through UEditorEngine::Exec at {:08X} on GEditor {:08X} (GEngine {:08X}), GLog {:08X}, vtable {:08X}, Serialize {:08X}",
            Utf8(command),
            reinterpret_cast<uintptr_t>(exec), reinterpret_cast<uintptr_t>(engine),
            reinterpret_cast<uintptr_t>(scct::GEngine), reinterpret_cast<uintptr_t>(output), outputVtable, outputSerialize);
        int result = exec(static_cast<uint8_t*>(engine) + EditorEngineExecThisOffset, command.c_str(), output);
        spdlog::info("EditorCommands: Exec('{}') -> {}", Utf8(command), result);

        if (!result)
        {
            spdlog::error("EditorCommands: Exec returned false; remaining commands were skipped");
            {
                std::lock_guard lock(g_commandMutex);
                g_commands.clear();
            }
            FinishEditorCommandFile(false);
            PostMessageW(window, WM_CLOSE, 0, 0);
            return;
        }

        bool more = false;
        {
            std::lock_guard lock(g_commandMutex);
            more = !g_commands.empty();
        }
        if (more)
            PostMessageW(window, EditorCommandMessage, 0, 0);
        else
            FinishEditorCommandFile(true);
    }

    LRESULT WINAPI DispatchMessageW_Hook(const MSG* message)
    {
        if (message && message->message == EditorCommandMessage)
        {
            spdlog::info("EditorCommands: command message dispatched to window {:08X}", reinterpret_cast<uintptr_t>(message->hwnd));
            RunEditorCommand(message->hwnd);
            return 0;
        }
        return g_dispatchMessageW(message);
    }

    bool InstallEditorCommandHook()
    {
        auto exe = GetModuleHandleW(nullptr);
        auto user32 = GetModuleHandleW(L"user32.dll");
        auto expected = user32 ? reinterpret_cast<DispatchMessageW_t>(GetProcAddress(user32, "DispatchMessageW")) : nullptr;
        auto imported = reinterpret_cast<DispatchMessageW_t>(Memory::ReadIAT(exe, "USER32.dll", "DispatchMessageW"));
        if (!expected || imported != expected || !Memory::WriteIAT(exe, "USER32.dll", "DispatchMessageW",
            reinterpret_cast<void*>(&DispatchMessageW_Hook)))
        {
            spdlog::error("EditorCommands: DispatchMessageW import unavailable or unexpected");
            return false;
        }

        g_dispatchMessageW = imported;
        return true;
    }

    DWORD WINAPI EditorCommandFileThread(LPVOID)
    {
        auto configured = std::filesystem::path(sEditorCommandFile.text);
        if (configured.empty() || configured.has_root_name() || configured.has_root_directory())
        {
            spdlog::error("EditorCommands: CommandFile must be relative to the ASI folder");
            return 0;
        }
        for (const auto& part : configured)
            if (part == L"..")
            {
                spdlog::error("EditorCommands: CommandFile cannot escape the ASI folder");
                return 0;
            }

        const auto commandPath = sAsiPath / configured;
        spdlog::info("EditorCommands: watching {}", commandPath);
        while (true)
        {
            if (!g_commandFileClaimed && GetFileAttributesW(commandPath.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                auto runningPath = std::filesystem::path(commandPath.wstring() + L".running");
                auto donePath = std::filesystem::path(commandPath.wstring() + L".done");
                if (!MoveFileExW(commandPath.c_str(), runningPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    Sleep(250);
                    continue;
                }

                g_commandFileClaimed = true;
                std::vector<std::wstring> commands;
                if (!ReadEditorCommandFile(runningPath, commands) || commands.empty())
                {
                    g_commandRunningPath = runningPath;
                    g_commandDonePath = donePath;
                    FinishEditorCommandFile(false);
                    continue;
                }

                {
                    std::lock_guard lock(g_commandMutex);
                    g_commands.assign(std::make_move_iterator(commands.begin()), std::make_move_iterator(commands.end()));
                }
                g_commandRunningPath = runningPath;
                g_commandDonePath = donePath;
                spdlog::info("EditorCommands: queued {} command(s)", commands.size());

                while (!g_report || g_report() < 60)
                    Sleep(250);

                HWND window = nullptr;
                while (!(window = FindEditorWindow()))
                    Sleep(250);
                if (HasEditorDialog())
                    spdlog::info("EditorCommands: waiting for modal editor dialogs to close");
                while (HasEditorDialog())
                    Sleep(250);
                if (!PostMessageW(window, EditorCommandMessage, 0, 0))
                    spdlog::error("EditorCommands: could not post command message to {:08X} (error {})",
                        reinterpret_cast<uintptr_t>(window), GetLastError());
            }
            Sleep(250);
        }
    }

    void StartEditorCommandFile()
    {
        if (!InstallEditorCommandHook())
            return;

        auto thread = CreateThread(nullptr, 0, EditorCommandFileThread, nullptr, 0, nullptr);
        if (!thread)
            spdlog::error("EditorCommands: worker thread creation failed (error {})", GetLastError());
        else
            CloseHandle(thread);
    }

    DWORD WINAPI DelayedReport(LPVOID)
    {
        // Read-only report of the editor and engine state
        for (int pass = 1; pass <= 3; ++pass)
        {
            Sleep(5000);
            void* engine = scct::GEngine;
            uintptr_t vtable = engine ? *reinterpret_cast<uintptr_t*>(engine) : 0;
            int ticks = g_report ? g_report() : -1;
            spdlog::info("EditorLaunch: report {}: GEngine = {:08X} vptr {:08X} (GameEngine would be 110D61A0), GIsEditor = {}, editor ticks = {}",
                pass, reinterpret_cast<uintptr_t>(engine), vtable, scct::GIsEditor, ticks);
        }
        return 0;
    }
}

// Single test for whether editor launch was requested. Config is loaded before PreInit.
bool EditorLaunchRequested()
{
    return bEditor || CommandLineHas(L"-editor");
}

FEATURE(PostInit, EditorLaunch)
{
    const bool fromCommandLine = CommandLineHas(L"-editor");
    if (!EditorLaunchRequested())
        return;

    spdlog::info("EditorLaunch: requested by {} (GIsEditor was {}, GEngine = {:08X})",
        fromCommandLine ? "-editor on the command line" : "[Editor] Enabled", scct::GIsEditor,
        reinterpret_cast<uintptr_t>(scct::GEngine));

    // SCCTEd.dll calls into the exe at the Steam build's addresses.
    if (!scct::HasSteamLayout())
    {
        spdlog::error("EditorLaunch: this exe is not laid out like the Steam build SCCTEd.dll is linked against; "
                      "not loaded, GIsEditor left at {}", scct::GIsEditor);
        return;
    }

    auto dllPath = sAsiPath / "SCCTEd.dll";
    g_editorDll = LoadLibraryW(dllPath.c_str());
    if (!g_editorDll)
    {
        spdlog::error("EditorLaunch: could not load {} (error {}); GIsEditor left at {}. "
                    "Setting it without the class registered would fail to load Editor.EditorEngine.",
            dllPath, GetLastError(), scct::GIsEditor);
        return;
    }

    auto registerFn = reinterpret_cast<RegisterFn>(GetProcAddress(g_editorDll, "SCCTEd_Register"));
    g_report        = reinterpret_cast<ReportFn>(GetProcAddress(g_editorDll, "SCCTEd_Report"));
    if (!registerFn)
    {
        spdlog::error("EditorLaunch: {} has no SCCTEd_Register export; GIsEditor left at {}", dllPath, scct::GIsEditor);
        return;
    }

    if (!DisableGIsEditorStore())
    {
        spdlog::error("EditorLaunch: the exe's own GIsEditor = 0 would undo the switch; GIsEditor left at {}", scct::GIsEditor);
        return;
    }
    spdlog::info("EditorLaunch: GIsEditor store at {:08X} disabled (6 bytes verified, now NOP)", g_gIsEditorStore);

    // The editor runs without this, but closing a viewport then releases the shared render device.
    if (SkipViewportDeviceRelease())
        spdlog::info("EditorLaunch: viewport WM_DESTROY device release at {:08X} skipped (12 bytes verified, JZ -> JMP at {:08X})",
            g_viewportDeviceRelease, g_viewportDeviceRelease + ViewportDeviceReleaseJz);

    if (UseEditorSplash())
        spdlog::info("EditorLaunch: splash is EdSplash.bmp (pushes at {:08X} / {:08X} verified and redirected)",
            g_splashLogoPush, g_splashPackagePush);

    // The flag must be set before registering the editor classes.
    scct::GIsEditor = 1;
    void* editorClass = registerFn();

    spdlog::info("EditorLaunch: GIsEditor = {}, SCCTEd_Register() = {:08X} ({})",
        scct::GIsEditor, reinterpret_cast<uintptr_t>(editorClass), editorClass ? "registered" : "FAILED - expect the branch to fail");

    CloseHandle(CreateThread(nullptr, 0, DelayedReport, nullptr, 0, nullptr));
    if (editorClass)
        StartEditorCommandFile();
}

#include "stdafx.h"
#include <cstring>
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "ue_reflect.hpp"
#include "editor_command_file.hpp"
#include "editor_launch.hpp"
#include "sced_locate.hpp"
#include "pathtracing/pt_device.hpp"

#include <atomic>
#include <deque>
#include <set>
#include "scctedit/properties.hpp"
#include "scctedit/catalog.hpp"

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

    struct WindowSearch { DWORD pid; HWND window; int64_t area; HWND frame = nullptr; };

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
        // UnrealEd's frame class (SplinterCell3UnrealWEditorFrame): its log window or a browser can be larger
        if (std::wstring_view(className).ends_with(L"WEditorFrame"))
            search.frame = window;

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

    // The main frame: the window of UnrealEd's frame class, else the largest visible one. It is remembered once found
    // by class, because the SCCTEd link hides it.
    HWND FindEditorWindow(bool frameOnly = false)
    {
        static std::atomic<HWND> frame = nullptr;
        if (HWND known = frame.load(); known && IsWindow(known))
            return known;
        WindowSearch search{ GetCurrentProcessId(), nullptr, 0 };
        EnumWindows(FindEditorWindow_Hook, reinterpret_cast<LPARAM>(&search));
        if (search.frame)
            frame = search.frame;
        return search.frame || frameOnly ? search.frame : search.window;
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

    // The SCCTEd.dll addresses for the loaded build (sced_locate.hpp), found once per module and logged
    struct LocatedScctEd
    {
        uintptr_t module = 0;
        ScctEdLocate::Addresses found;
    };

    const LocatedScctEd* ScctEdAddresses()
    {
        static std::mutex mutex;
        static LocatedScctEd located;
        auto module = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"SCCTEd.dll"));
        if (!module)
            return nullptr;
        std::lock_guard lock(mutex);
        if (located.module == module)
            return &located;

        auto* bytes = reinterpret_cast<const uint8_t*>(module);
        uint32_t nt = scct::IsReadable(bytes + 0x3C, 4) ? *reinterpret_cast<const uint32_t*>(bytes + 0x3C) : 0;
        uint32_t size = nt < 0x1000 && scct::IsReadable(bytes + nt + 24 + 56, 4)
            ? *reinterpret_cast<const uint32_t*>(bytes + nt + 24 + 56) : 0;
        auto image = size && scct::IsReadable(bytes, size) ? ScctEdLocate::Parse(bytes, size, module) : std::nullopt;
        if (!image)
        {
            spdlog::error("EditorLaunch: SCCTEd.dll at {:08X} has no readable PE image; the editor cannot run commands", module);
            return nullptr;
        }
        located = {module, ScctEdLocate::Locate(*image)};
        auto& found = located.found;
        spdlog::info("EditorLaunch: SCCTEd.dll {} (PE timestamp {:08X}, image {:X}): GEditor +{:X}, Exec +{:X}, "
                     "MakePatrolInfo +{:X}, nav factory +{:X}, brush CSG +{:X}",
            found.build, image->timestamp, image->imageSize, found.editorGlobal, found.exec, found.patrolInfo,
            found.navMeshFactory, found.csg);
        auto list = [](const std::vector<std::string>& names) {
            std::string text;
            for (auto& name : names)
                text += (text.empty() ? "" : ", ") + name;
            return text;
        };
        if (!found.fromTable.empty())
            spdlog::warn("EditorLaunch: SCCTEd.dll patterns missed {}; using the known build's addresses", list(found.fromTable));
        if (!found.missing.empty())
            spdlog::error("EditorLaunch: unsupported SCCTEd.dll build (PE timestamp {:08X}, image {:X}): {} not found. "
                          "Install SCCTEd.dll from the Enhanced SCCT v1.0 release through EnhancedLauncher.exe.",
                image->timestamp, image->imageSize, list(found.missing));
        return &located;
    }

    EditorExec_t EditorExec(void* engine)
    {
        auto located = ScctEdAddresses();
        auto* execInterface = static_cast<uint8_t*>(engine) + EditorEngineExecThisOffset;
        auto vtable = reinterpret_cast<uintptr_t*>(scct::VTableOf(execInterface));
        if (!located || !scct::IsReadable(vtable, (EditorEngineExecSlot + 1) * sizeof(uintptr_t)))
        {
            spdlog::error("EditorCommands: GEngine vtable is unavailable");
            return nullptr;
        }

        auto exec = vtable[EditorEngineExecSlot];
        auto expected = located->found.exec ? located->module + located->found.exec : 0;
        if (!expected || exec != expected || !scct::IsReadable(reinterpret_cast<void*>(exec), 1))
        {
            spdlog::error("EditorCommands: UEditorEngine::Exec interface offset {} slot {} is {:08X}; expected SCCTEd+{:X} at {:08X}",
                EditorEngineExecThisOffset,
                EditorEngineExecSlot, exec, located->found.exec, expected);
            return nullptr;
        }
        return reinterpret_cast<EditorExec_t>(exec);
    }

    void* EditorEngineObject()
    {
        auto located = ScctEdAddresses();
        if (!located || !located->found.editorGlobal)
            return nullptr;
        auto global = reinterpret_cast<void**>(located->module + located->found.editorGlobal);
        return scct::IsReadable(global, sizeof(*global)) ? *global : nullptr;
    }

    void* EditorOutputDevice()
    {
        auto pattern = hook::pattern("8B 4D 14 8B 55 18 8B 45 1C 89 0D ? ? ? ?");
        if (pattern.size() != 1)
            return nullptr;

        auto* global = *pattern.get_first<void**>(0x0B);
        return global && scct::IsReadable(global, sizeof(*global)) ? *global : nullptr;
    }

    // EDIT COPY writes the selected actors as T3D through the exe's appClipboardCopy. While PLUGIN COPYT3D runs, the
    // exe's clipboard calls are answered here: the text is kept for the file and the user's clipboard is not touched.
    using OpenClipboard_t = BOOL (WINAPI*)(HWND);
    using ClipboardCall_t = BOOL (WINAPI*)();
    using SetClipboardData_t = HANDLE (WINAPI*)(UINT, HANDLE);
    OpenClipboard_t    g_openClipboard = nullptr;
    ClipboardCall_t    g_emptyClipboard = nullptr;
    ClipboardCall_t    g_closeClipboard = nullptr;
    SetClipboardData_t g_setClipboardData = nullptr;
    bool               g_captureClipboard = false;
    std::wstring       g_capturedText;

    // While PLUGIN PASTET3D runs, the clipboard reads of EDIT PASTE get a file's text instead
    using GetClipboardData_t = HANDLE (WINAPI*)(UINT);
    using IsClipboardFormatAvailable_t = BOOL (WINAPI*)(UINT);
    GetClipboardData_t           g_getClipboardData = nullptr;
    IsClipboardFormatAvailable_t g_isClipboardFormatAvailable = nullptr;
    bool                         g_feedClipboard = false;
    HGLOBAL                      g_fedWide = nullptr;
    HGLOBAL                      g_fedNarrow = nullptr;

    bool Clipboard() { return g_captureClipboard || g_feedClipboard; }
    BOOL WINAPI OpenClipboard_Hook(HWND owner) { return Clipboard() ? TRUE : g_openClipboard(owner); }
    BOOL WINAPI EmptyClipboard_Hook() { return Clipboard() ? TRUE : g_emptyClipboard(); }
    BOOL WINAPI CloseClipboard_Hook() { return Clipboard() ? TRUE : g_closeClipboard(); }

    HANDLE WINAPI GetClipboardData_Hook(UINT format)
    {
        if (!g_feedClipboard)
            return g_getClipboardData(format);
        spdlog::info("EditorCommands: paste reads clipboard format {}", format);
        return format == CF_UNICODETEXT ? g_fedWide : format == CF_TEXT ? g_fedNarrow : nullptr;
    }

    BOOL WINAPI IsClipboardFormatAvailable_Hook(UINT format)
    {
        if (!g_feedClipboard)
            return g_isClipboardFormatAvailable(format);
        spdlog::info("EditorCommands: paste asks for clipboard format {}", format);
        return format == CF_UNICODETEXT || format == CF_TEXT;
    }

    // The exe reads the clipboard's handle as the text's address (it never locks it): the memory must be fixed
    HGLOBAL GlobalText(const void* data, size_t bytes)
    {
        HGLOBAL memory = GlobalAlloc(GMEM_FIXED, bytes);
        if (memory)
            std::memcpy(memory, data, bytes);
        return memory;
    }

    HANDLE WINAPI SetClipboardData_Hook(UINT format, HANDLE data)
    {
        if (!g_captureClipboard)
            return g_setClipboardData(format, data);
        if (data && (format == CF_UNICODETEXT || (format == CF_TEXT && g_capturedText.empty())))
            if (const void* text = GlobalLock(data))
            {
                if (format == CF_UNICODETEXT)
                    g_capturedText = static_cast<const wchar_t*>(text);
                else
                {
                    const auto* narrow = static_cast<const char*>(text);
                    int chars = MultiByteToWideChar(CP_ACP, 0, narrow, -1, nullptr, 0);
                    g_capturedText.assign(chars > 1 ? static_cast<size_t>(chars - 1) : 0, L'\0');
                    if (chars > 1)
                        MultiByteToWideChar(CP_ACP, 0, narrow, -1, g_capturedText.data(), chars);
                }
                GlobalUnlock(data);
            }
        // The caller gave up the memory to the clipboard and only checks for a handle
        GlobalFree(data);
        return data;
    }

    bool InstallClipboardCapture()
    {
        auto exe = GetModuleHandleW(nullptr);
        auto user32 = GetModuleHandleW(L"user32.dll");
        if (!user32 || !g_editorDll)
            return false;
        auto hook = [&](HMODULE module, const char* name, void* detour, auto& original)
        {
            auto expected = GetProcAddress(user32, name);
            auto imported = Memory::ReadIAT(module, "USER32.dll", name);
            if (!expected || imported != reinterpret_cast<void*>(expected) || !Memory::WriteIAT(module, "USER32.dll", name, detour))
                return false;
            original = reinterpret_cast<std::remove_reference_t<decltype(original)>>(imported);
            return true;
        };
        return hook(exe, "OpenClipboard", reinterpret_cast<void*>(&OpenClipboard_Hook), g_openClipboard)
            && hook(exe, "EmptyClipboard", reinterpret_cast<void*>(&EmptyClipboard_Hook), g_emptyClipboard)
            && hook(exe, "CloseClipboard", reinterpret_cast<void*>(&CloseClipboard_Hook), g_closeClipboard)
            && hook(exe, "SetClipboardData", reinterpret_cast<void*>(&SetClipboardData_Hook), g_setClipboardData)
            && hook(exe, "GetClipboardData", reinterpret_cast<void*>(&GetClipboardData_Hook), g_getClipboardData)
            && hook(g_editorDll, "IsClipboardFormatAvailable", reinterpret_cast<void*>(&IsClipboardFormatAvailable_Hook),
                g_isClipboardFormatAvailable);
    }

    // PLUGIN PASTET3D FILE=<path>: EDIT PASTE of a UTF-8 T3D file (Begin Map ... End Map); the pasted actors stay selected
    int PasteT3D(EditorExec_t exec, void* execThis, void* output, const std::wstring& file)
    {
        if (file.empty() || !g_getClipboardData)
        {
            spdlog::error("EditorCommands: PLUGIN PASTET3D needs FILE= and the clipboard capture");
            return 0;
        }
        std::ifstream in(std::filesystem::path(file), std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (bytes.starts_with("\xEF\xBB\xBF"))
            bytes.erase(0, 3);
        int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
        if (!in.is_open() || chars <= 0)
        {
            spdlog::error("EditorCommands: {} is missing, empty or not UTF-8", Utf8(file));
            return 0;
        }
        std::wstring text(static_cast<size_t>(chars), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), text.data(), chars);
        // The editor's T3D reader splits lines at CR LF, as its copy writes them
        std::wstring wide;
        wide.reserve(text.size() + text.size() / 16);
        for (size_t i = 0; i < text.size(); ++i)
        {
            if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
                wide += L'\r';
            wide += text[i];
        }
        int narrowBytes = WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string narrow(narrowBytes > 0 ? static_cast<size_t>(narrowBytes) : 0, '\0');
        if (narrowBytes > 0)
            WideCharToMultiByte(CP_ACP, 0, wide.c_str(), -1, narrow.data(), narrowBytes, nullptr, nullptr);

        // The editor pastes from a message it posts, after Exec returns: the text stays fed until the next command
        g_fedWide = GlobalText(wide.c_str(), (wide.size() + 1) * sizeof(wchar_t));
        g_fedNarrow = GlobalText(narrow.c_str(), narrow.size());
        g_feedClipboard = true;
        int pasted = exec(execThis, L"EDIT PASTE", output);
        spdlog::info("EditorCommands: PLUGIN PASTET3D fed {} characters of {} to EDIT PASTE -> {}", wide.size(), Utf8(file), pasted);
        return pasted;
    }

    void StopFeedingClipboard()
    {
        if (!g_feedClipboard)
            return;
        g_feedClipboard = false;
        GlobalFree(g_fedWide);
        GlobalFree(g_fedNarrow);
        g_fedWide = g_fedNarrow = nullptr;
    }

    // PLUGIN COPYT3D FILE=<path>: EDIT COPY of the current selection, written to the file as UTF-8 T3D
    int CopyT3D(EditorExec_t exec, void* execThis, void* output, const std::wstring& file)
    {
        if (file.empty() || !g_setClipboardData)
        {
            spdlog::error("EditorCommands: PLUGIN COPYT3D needs FILE= and the clipboard capture");
            return 0;
        }
        g_capturedText.clear();
        g_captureClipboard = true;
        int copied = exec(execThis, L"EDIT COPY", output);
        g_captureClipboard = false;
        if (g_capturedText.empty())
        {
            spdlog::error("EditorCommands: EDIT COPY -> {} gave no text (is anything selected?)", copied);
            return 0;
        }
        auto bytes = Utf8(g_capturedText);
        std::ofstream out(std::filesystem::path(file), std::ios::binary);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out)
        {
            spdlog::error("EditorCommands: could not write {}", Utf8(file));
            return 0;
        }
        spdlog::info("EditorCommands: PLUGIN COPYT3D wrote {} characters ({} bytes) to {}", g_capturedText.size(), bytes.size(), Utf8(file));
        g_capturedText.clear();
        return 1;
    }

    bool ClearDoorPortals();

    namespace Batch
    {
        using namespace EditorObjects;

        bool MatchesPath(Object item, const std::string& path)
        {
            std::string remaining = path;
            while (item)
            {
                auto dot = remaining.rfind('.');
                if (_stricmp(remaining.c_str() + (dot + 1), NameOf(item))) return false;
                item = Field<Object>(item, ObjectOuter);
                if (dot == remaining.npos) return !item;
                remaining.resize(dot);
            }
            return false;
        }

        Object PropertyTarget(const std::string& actorName)
        {
            if (actorName.find('.') != std::string::npos)
            {
                auto leaf = actorName.substr(actorName.rfind('.') + 1);
                for (auto item : EditorCatalog::Loaded())
                    if (item && !_stricmp(NameOf(item), leaf.c_str())
                        && EditorCatalog::Derives(ClassOf(item), "Material") && MatchesPath(item, actorName))
                        return item;
                return nullptr;
            }
            Object actor = nullptr;
            auto actors = Field<scct::ScctTArray>(CurrentLevel(), LevelActors);
            if (actors.ArrayNum > 0 && actors.ArrayNum < 200000 && scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object)))
                for (auto item : std::span(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum)))
                    if (item && !_stricmp(NameOf(item), actorName.c_str())) { actor = item; break; }
            return actor;
        }

        // SCCTEd's New Material dialog creates the package and group. The editor's NEWOBJECT
        // path constructs a UObject with an FName, flags, template, error device and instance graph.
        bool NewMaterial(const std::wstring& command, const char* type)
        {
            using MakeName = int*(__thiscall*)(int*, const wchar_t*, int, int);
            using Package = Object(__cdecl*)(Object, const wchar_t*);
            using Construct = Object(__cdecl*)(Object, Object, int, int, Object, Object, Object);
            auto imports = EditorHost::ScctEd(&ScctEdLocate::Addresses::objectImports);
            auto error = EditorHost::ScctEd(&ScctEdLocate::Addresses::errorOutput);
            auto package = EditorCommandFile::Value(command, L"PACKAGE");
            auto group = EditorCommandFile::Value(command, L"GROUP");
            auto name = EditorCommandFile::Value(command, L"NAME");
            if (!imports || !error || package != L"MyLevel" || group.empty() || name.empty()) return false;
            auto makeName = Field<MakeName>(imports, 0);
            auto createPackage = Field<Package>(imports, 0x3c);
            auto construct = Field<Construct>(imports, 0x34);
            if (!makeName || !createPackage || !construct) return false;
            Object cls = nullptr;
            for (auto item : EditorCatalog::Loaded())
                if (item && MatchesPath(item, type) && !std::strcmp(NameOf(ClassOf(item)), "Class"))
                {
                    cls = item;
                    break;
                }
            if (!cls) return false;
            auto outer = createPackage(nullptr, package.c_str());
            if (!outer) return false;
            auto parent = createPackage(outer, group.c_str());
            if (!parent) return false;
            int id = 0;
            makeName(&id, name.c_str(), 1, 0);
            constexpr int publicStandalone = 0x80004;
            return id && construct(cls, parent, id, publicStandalone, nullptr, Field<Object>(Field<Object>(error, 0), 0), nullptr);
        }

        bool SetProperty(const std::wstring& command)
        {
            auto assignment = EditorCommandFile::Assignment(command);
            if (assignment.target.empty()) return false;
            auto target = PropertyTarget(Utf8(assignment.target));
            if (!target) return false;
            auto key = Utf8(assignment.property);
            bool written = false;
            EditorProperties::Visit(target, [&](const EditorProperties::Item& item, uint32_t) {
                if (_stricmp(key.c_str(), item.name.c_str())) return false;
                written = item.Write(target, assignment.value);
                spdlog::info("EditorCommands: {} -> {} ({})", Utf8(command), written, Utf8(item.Read()));
                return true;
            });
            return written;
        }
    }

    // A command of the command file or of the SCCTEd link: an UnrealEd command, or a PLUGIN verb
    int ExecuteCommand(EditorExec_t exec, void* execThis, void* output, const std::wstring& command)
    {
        auto verb = EditorCommandFile::PluginVerb(command);
        if (EditorCommandFile::StartsWithWord(command, L"OBJ NEW CLASS=Shader")) return Batch::NewMaterial(command, "Engine.Shader");
        if (EditorCommandFile::StartsWithWord(command, L"OBJ NEW CLASS=SCX_basic_material"))
            return Batch::NewMaterial(command, "Engine.SCX_basic_material");
        if (verb.empty())
            return exec(execThis, command.c_str(), output);
        if (verb == L"SETPROP") return Batch::SetProperty(command);
        if (verb == L"STARTAT" || verb == L"CHECKSTART")
            return EditorHost::StartAt(EditorCommandFile::Value(command, L"FILE"), verb == L"CHECKSTART");
        if (verb == L"BIND" || verb == L"CHECKBIND")
            return EditorHost::Bind(EditorCommandFile::Value(command, L"FILE"), verb == L"CHECKBIND");
        if (verb == L"PATROL" || verb == L"CHECKPATROL")
            return EditorHost::Patrol(EditorCommandFile::Value(command, L"FILE"), verb == L"CHECKPATROL");
        if (verb == L"WORLD")
            return EditorHost::World(EditorCommandFile::Value(command, L"FILE"));
        if (verb == L"CLEARDOORPORTALS")
            return ClearDoorPortals();
        if (verb == L"COPYT3D")
            return CopyT3D(exec, execThis, output, EditorCommandFile::Value(command, L"FILE"));
        if (verb == L"PASTET3D")
            return PasteT3D(exec, execThis, output, EditorCommandFile::Value(command, L"FILE"));
        if (verb == L"MENU")
        {
            // PLUGIN MENU ID=<n>: a main menu item, as if clicked (the frame may be hidden behind the engine editor)
            const int id = _wtoi(EditorCommandFile::Value(command, L"ID").c_str());
            HWND frame = FindEditorWindow();
            spdlog::info("EditorCommands: menu command {} to frame {:08X}", id, reinterpret_cast<uintptr_t>(frame));
            return id > 0 && frame && PostMessageW(frame, WM_COMMAND, MAKEWPARAM(id, 0), 0);
        }
        spdlog::error("EditorCommands: unknown plugin command '{}'", Utf8(verb));
        return 0;
    }

    void (*g_linkTick)() = nullptr;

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

    // A template keeps doors for the cooked navmesh but deletes their BSP portals.
    // EchelonLevelInfo caches these pointers and dereferences them during quicksave.
    bool ClearDoorPortals()
    {
        const auto* door = ue::FindClass("Echelon.EBaseDoor");
        const auto* brush = ue::FindClass("Engine.Brush");
        const auto portal = ue::FindProperty(door, "Portal", "ObjectProperty");
        if (!door || !brush || portal.offset < 0)
            return false;

        unsigned doors = 0, cleared = 0;
        bool valid = true;
        ue::ForEachObjectOfClass(door, [&](ue::ObjectRef ref) {
            const auto view = ref.Open();
            const auto linked = ue::Read<const void*>(view, portal);
            if (!linked || (*linked && !ue::IsA(*linked, brush)))
            {
                valid = false;
                return;
            }
            ++doors;
            if (*linked)
            {
                void* empty = nullptr;
                std::memcpy(const_cast<std::byte*>(view.data()) + portal.offset, &empty, sizeof(empty));
                ++cleared;
            }
        });
        spdlog::info("EditorCommands: cleared {} portals on {} doors", cleared, doors);
        return valid && doors != 0;
    }

    void AbortEditorCommands(HWND window)
    {
        {
            std::lock_guard lock(g_commandMutex);
            g_commands.clear();
        }
        FinishEditorCommandFile(false);
        PostMessageW(window, WM_CLOSE, 0, 0);
    }

    void RunEditorCommand(HWND window)
    {
        StopFeedingClipboard();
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
            AbortEditorCommands(window);
            return;
        }

        spdlog::info("EditorCommands: executing '{}' through UEditorEngine::Exec at {:08X} on GEditor {:08X} (GEngine {:08X}), GLog {:08X}, vtable {:08X}, Serialize {:08X}",
            Utf8(command),
            reinterpret_cast<uintptr_t>(exec), reinterpret_cast<uintptr_t>(engine),
            reinterpret_cast<uintptr_t>(scct::GEngine), reinterpret_cast<uintptr_t>(output), outputVtable, outputSerialize);
        auto* execThis = static_cast<uint8_t*>(engine) + EditorEngineExecThisOffset;
        auto verb = EditorCommandFile::PluginVerb(command);
        if (verb == L"WAIT")
        {
            // PLUGIN WAIT MS=<n>: lets the editor's own posted work (a paste, a rebuild) run before the next command
            const auto ms = std::clamp(_wtoi(EditorCommandFile::Value(command, L"MS").c_str()), 0, 60000);
            spdlog::info("EditorCommands: waiting {} ms", ms);
            std::thread([window, ms] { Sleep(static_cast<DWORD>(ms)); PostMessageW(window, EditorCommandMessage, 0, 0); }).detach();
            return;
        }
        int result = ExecuteCommand(exec, execThis, output, command);
        spdlog::info("EditorCommands: Exec('{}') -> {}", Utf8(command), result);

        if (!result)
        {
            spdlog::error("EditorCommands: Exec returned false; remaining commands were skipped");
            AbortEditorCommands(window);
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
        if (message && message->message == EditorHost::LinkMessage)
        {
            if (g_linkTick)
                g_linkTick();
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

                if (HasEditorDialog())
                    spdlog::info("EditorCommands: waiting for modal editor dialogs to close");
                // Startup dialogs and the splash can disappear while we wait.
                for (;;)
                {
                    if (HWND window = FindEditorWindow(true); window && !HasEditorDialog())
                    {
                        if (PostMessageW(window, EditorCommandMessage, 0, 0)) break;
                        spdlog::warn("EditorCommands: post failed (error {}), retrying", GetLastError());
                    }
                    Sleep(250);
                }
            }
            Sleep(250);
        }
    }

    void StartEditorCommandFile()
    {
        if (!InstallEditorCommandHook())
            return;
        if (!InstallClipboardCapture())
            spdlog::error("EditorCommands: clipboard imports unavailable or unexpected; PLUGIN COPYT3D and PASTET3D will fail");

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

int EditorHost::Execute(const std::wstring& command)
{
    StopFeedingClipboard();
    void* engine = EditorEngineObject();
    auto exec = engine ? EditorExec(engine) : nullptr;
    auto output = EditorOutputDevice();
    if (!exec || !output)
    {
        spdlog::error("EditorLink: GEditor, Exec or GLog is unavailable; '{}' was not executed", Utf8(command));
        return 0;
    }
    auto* execThis = static_cast<uint8_t*>(engine) + EditorEngineExecThisOffset;
    int result = ExecuteCommand(exec, execThis, output, command);
    spdlog::info("EditorLink: Exec('{}') -> {}", Utf8(command), result);
    return result;
}

HWND EditorHost::MainWindow() { return FindEditorWindow(); }
bool EditorHost::Ready() { return g_report && g_report() >= 60; }
void* EditorHost::EditorEngine() { return EditorEngineObject(); }

void* EditorHost::ScctEd(uint32_t ScctEdLocate::Addresses::* which)
{
    auto located = ScctEdAddresses();
    if (!located || !(located->found.*which))
        return nullptr;
    return reinterpret_cast<void*>(located->module + located->found.*which);
}
void EditorHost::SetLinkTick(void (*tick)()) { g_linkTick = tick; }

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

    if (CommandLineHas(L"-eelink=") || CommandLineHas(L"-eehidden"))
        pt::Device::InstallEditor();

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

    // -eelink=<channel>: the engine editor started this editor as its hidden backend (scctedit_link.cpp)
    if (const wchar_t* cmd = GetCommandLineW(); editorClass && cmd)
    {
        std::wstring line(cmd);
        if (auto at = line.find(L"-eelink="); at != std::wstring::npos)
        {
            auto channel = line.substr(at + 8);
            channel = channel.substr(0, channel.find_first_of(L" \t\""));
            StartEditorLink(channel);
        }
    }
}

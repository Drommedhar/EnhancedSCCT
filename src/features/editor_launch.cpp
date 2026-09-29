#include "stdafx.h"
#include <cstring>
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

// Launches the editor through SCCTEd.dll when GIsEditor is set.
// The editor needs the game's GIsEditor store disabled, shared viewport device release skipped,
// and the splash redirected to EdSplash.bmp.

static Config::Value bEditor("Editor", "Enabled", false);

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
            dllPath.string(), GetLastError(), scct::GIsEditor);
        return;
    }

    auto registerFn = reinterpret_cast<RegisterFn>(GetProcAddress(g_editorDll, "SCCTEd_Register"));
    g_report        = reinterpret_cast<ReportFn>(GetProcAddress(g_editorDll, "SCCTEd_Report"));
    if (!registerFn)
    {
        spdlog::error("EditorLaunch: {} has no SCCTEd_Register export; GIsEditor left at {}", dllPath.string(), scct::GIsEditor);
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
}

#include "stdafx.h"
#include "common.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

namespace
{
    bool UccRequested()
    {
        const wchar_t* cmd = GetCommandLineW();
        if (!cmd)
            return false;
        std::wstring line(cmd);
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(L" -ucc") != std::wstring::npos;
    }

    using UccMainFn = int(__cdecl*)(const wchar_t* cmdLine);
}

namespace
{
    SafetyHookMid g_uccRun{};
    uintptr_t g_uccRunAt = 0;

    void UccRun(SafetyHookContext&)
    {
        auto dllPath = sAsiPath / "SCCTUcc.dll";
        spdlog::info("UccLaunch: at {:08X} (natives registered); loading {}", g_uccRunAt, dllPath.string());
        HMODULE dll = LoadLibraryW(dllPath.c_str());
        auto uccMain = dll ? reinterpret_cast<UccMainFn>(GetProcAddress(dll, "SCCTUcc_Main")) : nullptr;
        int code = 3;
        if (!uccMain)
            spdlog::error("UccLaunch: cannot load {} or its SCCTUcc_Main (error {}); exiting with 3", dllPath.string(), GetLastError());
        else
        {
            code = uccMain(GetCommandLineW());
            spdlog::info("UccLaunch: SCCTUcc_Main returned {}; ending the process", code);
        }
        spdlog::default_logger()->flush();

        // The engine never starts in UCC mode, so use TerminateProcess instead of ExitProcess.
        TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
    }
}

FEATURE(PostInit, UccLaunch)
{
    if (!UccRequested())
        return;

    if (!scct::HasSteamLayout())
    {
        spdlog::error("UccLaunch: this exe is not laid out like the Steam build SCCTUcc.dll is linked against - exiting with 7");
        spdlog::default_logger()->flush();
        TerminateProcess(GetCurrentProcess(), 7);
    }

    auto pattern = hook::pattern("A1 ? ? ? ? 6A 00 BB 01 00 00 00 53"); // 10926474
    if (pattern.size() != 1)
    {
        spdlog::error("UccLaunch: pattern for the MOV EAX after the last native registration not found - exiting with 5");
        spdlog::default_logger()->flush();
        TerminateProcess(GetCurrentProcess(), 5);
    }
    g_uccRunAt = reinterpret_cast<uintptr_t>(pattern.get_first(0));
    g_uccRun = safetyhook::create_mid(reinterpret_cast<void*>(g_uccRunAt), UccRun);
    spdlog::info("UccLaunch: -ucc on the command line; the compiler runs at {:08X} ({})", g_uccRunAt, g_uccRun ? "hooked" : "HOOK FAILED");
    if (!g_uccRun)
    {
        spdlog::default_logger()->flush();
        TerminateProcess(GetCurrentProcess(), 6);
    }
}

#include "stdafx.h"
#include "feature.hpp"

// Steam injects the overlay renderer but does not start its UI process, so the overlay key does nothing
// until something starts it. CreateProcess avoids ShellExecute's modal dialog when the file is missing.

constexpr bool bSteamOverlay = true;

namespace
{
    constexpr const wchar_t* OverlayUI     = L"gameoverlayui64.exe";
    constexpr uint64_t       DefaultGameId = 13570;

    DWORD SteamPid()
    {
        DWORD pid = 0;
        DWORD size = sizeof(pid);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"pid",
                RRF_RT_REG_DWORD, nullptr, &pid, &size) != ERROR_SUCCESS)
            return 0;

        return pid;
    }

    // Steam sets this for whatever it launched, including a non-Steam shortcut, whose ID is not the app's
    uint64_t GameId()
    {
        wchar_t id[32];
        DWORD length = GetEnvironmentVariableW(L"SteamGameId", id, static_cast<DWORD>(std::size(id)));
        if (length == 0 || length >= std::size(id))
            return DefaultGameId;

        uint64_t value = wcstoull(id, nullptr, 10);
        return value ? value : DefaultGameId;
    }
}

FEATURE(PostInit, SteamOverlay)
{
    if (!bSteamOverlay)
        return;

    HMODULE renderer = GetModuleHandleW(L"GameOverlayRenderer.dll");
    if (!renderer)
    {
        spdlog::info("SteamOverlay: GameOverlayRenderer.dll is not loaded, overlay UI not started");
        return;
    }

    wchar_t rendererPath[MAX_PATH];
    if (!GetModuleFileNameW(renderer, rendererPath, MAX_PATH))
    {
        spdlog::error("SteamOverlay: could not get the path of GameOverlayRenderer.dll, overlay UI not started");
        return;
    }

    DWORD steamPid = SteamPid();
    if (!steamPid)
    {
        spdlog::error("SteamOverlay: no Steam process ID in the registry, overlay UI not started");
        return;
    }

    auto exe = std::filesystem::path(rendererPath).parent_path() / OverlayUI;
    auto gameId = GameId();
    auto commandLine = std::format(L"\"{}\" -steampid {} -pid {} -gameid {} -manuallyclearframes 0",
        exe.wstring(), steamPid, GetCurrentProcessId(), gameId);

    STARTUPINFOW startup{ sizeof(startup) };
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION process{};

    if (!CreateProcessW(exe.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
    {
        DWORD error = GetLastError();
        spdlog::error("SteamOverlay: could not start {} (error {}), overlay UI not started", exe.string(), error);
        return;
    }

    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    spdlog::info("SteamOverlay: started {} (pid {}) for Steam pid {}, game ID {}",
        exe.filename().string(), process.dwProcessId, steamPid, gameId);
}

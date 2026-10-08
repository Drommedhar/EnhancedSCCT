#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

#include <unordered_set>

// The retail DARE library still builds every error message, but its reporter was compiled out, so load failures are
// silent. Each unique message is logged once, and with -dareerrors also shown in a message box.

constexpr bool bDareErrors = true;

namespace
{
    constexpr int32_t ErrorCodes = 0x2C;   // entries in the per-code gate DisplayErrorEx tests
    constexpr int32_t FirstWarning = 7;    // codes below are the library's fatal errors

    using ErrorText_t = const char*(__cdecl*)(int32_t code);

    SafetyHookInline g_displayError{};
    SafetyHookInline g_displayErrorEx{};
    ErrorText_t      g_errorText = nullptr;
    const int32_t*   g_errorGate = nullptr;
    bool             g_showDialogs = false;

    // Logged but not shown in a message box. DARE reports this when the game makes calls after the library has shut down during exit.
    constexpr std::string_view Quiet[] = { "g_hMutexTool is NULL" };

    std::mutex                      g_shownLock;
    std::unordered_set<std::string> g_shown;

    void Report(int32_t code, const char* message)
    {
        const char* title = g_errorText(code);
        std::string text = message && scct::IsReadable(message, 1) ? message : "(no message)";

        {
            std::lock_guard lock(g_shownLock);
            if (!g_shown.insert(std::format("{}|{}", code, text)).second)
                return;
        }

        spdlog::error("DareErrors: [{}] {}: {}", code, title, text);

        if (!g_showDialogs || std::any_of(std::begin(Quiet), std::end(Quiet), [&](std::string_view quiet) { return text.starts_with(quiet); }))
            return;

        // Not under the lock: the box pumps messages, and the game can raise another error from inside it
        const UINT icon = code < FirstWarning ? MB_ICONERROR : MB_ICONWARNING;
        MessageBoxA(nullptr, text.c_str(), title, MB_OK | icon | MB_TOPMOST | MB_SETFOREGROUND);
    }

    bool DialogsRequested()
    {
        const wchar_t* cmd = GetCommandLineW();
        if (!cmd)
            return false;
        std::wstring line(cmd);
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(L" -dareerrors") != std::wstring::npos;
    }

    void __stdcall DisplayError_Hook(int32_t code, const char* message)
    {
        Report(code, message);
        g_displayError.stdcall<void>(code, message);
    }

    void __stdcall DisplayErrorEx_Hook(int32_t code, const char* message, int32_t mode)
    {
        if (code >= 0 && code < ErrorCodes && g_errorGate[code])
            Report(code, message);

        g_displayErrorEx.stdcall<void>(code, message, mode);
    }
}

FEATURE(PreInit, DareErrors)
{
    if (!bDareErrors)
        return;

    auto pattern = hook::pattern("8B 44 24 08 8B 4C 24 04 50 51 E8 ? ? ? ? 83 C4 04 50 E8 ? ? ? ? 83 C4 08 C2 08 00 CC CC 56 8B 74 24 08 8B 04 B5 ? ? ? ? 85 C0 74 22 8B 44 24 0C 50 56 E8 ? ? ? ? 83 C4 04 50 E8 ? ? ? ? 83 C4 08 C7 04 B5 ? ? ? ? 01 00 00 00 5E C2 0C 00");
    if (pattern.size() != 1)
    {
        spdlog::error("DareErrors: pattern not found, not installed");
        return;
    }

    auto displayError   = pattern.get_first(0);
    auto displayErrorEx = pattern.get_first(0x20);

    g_errorText = reinterpret_cast<ErrorText_t>(injector::GetBranchDestination(pattern.get_first(0x0A)).as_int());
    g_errorGate = *pattern.get_first<const int32_t*>(0x28);
    g_showDialogs = DialogsRequested();

    g_displayError   = safetyhook::create_inline(displayError, DisplayError_Hook);
    g_displayErrorEx = safetyhook::create_inline(displayErrorEx, DisplayErrorEx_Hook);

    spdlog::info("DareErrors: DisplayError hook at {:08X} {}, DisplayErrorEx hook at {:08X} {}, dialogs {}",
        reinterpret_cast<uintptr_t>(displayError), g_displayError ? "installed" : "FAILED",
        reinterpret_cast<uintptr_t>(displayErrorEx), g_displayErrorEx ? "installed" : "FAILED",
        g_showDialogs ? "on (-dareerrors)" : "off");
}

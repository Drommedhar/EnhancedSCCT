#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "logging.hpp"
#include "scct_globals.hpp"
#include <delayimp.h>

// GameInput.dll is delay-loaded because Windows 7 doesn't have it. When it can't be loaded, SDL's GameInputCreate fails
// and SDL uses XInput / raw input instead of the process raising a delay-load exception.
namespace
{
    HRESULT WINAPI GameInputCreateUnavailable(void** gameInput)
    {
        if (gameInput)
            *gameInput = nullptr;
        return E_NOTIMPL;
    }

    FARPROC WINAPI GameInputDelayLoadHook(unsigned notify, PDelayLoadInfo info)
    {
        if (_stricmp(info->szDll, "GameInput.dll") != 0)
            return nullptr;
        // Provide a fallback module to satisfy the delay-load helper, GameInputCreateUnavailable handles the unresolved import.
        if (notify == dliFailLoadLib)
            return reinterpret_cast<FARPROC>(baseModule);
        if (notify == dliNotePreGetProcAddress && info->hmodCur == baseModule)
            return reinterpret_cast<FARPROC>(&GameInputCreateUnavailable);
        return nullptr;
    }
}

extern "C" const PfnDliHook __pfnDliNotifyHook2 = GameInputDelayLoadHook;
extern "C" const PfnDliHook __pfnDliFailureHook2 = GameInputDelayLoadHook;

void Init()
{
    InitPaths();

    if (_stricmp(sExeName.c_str(), "SplinterCell3.exe") != 0)
        return;

    Logging::Initialize();
    Logging::LogSystemInfo();

    if (!scct::VerifyExe())
        return;

    Config::Read();
    Features::Start();
}

CEXP void InitializeASI()
{
    static std::once_flag flag;
    std::call_once(flag, Init);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        baseModule = hModule;
        InitializeASI();
    }
    return TRUE;
}

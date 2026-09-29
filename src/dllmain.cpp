#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "logging.hpp"
#include "scct_globals.hpp"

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

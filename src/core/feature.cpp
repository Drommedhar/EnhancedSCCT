#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

namespace
{
    struct Entry
    {
        Phase       phase;
        const char* name;
        FeatureFn   fn;
    };

    std::vector<Entry>& List()
    {
        static std::vector<Entry> list;
        return list;
    }

    // The script compiler (-ucc) ends the process before the engine starts, so it uses none of the game patches.
    bool SkippedForCompiler(const char* name)
    {
        static const bool compiling = []
        {
            std::wstring line(GetCommandLineW());
            std::transform(line.begin(), line.end(), line.begin(), ::towlower);
            return line.find(L" -ucc") != std::wstring::npos;
        }();
        if (!compiling)
            return false;
        for (auto kept : { "SafeMode", "UmdExtractedFiles", "UmdLooseFirst" })
            if (!strcmp(name, kept))
                return false;
        return true;
    }

    void Run(Phase phase)
    {
        int skipped = 0;
        for (auto& entry : List())
        {
            if (entry.phase != phase)
                continue;

            if (phase == Phase::PreInit && SkippedForCompiler(entry.name))
            {
                skipped++;
                continue;
            }

            spdlog::info("Feature: {}", entry.name);
            entry.fn();
        }
        if (skipped)
            spdlog::info("Features: -ucc on the command line, {} PreInit features the compiler does not use were skipped", skipped);
    }

    using ConfigFactory = void* (__cdecl*)();

    SafetyHookInline g_appInit;

    void __cdecl appInit_Hook(const uint16_t* package, const uint16_t* cmdLine, void* malloc, void* log,
                              void* error, void* warn, void* fileManager, ConfigFactory configFactory,
                              int requireConfig, void* streamManager)
    {
        g_appInit.ccall<void>(package, cmdLine, malloc, log, error, warn, fileManager, configFactory,
                              requireConfig, streamManager);

        spdlog::info("appInit returned");
        Run(Phase::PostInit);
    }
}

Feature::Feature(Phase phase, const char* name, FeatureFn fn)
{
    List().push_back({ phase, name, fn });
}

void Features::Start()
{
    // GConfig is zero in the file image and set by appInit, so it indicates whether appInit has run.
    // The other globals already point to static null devices before the entry point.
    const bool late = scct::GConfig != nullptr;

    Run(Phase::PreInit);

    if (late)
    {
        spdlog::error("appInit has already run (GConfig = {:08X}): PreInit patches to appInit are moot, "
                      "running PostInit now", reinterpret_cast<uintptr_t>(scct::GConfig));
        Run(Phase::PostInit);
        return;
    }

    g_appInit = safetyhook::create_inline(reinterpret_cast<void*>(scct::appInit_addr),
                                          reinterpret_cast<void*>(appInit_Hook));
    if (!g_appInit)
        spdlog::error("appInit hook failed at {:08X}: no PostInit feature will run", scct::appInit_addr);
    else
        spdlog::info("appInit hooked at {:08X}", scct::appInit_addr);
}

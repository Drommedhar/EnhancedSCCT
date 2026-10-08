#include "stdafx.h"
#include "feature.hpp"

// DARE checks for sound files with FindFirstFileA, which the ASI loader's overload folder only answers when the file
// also exists in the stock location. GetFileAttributesA is redirected when an overload exists, so new files are found,
// and DARE's subsequent CreateFileA open is redirected as well.

constexpr bool bDareFileOverload = true;

namespace
{
    SafetyHookInline g_testFileExist{};

    int __stdcall TestFileExist_Hook(const char* path)
    {
        if (g_testFileExist.stdcall<int>(path))
            return 1;

        const DWORD attributes = path ? GetFileAttributesA(path) : INVALID_FILE_ATTRIBUTES;
        return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
    }
}

FEATURE(PreInit, DareFileOverload)
{
    if (!bDareFileOverload)
        return;

    auto pattern = hook::pattern("81 EC 44 01 00 00 A1 ? ? ? ? 8B 8C 24 48 01 00 00 89 84 24 40 01 00 00 8D 04 24 50 51 FF 15 ? ? ? ? 83 F8 FF 75 17 33 C0 8B 8C 24 40 01 00 00");
    if (pattern.size() != 1)
    {
        spdlog::error("DareFileOverload: pattern not found, not installed");
        return;
    }

    auto testFileExist = pattern.get_first(0);
    g_testFileExist = safetyhook::create_inline(testFileExist, TestFileExist_Hook);
    spdlog::info("DareFileOverload: TestFileExist hook at {:08X} {}", reinterpret_cast<uintptr_t>(testFileExist), g_testFileExist ? "installed" : "FAILED");
}

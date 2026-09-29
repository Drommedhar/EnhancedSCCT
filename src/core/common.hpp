#pragma once

inline HMODULE baseModule = nullptr;
inline std::filesystem::path sExePath;
inline std::string sExeName;
inline std::filesystem::path sAsiPath;

void InitPaths();

namespace Memory
{
    void** FindIAT(HMODULE callerModule, const char* targetModule, const char* targetFunction);
    void*  ReadIAT(HMODULE callerModule, const char* targetModule, const char* targetFunction);
    bool   WriteIAT(HMODULE callerModule, const char* targetModule, const char* targetFunction, void* detour);
}

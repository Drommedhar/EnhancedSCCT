#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"

#include <unordered_set>

static Config::Value bMapRemakeEnabled("MapRemake", "Enabled", false);
static Config::String sMapRemakeFolder("MapRemake", "Folder", "Remake");

namespace
{
    using CreateFileW_t = HANDLE (WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
    using CreateFileA_t = HANDLE (WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);

    CreateFileW_t g_createFileW = nullptr;
    CreateFileA_t g_createFileA = nullptr;
    std::mutex g_loggedMutex;
    std::unordered_set<std::wstring> g_logged;

    std::filesystem::path RemakePath(const std::filesystem::path& requested)
    {
        auto extension = requested.extension().wstring();
        std::transform(extension.begin(), extension.end(), extension.begin(), ::towlower);
        if (!bMapRemakeEnabled || extension != L".scl")
            return {};

        std::error_code ec;
        auto full = std::filesystem::absolute(requested, ec).lexically_normal();
        if (ec)
            return {};

        auto maps = full.parent_path();
        if (_wcsicmp(maps.filename().c_str(), L"Maps") != 0 || _wcsicmp(maps.parent_path().filename().c_str(), L"Data") != 0)
            return {};

        std::filesystem::path folder(sMapRemakeFolder.text);
        if (folder.empty() || folder.has_root_name() || folder.has_root_directory())
            return {};
        for (const auto& part : folder)
            if (part == L"..")
                return {};

        auto candidate = (maps / folder / full.filename()).lexically_normal();
        if (GetFileAttributesW(candidate.c_str()) == INVALID_FILE_ATTRIBUTES)
            return {};

        {
            std::lock_guard lock(g_loggedMutex);
            if (g_logged.insert(candidate.wstring()).second)
                spdlog::info("MapRemake: {} -> {}", full, candidate);
        }
        return candidate;
    }

    HANDLE WINAPI CreateFileW_Hook(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
        DWORD creation, DWORD flags, HANDLE templateFile)
    {
        auto remake = path ? RemakePath(path) : std::filesystem::path{};
        return g_createFileW(remake.empty() ? path : remake.c_str(), access, share, security, creation, flags, templateFile);
    }

    HANDLE WINAPI CreateFileA_Hook(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
        DWORD creation, DWORD flags, HANDLE templateFile)
    {
        if (!path)
            return g_createFileA(path, access, share, security, creation, flags, templateFile);

        int length = MultiByteToWideChar(CP_ACP, 0, path, -1, nullptr, 0);
        std::wstring wide(length > 0 ? static_cast<size_t>(length) : 0, L'\0');
        if (length > 0)
            MultiByteToWideChar(CP_ACP, 0, path, -1, wide.data(), length);
        auto remake = RemakePath(wide);
        if (remake.empty())
            return g_createFileA(path, access, share, security, creation, flags, templateFile);

        auto narrow = remake.string();
        return g_createFileA(narrow.c_str(), access, share, security, creation, flags, templateFile);
    }
}

FEATURE(PreInit, MapFileRemake)
{
    auto exe = GetModuleHandleW(nullptr);
    auto kernel32 = GetModuleHandleW(L"kernel32.dll");
    auto expectedW = kernel32 ? reinterpret_cast<CreateFileW_t>(GetProcAddress(kernel32, "CreateFileW")) : nullptr;
    auto expectedA = kernel32 ? reinterpret_cast<CreateFileA_t>(GetProcAddress(kernel32, "CreateFileA")) : nullptr;
    auto importedW = reinterpret_cast<CreateFileW_t>(Memory::ReadIAT(exe, "KERNEL32.dll", "CreateFileW"));
    auto importedA = reinterpret_cast<CreateFileA_t>(Memory::ReadIAT(exe, "KERNEL32.dll", "CreateFileA"));
    if (!expectedW || !expectedA || importedW != expectedW || importedA != expectedA ||
        !Memory::WriteIAT(exe, "KERNEL32.dll", "CreateFileW", reinterpret_cast<void*>(&CreateFileW_Hook)) ||
        !Memory::WriteIAT(exe, "KERNEL32.dll", "CreateFileA", reinterpret_cast<void*>(&CreateFileA_Hook)))
    {
        spdlog::error("MapRemake: CreateFile imports unavailable or unexpected; redirect not installed");
        return;
    }

    g_createFileW = importedW;
    g_createFileA = importedA;
    spdlog::info("MapRemake: file redirect hooks installed (enabled={}, folder={})", static_cast<int32_t>(bMapRemakeEnabled), sMapRemakeFolder.text);
}

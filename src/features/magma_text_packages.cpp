#include "stdafx.h"
#include "feature.hpp"

// The menu loader reads Magma's XML source (.mgm) as well as its exported binary (.mgb), choosing by the
// file's extension. A .mgm placed beside a package's .mgb is loaded in its place, so menus can be edited
// as text without a binary exporter for the game's format.

constexpr bool bMagmaTextPackages = true;

namespace
{
    // magma::Package
    constexpr ptrdiff_t Package_Name = 0x44;   // std::string, VC7.1: 16-byte buffer, size +0x10, capacity +0x14

    SafetyHookInline g_loadPackage{};

    std::string PackageName(const uint8_t* package)
    {
        auto base     = package + Package_Name;
        auto size     = *reinterpret_cast<const uint32_t*>(base + 0x10);
        auto capacity = *reinterpret_cast<const uint32_t*>(base + 0x14);
        auto text     = capacity < 0x10 ? reinterpret_cast<const char*>(base) : *reinterpret_cast<const char* const*>(base);
        return std::string(text, size);
    }

    void* __fastcall LoadPackage_Hook(void* self, void*, void* owner, const char* dir, const char* file)
    {
        if (dir && file)
        {
            std::string_view name(file);
            if (name.size() > 4 && _stricmp(file + name.size() - 4, ".mgb") == 0)
            {
                std::string text = std::string(name.substr(0, name.size() - 4)) + ".mgm";
                std::string path = std::string(dir) + '\\' + text;

                if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES)
                {
                    auto package = static_cast<uint8_t*>(g_loadPackage.thiscall<void*>(self, owner, dir, text.c_str()));
                    if (package)
                    {
                        spdlog::info("MagmaTextPackages: {} loaded from {} as package \"{}\"", file, path, PackageName(package));
                        return package;
                    }

                    spdlog::error("MagmaTextPackages: {} did not load, falling back to {}", path, file);
                }
            }
        }

        return g_loadPackage.thiscall<void*>(self, owner, dir, file);
    }
}

FEATURE(PreInit, MagmaTextPackages)
{
    if (!bMagmaTextPackages)
        return;

    // thiscall(owner, dir, file), RET 0C
    auto loadPackage = hook::pattern("8B 51 40 83 EC 34 53 56 33 C0 85 D2"); // 10ADCEA0
    if (loadPackage.size() != 1)
    {
        spdlog::error("MagmaTextPackages: pattern not found, menus load only .mgb");
        return;
    }

    g_loadPackage = safetyhook::create_inline(loadPackage.get_first(0), reinterpret_cast<void*>(LoadPackage_Hook));
    if (g_loadPackage)
        spdlog::info("MagmaTextPackages: a .mgm beside a menu package's .mgb is loaded instead");
    else
        spdlog::error("MagmaTextPackages: hook at {:08X} FAILED", reinterpret_cast<uintptr_t>(loadPackage.get_first(0)));
}

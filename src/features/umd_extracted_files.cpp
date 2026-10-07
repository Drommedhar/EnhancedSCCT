#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// Run without dynamic-pc.umd when it is missing, by giving the plain file manager the same data paths.

namespace
{
    // FFileManagerArc
    constexpr ptrdiff_t Arc_Wad = 0x08;   // const TCHAR*, the UMD's file name

    using FileSize_t = int(__thiscall*)(void* self, const wchar_t* filename);
    constexpr size_t FileManager_FileSize = 4;

    SafetyHookMid g_storeDynamic;

    void StoreDynamic_Hook(SafetyHookContext& ctx)
    {
        auto wrapper = reinterpret_cast<uint8_t*>(ctx.eax);
        auto plain = scct::GFileManager;
        auto wad = wrapper ? *reinterpret_cast<const wchar_t**>(wrapper + Arc_Wad) : nullptr;
        if (!plain || !wad)
            return;

        // The wrapper's Init opens the UMD through the plain manager without a null check, so ask it first
        int size = (*static_cast<FileSize_t**>(plain))[FileManager_FileSize](plain, wad);
        if (size > 0)
        {
            spdlog::info("UmdExtractedFiles: {} found ({} bytes), wrapper {:08X} kept",
                std::filesystem::path(wad).string(), size, ctx.eax);
            return;
        }

        spdlog::info("UmdExtractedFiles: {} not found, wrapper {:08X} (vtable {:08X}) replaced by GFileManager {:08X} (vtable {:08X})",
            std::filesystem::path(wad).string(), ctx.eax, scct::VTableOf(wrapper), reinterpret_cast<uintptr_t>(plain), scct::VTableOf(plain));

        // The UMD wrapper was never initialized, so it owns nothing and can be freed directly
        if (scct::GMalloc)
        {
            using Free_t = void(__thiscall*)(void* self, void* ptr);
            auto vtable = *static_cast<Free_t**>(scct::GMalloc);
            vtable[2](scct::GMalloc, wrapper);
        }

        ctx.eax = reinterpret_cast<uintptr_t>(plain);
    }
}

FEATURE(PreInit, UmdExtractedFiles)
{
    auto pattern = hook::pattern("89 58 34 EB 02 33 C0 A3 ? ? ? ? 8B 10 56 8B C8 FF 12");
    if (pattern.size() != 1 || *pattern.get_first<void**>(8) != &scct::GFileManagerDynamic)
    {
        spdlog::error("UmdExtractedFiles: pattern not found, not installed");
        return;
    }

    auto storeDynamic = reinterpret_cast<uintptr_t>(pattern.get_first(7));
    g_storeDynamic = safetyhook::create_mid(reinterpret_cast<void*>(storeDynamic), StoreDynamic_Hook);
    spdlog::info("UmdExtractedFiles: store hook at {:08X} {}", storeDynamic, g_storeDynamic ? "installed" : "FAILED");
}

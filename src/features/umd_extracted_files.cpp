#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

// Bypass UMD file handling and use the plain file manager with the same data paths.

static Config::Value bUseExtractedFiles("General", "UseExtractedFiles", false);

namespace
{
    SafetyHookMid g_storeDynamic;

    void StoreDynamic_Hook(SafetyHookContext& ctx)
    {
        auto wrapper = reinterpret_cast<void*>(ctx.eax);
        auto plain = scct::GFileManager;

        spdlog::info("UmdExtractedFiles: wrapper {:08X} (vtable {:08X}) replaced by GFileManager {:08X} (vtable {:08X})",
            ctx.eax, scct::VTableOf(wrapper), reinterpret_cast<uintptr_t>(plain), scct::VTableOf(plain));

        if (!plain)
            return;

        // The UMD wrapper was never initialized, so it owns nothing and can be freed directly
        if (wrapper && scct::GMalloc)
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
    if (bUseExtractedFiles)
    {
        auto pattern = hook::pattern("89 58 34 EB 02 33 C0 A3 ? ? ? ? 8B 10 56 8B C8 FF 12");
        if (pattern.size() != 1 || *pattern.get_first<void**>(8) != &scct::GFileManagerDynamic)
        {
            spdlog::error("UmdExtractedFiles: pattern not found, alias not installed");
        }
        else
        {
            auto storeDynamic = reinterpret_cast<uintptr_t>(pattern.get_first(7));
            g_storeDynamic = safetyhook::create_mid(reinterpret_cast<void*>(storeDynamic), StoreDynamic_Hook);
            spdlog::info("UmdExtractedFiles: alias hook at {:08X} {}", storeDynamic, g_storeDynamic ? "installed" : "FAILED");
        }
    }
}

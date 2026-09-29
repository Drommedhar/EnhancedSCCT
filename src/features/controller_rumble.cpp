#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "sdl_controller.hpp"
#include "scct_addrs.h"

static Config::Value bEnableRumble("Controller", "Rumble", true);

namespace
{
    constexpr size_t UpdateRumbleSlot   = 25;    // UWindowsViewport, an empty RET 8
    constexpr size_t IsInRumbleModeSlot = 178;   // a RET false shared by two script classes; 32 C0 C3 -> B0 01 C3

    // FConfigCache, in the order its vtable holds them
    constexpr size_t Config_GetBool       = 0;   // (section, key, UBOOL& value, file), RET 10
    constexpr size_t Config_GetFString    = 3;   // (section, key, FString& value, file), RET 10
    constexpr size_t Config_GetTString    = 4;   // (section, key, TCHAR* value, size, file), RET 14

    struct FStringLayout
    {
        wchar_t* data;
        int32_t  count;   // including the terminator
        int32_t  max;
    };

    using GetBool_t    = int(__thiscall*)(void* config, const wchar_t* section, const wchar_t* key, int* value, const wchar_t* file);
    using GetFString_t = int(__thiscall*)(void* config, const wchar_t* section, const wchar_t* key, FStringLayout* value, const wchar_t* file);
    using GetTString_t = int(__thiscall*)(void* config, const wchar_t* section, const wchar_t* key, wchar_t* value, int size, const wchar_t* file);
    using Free_t       = void(__thiscall*)(void* malloc, void* block);

    GetBool_t    g_getBool = nullptr;
    GetFString_t g_getFString = nullptr;
    GetTString_t g_getTString = nullptr;
    bool         g_forcedLogged = false;

    using FStringCtor_t = void*(__thiscall*)(FStringLayout* self, const wchar_t* text);
    FStringCtor_t g_fstringCtor = nullptr;

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    bool IsUseRumble(const wchar_t* key)
    {
        if (!key || _wcsicmp(key, L"UseRumble") != 0)
            return false;

        if (!g_forcedLogged)
        {
            g_forcedLogged = true;
            spdlog::info("ControllerRumble: UseRumble read as True, whatever SplinterCell3Settings.ini says");
        }
        return true;
    }

    int __fastcall GetBool_Hook(void* config, void*, const wchar_t* section, const wchar_t* key, int* value, const wchar_t* file)
    {
        if (!IsUseRumble(key))
            return g_getBool(config, section, key, value, file);
        *value = 1;
        return 1;
    }

    int __fastcall GetFString_Hook(void* config, void*, const wchar_t* section, const wchar_t* key, FStringLayout* value, const wchar_t* file)
    {
        if (!IsUseRumble(key))
            return g_getFString(config, section, key, value, file);

        if (value->data)
        {
            auto malloc = scct::GMalloc;
            (*reinterpret_cast<Free_t**>(malloc))[2](malloc, value->data);
        }
        g_fstringCtor(value, L"True");
        return 1;
    }

    int __fastcall GetTString_Hook(void* config, void*, const wchar_t* section, const wchar_t* key, wchar_t* value, int size, const wchar_t* file)
    {
        if (!IsUseRumble(key) || size < 5)
            return g_getTString(config, section, key, value, size, file);
        wcscpy_s(value, size, L"True");
        return 1;
    }

    void __fastcall UpdateRumble_Hook(void* self, void* edx, float light, float heavy)
    {
        // The heavy motor is the low frequency one
        SDLController_Rumble(heavy, light);
    }
}

FEATURE(PreInit, ControllerRumble)
{
    if (!bEnableRumble)
        return;

    auto viewportCtor   = hook::pattern("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 46 2C ? ? ? ? 89 9E F4 01 00 00 88 9E 84 02 00 00"); // 10CC6925
    auto rumbleModeCtor = hook::pattern("C7 06 ? ? ? ? E8 ? ? ? ? 8B 86 1C 08 00 00 8D BE 18 08 00 00"); // 10BD2C55
    if (viewportCtor.size() != 1 || rumbleModeCtor.size() != 1)
    {
        spdlog::error("ControllerRumble: pattern not found, rumble not routed");
        return;
    }

    auto updateRumbleSlot = *viewportCtor.get_first<uintptr_t*>(2) + UpdateRumbleSlot;
    auto isInRumbleMode   = (*rumbleModeCtor.get_first<uintptr_t*>(2))[IsInRumbleModeSlot];
    if (!BytesAre(*updateRumbleSlot, { 0xC2, 0x08, 0x00 }) || !BytesAre(isInRumbleMode, { 0x32, 0xC0, 0xC3 }))
    {
        spdlog::error("ControllerRumble: unexpected bytes at {:08X} / {:08X}, rumble not routed", *updateRumbleSlot, isInRumbleMode);
        return;
    }

    injector::WriteMemory<uint8_t>(isInRumbleMode, 0xB0, true);
    injector::WriteMemory<uint8_t>(isInRumbleMode + 1, 0x01, true);
    injector::WriteMemory<uintptr_t>(updateRumbleSlot, reinterpret_cast<uintptr_t>(&UpdateRumble_Hook), true);
    spdlog::info("ControllerRumble: rumble routed to the pad");
}

// GConfig exists from appInit on; classes read their config later, as they load
FEATURE(PostInit, RumbleConfig)
{
    if (!bEnableRumble)
        return;

    auto config = scct::GConfig;
    auto vtable = config ? *reinterpret_cast<uintptr_t**>(config) : nullptr;
    // The vtable is the exe's own
    auto exe    = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    auto exeEnd = exe + reinterpret_cast<IMAGE_NT_HEADERS*>(exe + reinterpret_cast<IMAGE_DOS_HEADER*>(exe)->e_lfanew)->OptionalHeader.SizeOfImage;
    auto fstringCtor = hook::pattern("53 56 8B 74 24 0C 66 83 3E 00 8B D9"); // 1090BA00
    if (!vtable || reinterpret_cast<uintptr_t>(vtable) < exe || reinterpret_cast<uintptr_t>(vtable) >= exeEnd ||
        fstringCtor.size() != 1)
    {
        spdlog::error("ControllerRumble: config cache not as expected, UseRumble still comes from SplinterCell3Settings.ini");
        return;
    }

    g_fstringCtor = reinterpret_cast<FStringCtor_t>(fstringCtor.get_first(0));

    DWORD previous = 0;
    if (!VirtualProtect(vtable, 5 * sizeof(uintptr_t), PAGE_READWRITE, &previous))
        return;
    g_getBool    = reinterpret_cast<GetBool_t>(vtable[Config_GetBool]);
    g_getFString = reinterpret_cast<GetFString_t>(vtable[Config_GetFString]);
    g_getTString = reinterpret_cast<GetTString_t>(vtable[Config_GetTString]);
    vtable[Config_GetBool]    = reinterpret_cast<uintptr_t>(&GetBool_Hook);
    vtable[Config_GetFString] = reinterpret_cast<uintptr_t>(&GetFString_Hook);
    vtable[Config_GetTString] = reinterpret_cast<uintptr_t>(&GetTString_Hook);
    VirtualProtect(vtable, 5 * sizeof(uintptr_t), previous, &previous);
    spdlog::info("ControllerRumble: UseRumble answered True from the config cache");
}

#include "stdafx.h"
#include "feature.hpp"
#include "scct_addrs.h"

// Modern controllers without a JoysticksDefault.ini entry now use SDL's button order
// (Xbox layout). Existing user-saved Joysticks.ini bindings are preserved.

constexpr bool bPadDefaultBinds = true;

namespace
{
    constexpr const wchar_t* Layout[] = {
        L"Interaction",         // A
        L"Duck",                // B
        L"Scope",               // X
        L"Jump",                // Y
        L"QuickInventory",      // LB
        L"CoopActionWhistle",   // RB
        L"PauseMenu",           // Start
        L"OpsatMenu",           // Back
        L"SwitchHandZoom",      // LS Click
        L"ZoomToggle",          // RS Click
        L"", L"", L"", L"",
        L"Fire",                // RT
        L"AltFire",             // LT
        L"EEVMode",             // DPadUp
        L"StickyCamMode",       // DPadDown
        L"NightVision",         // DPadLeft
        L"ThermalVision",       // DPadRight
    };
    constexpr size_t JoyCount = 16;

    // FConfigCache
    constexpr size_t Config_GetInt = 1;   // (section, key, int& value, file)

    // Joystick manager
    constexpr ptrdiff_t Mgr_Devices = 0x3C;
    constexpr ptrdiff_t Mgr_Count   = 0x40;
    constexpr ptrdiff_t DeviceSize  = 0x9C;

    // Device entry
    constexpr ptrdiff_t Device_VendorID  = 0x30;   // uint16
    constexpr ptrdiff_t Device_ProductID = 0x32;   // uint16
    constexpr ptrdiff_t Device_Joy       = 0x58;   // TArray<FString>
    constexpr ptrdiff_t Device_DPad[]    = { 0x64, 0x70, 0x7C, 0x88 };

    struct FStringLayout
    {
        wchar_t* data;
        int32_t  count;
        int32_t  max;
    };

    using GetInt_t      = int(__thiscall*)(void* config, const wchar_t* section, const wchar_t* key, int* value, const wchar_t* file);
    using FStringCtor_t = void*(__thiscall*)(FStringLayout* self, const wchar_t* text);
    using Realloc_t     = void*(__thiscall*)(void* malloc, void* block, size_t size, const wchar_t* tag);
    using Free_t        = void(__thiscall*)(void* malloc, void* block);

    FStringCtor_t    g_fstringCtor = nullptr;
    SafetyHookInline g_loadDevice{};
    SafetyHookInline g_resetDevice{};
    SafetyHookInline g_getDefaults{};

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    void Assign(FStringLayout& string, const wchar_t* text)
    {
        if (string.data)
        {
            auto malloc = scct::GMalloc;
            (*reinterpret_cast<Free_t**>(malloc))[2](malloc, string.data);
        }
        g_fstringCtor(&string, text);
    }

    bool KnownTo2005(uint8_t* device)
    {
        auto config = scct::GConfig;
        auto getInt = (*reinterpret_cast<GetInt_t**>(config))[Config_GetInt];
        for (int i = 0; i < 256; ++i)
        {
            const auto section = std::format(L"Joystick{}", i);
            int vendor = 0, product = 0;
            if (!getInt(config, section.c_str(), L"VendorID", &vendor, L"JoysticksDefault"))
                return false;
            if (getInt(config, section.c_str(), L"ProductID", &product, L"JoysticksDefault") &&
                vendor == Field<uint16_t>(device, Device_VendorID) && product == Field<uint16_t>(device, Device_ProductID))
                return true;
        }
        return false;
    }

    bool ApplyLayout(uint8_t* device)
    {
        auto& joy = Field<FStringLayout>(device, Device_Joy);
        if (joy.count < static_cast<int32_t>(JoyCount))
            return false;

        auto strings = reinterpret_cast<FStringLayout*>(joy.data);
        for (size_t i = 0; i < JoyCount; ++i)
            Assign(strings[i], Layout[i]);
        for (size_t i = 0; i < std::size(Device_DPad); ++i)
            Assign(Field<FStringLayout>(device, Device_DPad[i]), Layout[JoyCount + i]);
        return true;
    }

    uint8_t* Device(uint8_t* mgr, int index)
    {
        if (index < 0 || index >= Field<int32_t>(mgr, Mgr_Count))
            return nullptr;
        return Field<uint8_t*>(mgr, Mgr_Devices) + index * DeviceSize;
    }

    // True when the entry came from the user's Joysticks.ini; otherwise the game saves it there next
    int __fastcall LoadDevice(uint8_t* mgr, void*, uint8_t* device)
    {
        const int saved = g_loadDevice.thiscall<int>(mgr, device);
        if (!saved && !KnownTo2005(device) && ApplyLayout(device))
            spdlog::info("PadDefaultBinds: new pad {:04X}:{:04X} bound to the modern layout",
                Field<uint16_t>(device, Device_VendorID), Field<uint16_t>(device, Device_ProductID));
        return saved;
    }

    // Default on the Joystick page
    void __fastcall ResetDevice(uint8_t* mgr, void*, int index)
    {
        auto device = Device(mgr, index);
        if (!device || KnownTo2005(device) || !ApplyLayout(device))
            return g_resetDevice.thiscall<void>(mgr, index);

        spdlog::info("PadDefaultBinds: pad {:04X}:{:04X} reset to the modern layout",
            Field<uint16_t>(device, Device_VendorID), Field<uint16_t>(device, Device_ProductID));
    }

    // The bindings the Joystick page shows after Default
    int __fastcall GetDefaults(uint8_t* mgr, void*, int index, FStringLayout* out)
    {
        auto device = Device(mgr, index);
        if (!device || !out || KnownTo2005(device))
            return g_getDefaults.thiscall<int>(mgr, index, out);

        auto malloc = scct::GMalloc;
        auto strings = reinterpret_cast<FStringLayout*>(out->data);
        for (int32_t i = 0; i < out->count; ++i)
            if (strings[i].data)
                (*reinterpret_cast<Free_t**>(malloc))[2](malloc, strings[i].data);

        if (out->max < static_cast<int32_t>(std::size(Layout)))
        {
            out->data = static_cast<wchar_t*>((*reinterpret_cast<Realloc_t**>(malloc))[1](malloc, out->data,
                std::size(Layout) * sizeof(FStringLayout), L"FArray"));
            out->max = static_cast<int32_t>(std::size(Layout));
        }
        out->count = static_cast<int32_t>(std::size(Layout));

        strings = reinterpret_cast<FStringLayout*>(out->data);
        for (size_t i = 0; i < std::size(Layout); ++i)
            g_fstringCtor(&strings[i], Layout[i]);
        return 1;
    }
}

FEATURE(PreInit, PadDefaultBinds)
{
    if (!bPadDefaultBinds)
        return;

    auto loadDevice  = hook::pattern("83 EC 24 53 8B 5C 24 2C 55 56 57 33 ED 33 FF A1 ? ? ? ? 57 50 8D 4C 24 24 51 89 7C 24 1C");
    auto resetDevice = hook::pattern("8B 44 24 04 83 EC 0C 85 C0 0F 8C ? ? ? ? 3B 41 40 0F 8D ? ? ? ? 8B 51 3C 69 C0 9C 00 00 00 8B 0D ? ? ? ? 03 C2 56 8B F0 8B 86 94 00 00 00 50 51");
    auto getDefaults = hook::pattern("8B 44 24 04 83 EC 0C 85 C0 56 57 0F 8C ? ? ? ? 3B 41 40 0F 8D ? ? ? ? 8B 51 3C 69 C0 9C 00 00 00 8B 0D ? ? ? ? 03 C2 8B F0 8B 86 94 00 00 00 50 51");
    auto fstringCtor = hook::pattern("53 56 8B 74 24 0C 66 83 3E 00 8B D9");
    if (loadDevice.size() != 1 || resetDevice.size() != 1 || getDefaults.size() != 1 || fstringCtor.size() != 1)
    {
        spdlog::error("PadDefaultBinds: pattern not found, not installed");
        return;
    }

    g_fstringCtor = reinterpret_cast<FStringCtor_t>(fstringCtor.get_first(0));
    g_loadDevice  = safetyhook::create_inline(loadDevice.get_first(0), LoadDevice);
    g_resetDevice = safetyhook::create_inline(resetDevice.get_first(0), ResetDevice);
    g_getDefaults = safetyhook::create_inline(getDefaults.get_first(0), GetDefaults);
    if (!g_loadDevice || !g_resetDevice || !g_getDefaults)
    {
        spdlog::error("PadDefaultBinds: a hook failed to install, none installed");
        g_loadDevice  = {};
        g_resetDevice = {};
        g_getDefaults = {};
        return;
    }

    spdlog::info("PadDefaultBinds: pads JoysticksDefault.ini does not list get the modern layout when new and on Default");
}

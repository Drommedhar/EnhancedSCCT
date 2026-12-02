#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"

// In the original game, stick look gain only matched the mouse sensitivity slider in first-person modes.
// It now applies in all modes and uses the Joystick Sensitivity slider on the Joystick page, with 50 as the original speed.

constexpr bool bControllerSensitivity = true;

static Config::Value iControllerSensitivity("Controller", "Sensitivity", 50);

namespace
{
    constexpr int Default = 50;
    constexpr int Maximum = 200;

    // Offsets from the pattern start, in the camera's stick look
    constexpr ptrdiff_t ModeJump  = 0x25;   // jnz past the gain in third-person modes
    constexpr ptrdiff_t GainCall  = 0x37;   // cdecl float(float MouseSensitivity)

    // Joystick page handler
    constexpr size_t Slot_OnEvent  = 3;
    constexpr size_t Slot_Localize = 18;
    constexpr size_t Slot_Apply    = 20;
    constexpr size_t Slot_Refresh  = 21;
    constexpr size_t Slot_Defaults = 22;
    constexpr size_t JoystickSlots = 24;

    constexpr ptrdiff_t Handler_Menus    = 0x14;
    constexpr ptrdiff_t Handler_Page     = 0x38;
    constexpr ptrdiff_t Handler_Modified = 0x40;   // bool
    constexpr ptrdiff_t Joystick_Use     = 0x90;   // the page's unsaved Use Joystick
    constexpr ptrdiff_t Menus_Handled    = 0x14;   // bool
    constexpr ptrdiff_t Event_Id         = 0x04;
    constexpr ptrdiff_t Child_Element    = 0x08;
    constexpr ptrdiff_t Slider_Value     = 0x8C;   // float

    constexpr uint32_t Crc32(std::string_view text)
    {
        uint32_t crc = 0xFFFFFFFF;
        for (char c : text)
        {
            crc ^= static_cast<uint8_t>(c);
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
        }
        return ~crc;
    }

    constexpr uint32_t L_SensitivityJoystick = Crc32("L_SensitivityJoystick");
    constexpr uint32_t S_JoySensitivity      = Crc32("S_JoySensitivity");
    constexpr uint32_t L_JoySensitivityValue = Crc32("L_JoySensitivityValue");

    constexpr const wchar_t* Package = L"Localization\\Enhanced";

    using OnEvent_t      = bool(__thiscall*)(void* self, void* event);
    using Action_t       = void(__thiscall*)(void* self);
    using FindChild_t    = uint8_t*(__thiscall*)(void* page, uint32_t id);
    using SetText_t      = void(__thiscall*)(void* element, const wchar_t* text);
    using SetValue_t     = void(__thiscall*)(void* slider, float value);
    using SetEnabled_t   = void(__thiscall*)(void* child, bool enabled);
    using SetLocalized_t = bool(__cdecl*)(void* page, uint32_t id, const wchar_t* section, const wchar_t* key,
                                          const wchar_t* package, bool caps);

    int g_shown = Default;          // on the Joystick page, applied on SAVE

    uintptr_t      g_joystickOriginal[JoystickSlots]{};
    FindChild_t    g_findChild = nullptr;
    SetText_t      g_setText = nullptr;
    SetValue_t     g_setValue = nullptr;
    SetEnabled_t   g_setEnabled = nullptr;
    SetLocalized_t g_setLocalized = nullptr;

    template <typename T>
    T& At(void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
    }

    int Clamped(int value)
    {
        return std::clamp(value, 0, Maximum);
    }

    int Saved()
    {
        return Clamped(iControllerSensitivity);
    }

    float __cdecl ControllerGain(float)
    {
        return static_cast<float>(std::max(Saved(), 1)) / Default;
    }

    // --- Joystick page

    uint8_t* Child(uint8_t* handler, uint32_t id)
    {
        auto page = At<void*>(handler, Handler_Page);
        return page ? g_findChild(page, id) : nullptr;
    }

    uint8_t* Element(uint8_t* handler, uint32_t id)
    {
        auto child = Child(handler, id);
        return child ? At<uint8_t*>(child, Child_Element) : nullptr;
    }

    // Use Joystick NO disables the page's joystick controls
    void ShowEnabled(uint8_t* handler)
    {
        if (auto slider = Child(handler, S_JoySensitivity))
            g_setEnabled(slider, At<int>(handler, Joystick_Use) != 0);
    }

    void Show(uint8_t* handler, int value)
    {
        g_shown = value;
        if (auto slider = Element(handler, S_JoySensitivity))
            g_setValue(slider, static_cast<float>(value));
        if (auto text = Element(handler, L_JoySensitivityValue))
            g_setText(text, std::to_wstring(value).c_str());
    }

    void __fastcall JoystickLocalize(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_joystickOriginal[Slot_Localize])(self);
        if (auto page = At<void*>(self, Handler_Page))
            g_setLocalized(page, L_SensitivityJoystick, L"ControllerSensitivity", L"Label", Package, true);
    }

    void __fastcall JoystickApply(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_joystickOriginal[Slot_Apply])(self);
        if (g_shown != Saved())
        {
            iControllerSensitivity.value = static_cast<float>(g_shown);
            Config::Write(iControllerSensitivity);
            spdlog::info("ControllerSensitivity: {}", g_shown);
        }
    }

    void __fastcall JoystickRefresh(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_joystickOriginal[Slot_Refresh])(self);
        Show(self, Saved());
        ShowEnabled(self);
    }

    void __fastcall JoystickDefaults(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_joystickOriginal[Slot_Defaults])(self);
        Show(self, Default);
        ShowEnabled(self);
        At<bool>(self, Handler_Modified) |= g_shown != Saved();
    }

    bool __fastcall JoystickOnEvent(uint8_t* self, void*, uint8_t* event)
    {
        if (At<uint32_t>(event, Event_Id) != S_JoySensitivity)
        {
            const bool result = reinterpret_cast<OnEvent_t>(g_joystickOriginal[Slot_OnEvent])(self, event);
            ShowEnabled(self);
            return result;
        }

        if (auto slider = Element(self, S_JoySensitivity))
        {
            Show(self, Clamped(static_cast<int>(At<float>(slider, Slider_Value) + 0.5f)));
            At<bool>(self, Handler_Modified) |= g_shown != Saved();
        }
        At<bool>(At<uint8_t*>(self, Handler_Menus), Menus_Handled) = true;
        return true;
    }

    void InstallPage()
    {
        auto joystickCtor = hook::pattern("8B 44 24 04 56 50 8B F1 E8 ? ? ? ? C7 46 44 ? ? ? ? 33 C0 C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? C7 46 44 ? ? ? ? 89 46 48 89 46 4C 89 46 50 89 46 54 89 46 58 89 46 5C 83 C9 FF");
        auto findChild    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
        auto setText      = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
        auto setValue     = hook::pattern("51 D9 44 24 08 56 8B F1 D9 86 8C 00 00 00 DA E9 DF E0 F6 C4 44");
        auto setLocalized = hook::pattern("8B 4C 24 04 83 EC 48 85 C9 0F 84 ? ? ? ? 8B 44 24 50 50 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 56 8B 70 08 85 F6 0F 84 ? ? ? ? 8B 4C 24 60 8B 54 24 5C");
        auto setEnabled   = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
        if (joystickCtor.size() != 1 || findChild.size() != 1 || setText.size() != 1 || setValue.size() != 1 ||
            setLocalized.size() != 1 || setEnabled.size() != 1)
        {
            spdlog::error("ControllerSensitivity: menu pattern not found, no slider on the Joystick page");
            return;
        }

        g_findChild    = reinterpret_cast<FindChild_t>(findChild.get_first(0));
        g_setText      = reinterpret_cast<SetText_t>(setText.get_first(0));
        g_setValue     = reinterpret_cast<SetValue_t>(setValue.get_first(0));
        g_setLocalized = reinterpret_cast<SetLocalized_t>(setLocalized.get_first(0));
        g_setEnabled   = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));

        struct Patch { size_t slot; void* replacement; };
        const Patch patches[] = {
            { Slot_OnEvent,  reinterpret_cast<void*>(&JoystickOnEvent) },
            { Slot_Localize, reinterpret_cast<void*>(&JoystickLocalize) },
            { Slot_Apply,    reinterpret_cast<void*>(&JoystickApply) },
            { Slot_Refresh,  reinterpret_cast<void*>(&JoystickRefresh) },
            { Slot_Defaults, reinterpret_cast<void*>(&JoystickDefaults) },
        };

        auto vtable = *joystickCtor.get_first<uintptr_t*>(24);
        for (const auto& patch : patches)
        {
            if (!scct::IsExeCode(vtable[patch.slot]))
            {
                spdlog::error("ControllerSensitivity: Joystick vtable slot {} is {:08X}, not the exe's code; no slider", patch.slot, vtable[patch.slot]);
                return;
            }
        }

        DWORD previous = 0;
        if (!VirtualProtect(vtable, JoystickSlots * sizeof(uintptr_t), PAGE_READWRITE, &previous))
        {
            spdlog::error("ControllerSensitivity: VirtualProtect on the Joystick vtable failed ({})", GetLastError());
            return;
        }
        std::copy_n(vtable, JoystickSlots, g_joystickOriginal);
        for (const auto& patch : patches)
            vtable[patch.slot] = reinterpret_cast<uintptr_t>(patch.replacement);
        VirtualProtect(vtable, JoystickSlots * sizeof(uintptr_t), previous, &previous);
    }
}

FEATURE(PreInit, ControllerSensitivity)
{
    if (!bControllerSensitivity)
        return;

    auto gain = hook::pattern("8A 82 20 03 00 00 A8 02 D9 5C 24 1C 75 19 80 FB 10 74 14 80 FB 12 74 0F 80 FB 16 74 0A 80 FB 1A 74 05 80 FB 1B 75 20 8B 96 98 11 00 00 8B 82 88 04 00 00 8B 48 2C 51 E8 ? ? ? ? D8 4C 24 20 83 C4 04 D9 5C 24 1C");
    if (gain.size() != 1)
    {
        spdlog::error("ControllerSensitivity: pattern not found, not installed");
        return;
    }

    uint8_t* code = gain.get_first<uint8_t>();
    // Straight to the argument push: ControllerGain ignores it, so third-person modes skip reading PlayerInput as before
    static uint8_t JumpToGain[] = { 0xEB, 0x0F };
    injector::WriteMemoryRaw(code + ModeJump, JumpToGain, sizeof(JumpToGain), true);
    injector::MakeCALL(code + GainCall, reinterpret_cast<void*>(&ControllerGain), true);

    InstallPage();
    spdlog::info("ControllerSensitivity: stick look gain from [Controller] Sensitivity ({})", Saved());
}

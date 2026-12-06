#include "stdafx.h"
#include "feature.hpp"
#include "pathtracing/pathtracing.hpp"
#include "pathtracing/pt_device.hpp"
#include "scct_globals.hpp"
#include "smaa.hpp"
#include "turn_off_distance.hpp"

// The Advanced page's Shadow Resolution list gets VERY HIGH / ULTRA / MAXIMUM after the game's LOW / MEDIUM /
// HIGH, as levels 3-5 (shadow_resolution.cpp sizes them). The page's own handler reads names and values from a
// three-row table, so a pick past HIGH is handed to it as HIGH and the level and label are put right after;
// the same goes for the label it shows for a saved level it has no row for.
// Shadow Distance, beside it, is a dropdown of our own (TurnOffDistanceScale) built like the page's: its button
// opens its list over the page with the page's catch-all behind it, and the catch-all closes it. SMAA, beside
// Antialiasing, and PATH TRACING, beside Texture Filtering, are checkboxes like the page's own rows; PATH TRACING is
// greyed out and OFF when the GPU or OS cannot run it.

namespace
{
    constexpr size_t Slot_OnEvent    = 3;    // thiscall(event) -> bool, RET 4
    constexpr size_t Slot_Initialise = 13;   // thiscall(package) -> bool, RET 4
    constexpr size_t Slot_Uninit     = 14;   // thiscall() -> bool
    constexpr size_t Slot_Bind       = 17;   // thiscall() -> bool
    constexpr size_t Slot_Localize   = 18;   // thiscall()
    constexpr size_t Slot_Apply      = 20;   // thiscall()
    constexpr size_t Slot_Refresh    = 21;   // thiscall()
    constexpr size_t Slot_Defaults   = 22;   // thiscall()
    constexpr size_t AdvancedSlots   = 24;
    constexpr size_t PageSlots       = 19;
    constexpr size_t PageSize        = 0x40;

    // Advanced settings handler
    constexpr ptrdiff_t Handler_Menus        = 0x14;
    constexpr ptrdiff_t Handler_Package      = 0x34;
    constexpr ptrdiff_t Handler_Page         = 0x38;
    constexpr ptrdiff_t Handler_Initialised  = 0x3C;   // bool
    constexpr ptrdiff_t Handler_Modified     = 0x40;   // bool
    constexpr ptrdiff_t Handler_CatchAll     = 0x64;   // B_EmptyCatchAllButton child
    constexpr ptrdiff_t Handler_Refocus      = 0x6C;   // button child the catch-all gives focus back to
    constexpr ptrdiff_t Handler_Groups[]     = { 0x70, 0x84, 0x98, 0xAC };   // the four dropdowns
    constexpr ptrdiff_t Group_Open           = 0x10;   // byte; the list child is at +0
    constexpr ptrdiff_t Handler_ShadowList   = 0xAC;   // Lst_Shadow child
    constexpr ptrdiff_t Handler_ShadowItems  = 0xB4;   // Lst_Shadow element
    constexpr ptrdiff_t Handler_ShadowButton = 0xB8;   // B_ShadowResolution element

    constexpr ptrdiff_t Engine_Client      = 0x44;
    constexpr ptrdiff_t Client_ShadowLevel = 0xB4;     // saved Shadow Resolution level
    constexpr ptrdiff_t Menus_EventHandled = 0x14;     // bool
    constexpr ptrdiff_t Event_Id           = 0x04;
    constexpr ptrdiff_t Child_Element      = 0x08;
    constexpr ptrdiff_t Child_Flags        = 0x18;     // bit 0 visible
    constexpr ptrdiff_t Check_Checked      = 0x50;     // byte, a checkbox child's state after the click
    constexpr size_t    Check_SetChecked   = 0x1C / sizeof(void*);   // checkbox child vtable, thiscall(bool)
    constexpr ptrdiff_t Child_Id           = 0x04;
    constexpr ptrdiff_t Button_Label       = 0x28;     // wstring
    constexpr ptrdiff_t List_ItemsBegin    = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd      = 0x70;
    constexpr size_t    List_ItemSize      = 0x3C;
    constexpr ptrdiff_t List_Rows          = 0xA6;     // byte, rows shown; the page sets it to the item count
    constexpr ptrdiff_t List_Selected      = 0xA8;     // short
    constexpr ptrdiff_t List_B6            = 0xB6;     // Bind sets it on the page's lists; set alike

    constexpr int16_t HighLevel = 2;
    constexpr const wchar_t* Package = L"Localization\\Enhanced";
    constexpr const wchar_t* Section = L"ShadowResolution";
    constexpr const wchar_t* Levels[] = { L"VeryHigh", L"Ultra", L"Maximum" };   // 3, 4, 5

    // Magma names every element by the CRC-32 of its name in the .mgm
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

    constexpr uint32_t L_ShadowDistance   = Crc32("L_ShadowDistance");
    constexpr uint32_t B_ShadowDistance   = Crc32("B_ShadowDistance");
    constexpr uint32_t Lst_ShadowDistance = Crc32("Lst_ShadowDistance");
    constexpr uint32_t L_SMAA             = Crc32("L_SMAA");
    constexpr uint32_t B_SMAA             = Crc32("B_SMAA");
    constexpr uint32_t L_SMAAValue        = Crc32("L_SMAAValue");
    constexpr uint32_t L_PathTracing        = Crc32("L_PathTracing");
    constexpr uint32_t B_PathTracing        = Crc32("B_PathTracing");
    constexpr uint32_t L_PathTracingValue   = Crc32("L_PathTracingValue");
    constexpr uint32_t B_PathTracingOptions = Crc32("B_PathTracingOptions");
    constexpr uint32_t P_PathTracingOptions = Crc32("P_PathTracingOptions");
    constexpr uint32_t L_Title              = Crc32("L_Title");
    constexpr uint32_t B_Accept             = Crc32("B_Accept");
    constexpr uint32_t B_PTCatchAll         = Crc32("B_PTCatchAll");
    constexpr uint32_t L_PTMode             = Crc32("L_PTMode");
    constexpr uint32_t B_PTMode             = Crc32("B_PTMode");
    constexpr uint32_t Lst_PTMode           = Crc32("Lst_PTMode");
    constexpr uint32_t L_PTUpscaler         = Crc32("L_PTUpscaler");
    constexpr uint32_t B_PTUpscaler         = Crc32("B_PTUpscaler");
    constexpr uint32_t Lst_PTUpscaler       = Crc32("Lst_PTUpscaler");
    constexpr uint32_t L_PTQuality          = Crc32("L_PTQuality");
    constexpr uint32_t B_PTQuality          = Crc32("B_PTQuality");
    constexpr uint32_t Lst_PTQuality        = Crc32("Lst_PTQuality");
    constexpr uint32_t L_PTBounces          = Crc32("L_PTBounces");
    constexpr uint32_t B_PTBounces          = Crc32("B_PTBounces");
    constexpr uint32_t Lst_PTBounces        = Crc32("Lst_PTBounces");
    constexpr uint32_t L_PTDenoiser         = Crc32("L_PTDenoiser");
    constexpr uint32_t B_PTDenoiser         = Crc32("B_PTDenoiser");
    constexpr uint32_t L_PTDenoiserValue    = Crc32("L_PTDenoiserValue");
    constexpr uint32_t L_PTSharpness        = Crc32("L_PTSharpness");
    constexpr uint32_t B_PTSharpness        = Crc32("B_PTSharpness");
    constexpr uint32_t Lst_PTSharpness      = Crc32("Lst_PTSharpness");

    constexpr const wchar_t* PtSection = L"PathTracing";
    constexpr const wchar_t* ModeKeys[]     = { L"ModeHybrid", L"ModeFull" };
    constexpr const wchar_t* UpscalerKeys[] = { L"UpscalerAuto", L"UpscalerFSR", L"UpscalerDLSS" };
    constexpr const wchar_t* QualityKeys[]  = { L"QualityNative", L"QualityQuality", L"QualityBalanced", L"QualityPerformance", L"QualityUltra" };
    constexpr uint32_t       BounceValues[] = { 1, 2, 3, 4 };
    constexpr float          SharpnessValues[] = { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f };

    // The checkbox's ON / OFF are the game's own strings
    constexpr const wchar_t* GamePackage = L"Localization\\PreGame_PC";
    constexpr const wchar_t* GameSection = L"MenuSettings";

    constexpr const wchar_t* DistanceSection = L"ShadowDistance";
    constexpr float Distances[] = { 1.0f, 2.0f, 4.0f, 8.0f };   // TurnOffDistanceScale

    using Malloc_t      = void*(__thiscall*)(void* malloc, uint32_t size, const wchar_t* tag);
    using Ctor_t        = void*(__thiscall*)(void* self, void* menus);
    using OnEvent_t     = bool(__thiscall*)(void* self, void* event);
    using Initialise_t  = bool(__thiscall*)(void* self, void* package);
    using Bool_t        = bool(__thiscall*)(void* self);
    using Action_t      = void(__thiscall*)(void* self);
    using ListAddItem_t = void(__thiscall*)(void* list, const wchar_t* text, int unknown);
    using ListLayout_t  = void(__thiscall*)(void* list);
    using Assign_t      = void*(__thiscall*)(void* string, const wchar_t* text, size_t length);
    using FindArea_t    = void*(__thiscall*)(void* package, uint32_t id);
    using FindChild_t    = uint8_t*(__thiscall*)(void* page, uint32_t id);
    using SetFocus_t     = void(__thiscall*)(void* page, void* child);
    using ListSelect_t   = bool(__thiscall*)(void* list, int index, int unknown1, int unknown2);
    using SetChecked_t   = void(__thiscall*)(void* child, bool checked);
    using SetEnabled_t   = void(__thiscall*)(void* child, bool enabled);
    using SetText_t      = void(__thiscall*)(void* element, const wchar_t* text);
    using SetLocalized_t = bool(__cdecl*)(void* page, uint32_t id, const wchar_t* section, const wchar_t* key,
                                          const wchar_t* package, bool caps);
    using Localize_t    = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                   const wchar_t* language, int unknown, int optional);

    uintptr_t g_original[AdvancedSlots]{};
    uintptr_t g_ptPopupVTable[PageSlots]{};
    Ctor_t           g_pageCtor = nullptr;
    const uintptr_t* g_pageVTbl = nullptr;
    void*            g_ptMenus = nullptr;
    uint8_t*         g_ptPopup = nullptr;
    uint32_t         g_ptOpenButton = 0;

    int32_t*  g_pendingLevel = nullptr;   // the page's unsaved Shadow Resolution, -1 = none
    float     g_distance = 1.0f;   // shown on the page
    bool      g_smaa     = false;
    bool      g_pathTracing = false;
    bool      g_pathTracingLogged = false;

    FindArea_t     g_findArea = nullptr;
    FindChild_t    g_findChild = nullptr;      // thiscall(page, id), RET 4
    SetText_t      g_setText = nullptr;        // thiscall(text element, text), RET 4
    SetEnabled_t   g_setEnabled = nullptr;     // thiscall(child, enabled), RET 4; a disabled child is drawn grey
    SetLocalized_t g_setLocalized = nullptr;   // cdecl(page, id, section, key, package, caps)
    Localize_t     g_localize = nullptr;       // cdecl(section, key, package, 0, 0, 1)
    SetFocus_t     g_setFocus = nullptr;       // thiscall(page, child), RET 4
    ListSelect_t   g_listSelect = nullptr;     // thiscall(list, index, 0, 0), RET 0C
    ListAddItem_t  g_listAddItem = nullptr;    // thiscall(list, text, 0), RET 8
    ListLayout_t   g_listLayout = nullptr;     // thiscall(list)
    Action_t       g_listClear = nullptr;      // thiscall(list)
    Assign_t       g_assign = nullptr;         // thiscall(wstring, text, length), RET 8

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template <typename T>
    T Original(size_t slot)
    {
        return reinterpret_cast<T>(g_original[slot]);
    }

    size_t ItemCount(uint8_t* list)
    {
        return (Field<uint8_t*>(list, List_ItemsEnd) - Field<uint8_t*>(list, List_ItemsBegin)) / List_ItemSize;
    }

    bool IsExtra(int32_t level)
    {
        return level > HighLevel && level <= HighLevel + static_cast<int32_t>(std::size(Levels));
    }

    const wchar_t* Text(int32_t level)
    {
        return g_localize(Section, Levels[level - HighLevel - 1], Package, nullptr, 0, 1);
    }

    void ShowLevel(uint8_t* handler, int32_t level)
    {
        auto button = Field<uint8_t*>(handler, Handler_ShadowButton);
        if (!button || !IsExtra(level))
            return;

        auto text = Text(level);
        g_assign(button + Button_Label, text, wcslen(text));
    }

    uint8_t* FindChild(uint8_t* handler, uint32_t id)
    {
        auto page = Field<void*>(handler, Handler_Page);
        return page ? g_findChild(page, id) : nullptr;
    }

    uint8_t* Element(uint8_t* child)
    {
        return child ? Field<uint8_t*>(child, Child_Element) : nullptr;
    }

    bool Shown(uint8_t* child)
    {
        return child && (Field<uint8_t>(child, Child_Flags) & 1);
    }

    void Show(uint8_t* child, bool visible)
    {
        if (child)
            Field<uint8_t>(child, Child_Flags) = static_cast<uint8_t>((Field<uint8_t>(child, Child_Flags) & ~1) | (visible ? 1 : 0));
    }

    void Focus(uint8_t* handler, uint8_t* child)
    {
        if (child)
            g_setFocus(Field<void*>(handler, Handler_Page), child);
    }

    std::wstring DistanceText(float scale)
    {
        return std::format(L"{}X", scale);
    }

    void ShowDistance(uint8_t* handler)
    {
        auto button = Element(FindChild(handler, B_ShadowDistance));
        if (!button)
            return;

        const auto text = DistanceText(g_distance);
        g_assign(button + Button_Label, text.c_str(), text.size());

        auto found = std::find(std::begin(Distances), std::end(Distances), g_distance);
        if (auto list = Element(FindChild(handler, Lst_ShadowDistance)); list && found != std::end(Distances))
            g_listSelect(list, static_cast<int>(found - std::begin(Distances)), 0, 0);
    }

    void ShowCheck(uint8_t* handler, uint32_t checkId, uint32_t valueId, bool checked)
    {
        auto check = FindChild(handler, checkId);
        if (!check)
            return;

        if ((Field<uint8_t>(check, Check_Checked) != 0) != checked)
            reinterpret_cast<SetChecked_t>((*reinterpret_cast<uintptr_t**>(check))[Check_SetChecked])(check, checked);

        if (auto value = Element(FindChild(handler, valueId)))
            g_setText(value, g_localize(GameSection,
                checked ? L"ON" : L"OFF", GamePackage, nullptr, 0, 1));
    }

    void ShowSmaa(uint8_t* handler)
    {
        ShowCheck(handler, B_SMAA, L_SMAAValue, g_smaa);
    }

    void ShowPathTracing(uint8_t* handler)
    {
        auto check = FindChild(handler, B_PathTracing);
        if (!check)
            return;

        const bool supported = pt::Device::Supported();
        if (!supported)
            g_pathTracing = false;
        g_setEnabled(check, supported);

        ShowCheck(handler, B_PathTracing, L_PathTracingValue, g_pathTracing);
        if (g_pathTracing != pt::Device::Active())
        {
            if (auto value = Element(FindChild(handler, L_PathTracingValue)))
                g_setText(value, g_localize(L"PathTracing", L"Restart", Package, nullptr, 0, 1));
        }

        if (auto optBtn = FindChild(handler, B_PathTracingOptions))
            g_setEnabled(optBtn, supported);
    }

    // --- Path Tracing Options popup (P_PathTracingOptions)

    struct PtDropdownDef
    {
        uint32_t buttonId;
        uint32_t listId;
    };
    constexpr PtDropdownDef PtDropdowns[] = {
        { B_PTMode,      Lst_PTMode },
        { B_PTUpscaler,  Lst_PTUpscaler },
        { B_PTQuality,   Lst_PTQuality },
        { B_PTBounces,   Lst_PTBounces },
        { B_PTSharpness, Lst_PTSharpness },
    };

    void PtPopupCloseLists(uint8_t* self)
    {
        Show(FindChild(self, B_PTCatchAll), false);
        for (const auto& d : PtDropdowns)
            Show(FindChild(self, d.listId), false);
        g_ptOpenButton = 0;
    }

    int SharpnessIndex(float sharpness)
    {
        int best = 1;
        float bestDist = 10.0f;
        for (int i = 0; i < static_cast<int>(std::size(SharpnessValues)); ++i)
        {
            const float d = std::abs(SharpnessValues[i] - sharpness);
            if (d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    std::wstring SharpnessLabel(int index)
    {
        return std::format(L"{}%", static_cast<int>(std::lround(SharpnessValues[index] * 100.0f)));
    }

    void PtPopupShowValues(uint8_t* self)
    {
        const uint32_t mode = std::min<uint32_t>(PathTracing_RenderMode(), static_cast<uint32_t>(std::size(ModeKeys) - 1));
        if (auto btn = Element(FindChild(self, B_PTMode)))
        {
            const wchar_t* text = g_localize(PtSection, ModeKeys[mode], Package, nullptr, 0, 1);
            g_assign(btn + Button_Label, text, wcslen(text));
        }
        if (auto list = Element(FindChild(self, Lst_PTMode)))
            g_listSelect(list, static_cast<int>(mode), 0, 0);

        const uint32_t up = std::min<uint32_t>(PathTracing_Upscaler(), static_cast<uint32_t>(std::size(UpscalerKeys) - 1));
        if (auto btn = Element(FindChild(self, B_PTUpscaler)))
        {
            const wchar_t* text = g_localize(PtSection, UpscalerKeys[up], Package, nullptr, 0, 1);
            g_assign(btn + Button_Label, text, wcslen(text));
        }
        if (auto list = Element(FindChild(self, Lst_PTUpscaler)))
            g_listSelect(list, static_cast<int>(up), 0, 0);

        const uint32_t q = std::min<uint32_t>(PathTracing_UpscaleQuality(), static_cast<uint32_t>(std::size(QualityKeys) - 1));
        if (auto btn = Element(FindChild(self, B_PTQuality)))
        {
            const wchar_t* text = g_localize(PtSection, QualityKeys[q], Package, nullptr, 0, 1);
            g_assign(btn + Button_Label, text, wcslen(text));
        }
        if (auto list = Element(FindChild(self, Lst_PTQuality)))
            g_listSelect(list, static_cast<int>(q), 0, 0);

        const uint32_t b = std::clamp(PathTracing_Bounces(), 1u, 4u);
        if (auto btn = Element(FindChild(self, B_PTBounces)))
        {
            const auto text = std::format(L"{}", b);
            g_assign(btn + Button_Label, text.c_str(), text.size());
        }
        if (auto list = Element(FindChild(self, Lst_PTBounces)))
            g_listSelect(list, static_cast<int>(b - 1), 0, 0);

        ShowCheck(self, B_PTDenoiser, L_PTDenoiserValue, PathTracing_Denoiser());

        const int sh = SharpnessIndex(PathTracing_Sharpness());
        if (auto btn = Element(FindChild(self, B_PTSharpness)))
        {
            const auto text = SharpnessLabel(sh);
            g_assign(btn + Button_Label, text.c_str(), text.size());
        }
        if (auto list = Element(FindChild(self, Lst_PTSharpness)))
            g_listSelect(list, sh, 0, 0);
    }

    void PtPopupFillLists(uint8_t* self)
    {
        auto fill = [&](uint32_t listId, const auto& items)
        {
            auto list = Element(FindChild(self, listId));
            if (!list)
                return;
            if (g_listClear)
                g_listClear(list);
            else if (ItemCount(list) > 0)
                return;
            for (const auto& text : items)
                g_listAddItem(list, text.c_str(), 0);
            Field<uint8_t>(list, List_B6) = 1;
            Field<uint8_t>(list, List_Rows) = static_cast<uint8_t>(ItemCount(list));
            g_listLayout(list);
        };

        std::vector<std::wstring> modes;
        for (const wchar_t* k : ModeKeys)
            modes.emplace_back(g_localize(PtSection, k, Package, nullptr, 0, 1));
        fill(Lst_PTMode, modes);

        std::vector<std::wstring> upscalers;
        for (const wchar_t* k : UpscalerKeys)
            upscalers.emplace_back(g_localize(PtSection, k, Package, nullptr, 0, 1));
        fill(Lst_PTUpscaler, upscalers);

        std::vector<std::wstring> qualities;
        for (const wchar_t* k : QualityKeys)
            qualities.emplace_back(g_localize(PtSection, k, Package, nullptr, 0, 1));
        fill(Lst_PTQuality, qualities);

        std::vector<std::wstring> bounces;
        for (uint32_t v : BounceValues)
            bounces.push_back(std::format(L"{}", v));
        fill(Lst_PTBounces, bounces);

        std::vector<std::wstring> sharpnesses;
        for (int i = 0; i < static_cast<int>(std::size(SharpnessValues)); ++i)
            sharpnesses.push_back(SharpnessLabel(i));
        fill(Lst_PTSharpness, sharpnesses);
    }

    void PtPopupReset(uint8_t* self)
    {
        PtPopupCloseLists(self);
        PtPopupFillLists(self);
        PtPopupShowValues(self);
    }

    bool __fastcall PtPopupBind(uint8_t* self, void*)
    {
        auto package = Field<void*>(self, Handler_Package);
        Field<void*>(self, Handler_Page) = package && g_findArea ? g_findArea(package, P_PathTracingOptions) : nullptr;
        return Field<void*>(self, Handler_Page) != nullptr;
    }

    void __fastcall PtPopupLocalize(uint8_t* self, void*)
    {
        auto page = Field<void*>(self, Handler_Page);
        if (!page)
            return;
        g_setLocalized(page, L_Title, PtSection, L"OptionsTitle", Package, true);
        g_setLocalized(page, L_PTMode, PtSection, L"Mode", Package, true);
        g_setLocalized(page, L_PTUpscaler, PtSection, L"Upscaler", Package, true);
        g_setLocalized(page, L_PTQuality, PtSection, L"Quality", Package, true);
        g_setLocalized(page, L_PTBounces, PtSection, L"Bounces", Package, true);
        g_setLocalized(page, L_PTDenoiser, PtSection, L"Denoiser", Package, true);
        g_setLocalized(page, L_PTSharpness, PtSection, L"Sharpness", Package, true);
        g_setLocalized(page, B_Accept, GameSection, L"AcceptShaderOptions", GamePackage, true);
    }

    bool __fastcall PtPopupInitialise(uint8_t* self, void*, void* package)
    {
        if (Field<bool>(self, Handler_Initialised))
            return true;
        const bool ok = reinterpret_cast<Initialise_t>(g_pageVTbl[Slot_Initialise])(self, package);
        Field<bool>(self, Handler_Initialised) = ok;
        if (ok)
            PtPopupReset(self);
        return ok;
    }

    bool __fastcall PtPopupUninitialise(uint8_t* self, void*)
    {
        if (Field<bool>(self, Handler_Initialised))
        {
            reinterpret_cast<Bool_t>(g_pageVTbl[Slot_Uninit])(self);
            Field<bool>(self, Handler_Initialised) = false;
        }
        return true;
    }

    bool __fastcall PtPopupOnEvent(uint8_t* self, void*, uint8_t* event)
    {
        const uint32_t id = Field<uint32_t>(event, Event_Id);
        auto setHandled = [self](bool handled)
        {
            Field<bool>(Field<uint8_t*>(self, Handler_Menus), Menus_EventHandled) = handled;
        };

        for (const auto& d : PtDropdowns)
        {
            if (id == d.buttonId)
            {
                auto listChild = FindChild(self, d.listId);
                const bool open = listChild && !Shown(listChild);
                PtPopupCloseLists(self);
                if (open)
                {
                    Show(FindChild(self, B_PTCatchAll), true);
                    Show(listChild, true);
                    g_ptOpenButton = d.buttonId;
                    Focus(self, listChild);
                }
                else
                {
                    Focus(self, FindChild(self, d.buttonId));
                }
                setHandled(false);
                return false;
            }

            if (id == d.listId)
            {
                auto listChild = FindChild(self, d.listId);
                const short index = listChild ? Field<short>(Element(listChild), List_Selected) : -1;
                PtPopupCloseLists(self);
                Focus(self, FindChild(self, d.buttonId));
                if (index >= 0)
                {
                    if (d.listId == Lst_PTMode && static_cast<size_t>(index) < std::size(ModeKeys))
                        PathTracing_SetRenderMode(static_cast<uint32_t>(index));
                    else if (d.listId == Lst_PTUpscaler && static_cast<size_t>(index) < std::size(UpscalerKeys))
                        PathTracing_SetUpscaler(static_cast<uint32_t>(index));
                    else if (d.listId == Lst_PTQuality && static_cast<size_t>(index) < std::size(QualityKeys))
                        PathTracing_SetUpscaleQuality(static_cast<uint32_t>(index));
                    else if (d.listId == Lst_PTBounces && static_cast<size_t>(index) < std::size(BounceValues))
                        PathTracing_SetBounces(BounceValues[index]);
                    else if (d.listId == Lst_PTSharpness && static_cast<size_t>(index) < std::size(SharpnessValues))
                        PathTracing_SetSharpness(SharpnessValues[index]);
                    PtPopupShowValues(self);
                }
                setHandled(false);
                return false;
            }
        }

        if (id == B_PTCatchAll)
        {
            const uint32_t refocusId = g_ptOpenButton ? g_ptOpenButton : B_PTUpscaler;
            PtPopupCloseLists(self);
            Focus(self, FindChild(self, refocusId));
            setHandled(false);
            return false;
        }

        if (id == B_PTDenoiser)
        {
            if (auto check = FindChild(self, B_PTDenoiser))
                PathTracing_SetDenoiser(Field<uint8_t>(check, Check_Checked) != 0);
            PtPopupShowValues(self);
            setHandled(true);
            return true;
        }

        return reinterpret_cast<OnEvent_t>(g_pageVTbl[Slot_OnEvent])(self, event);
    }

    uint8_t* CreatePtPopup(void* menus)
    {
        if (!g_pageCtor || !g_pageVTbl)
            return nullptr;
        auto malloc = scct::GMalloc;
        auto memory = (*reinterpret_cast<Malloc_t**>(malloc))[0](malloc, PageSize, L"Menus");
        if (!memory)
            return nullptr;
        std::fill_n(static_cast<uint8_t*>(memory), PageSize, uint8_t{ 0 });
        g_pageCtor(memory, menus);
        *reinterpret_cast<uintptr_t**>(memory) = g_ptPopupVTable;
        return static_cast<uint8_t*>(memory);
    }

    void Handled(uint8_t* handler)
    {
        Field<bool>(Field<uint8_t*>(handler, Handler_Menus), Menus_EventHandled) = true;
    }

    // Returns true when the event was the Shadow Distance row's own
    bool DistanceEvent(uint8_t* self, uint32_t id)
    {
        auto listChild = FindChild(self, Lst_ShadowDistance);
        if (!listChild)
            return false;

        auto catchAll = Field<uint8_t*>(self, Handler_CatchAll);

        if (id == B_ShadowDistance)
        {
            for (auto group : Handler_Groups)
            {
                Show(Field<uint8_t*>(self, group), false);
                Field<uint8_t>(self, group + Group_Open) = 0;
            }

            const bool open = !Shown(listChild);
            auto button = FindChild(self, B_ShadowDistance);
            Show(catchAll, open);
            Show(listChild, open);
            Field<uint8_t*>(self, Handler_Refocus) = open ? button : nullptr;
            Focus(self, open ? listChild : button);
            Handled(self);
            return true;
        }

        if (id == Lst_ShadowDistance)
        {
            Show(listChild, false);
            Show(catchAll, false);
            Field<uint8_t*>(self, Handler_Refocus) = nullptr;
            Focus(self, FindChild(self, B_ShadowDistance));

            const short index = Field<short>(Element(listChild), List_Selected);
            if (index >= 0 && static_cast<size_t>(index) < std::size(Distances))
            {
                g_distance = Distances[index];
                ShowDistance(self);
                if (g_distance != TurnOffDistance_Scale())
                    Field<bool>(self, Handler_Modified) = true;
            }
            Handled(self);
            return true;
        }

        // The catch-all, or anything else, closes it; the page's own code then hides the catch-all
        Show(listChild, false);
        return false;
    }

    bool __fastcall OnEvent(uint8_t* self, void*, uint8_t* event)
    {
        const uint32_t id = Field<uint32_t>(event, Event_Id);

        if (id == B_PathTracingOptions && g_ptPopup && Field<bool>(g_ptPopup, Handler_Initialised))
            PtPopupReset(g_ptPopup);

        if (id == B_PathTracing)
        {
            if (auto check = FindChild(self, B_PathTracing))
            {
                g_pathTracing = Field<uint8_t>(check, Check_Checked) != 0;
                ShowPathTracing(self);
                Field<bool>(self, Handler_Modified) = true;
            }
            Handled(self);
            return true;
        }

        if (id == B_SMAA)
        {
            if (auto check = FindChild(self, B_SMAA))
            {
                g_smaa = Field<uint8_t>(check, Check_Checked) != 0;
                ShowSmaa(self);
                Field<bool>(self, Handler_Modified) = true;
            }
            Handled(self);
            return true;
        }

        if (DistanceEvent(self, id))
            return true;

        auto listChild = Field<uint8_t*>(self, Handler_ShadowList);
        auto list      = Field<uint8_t*>(self, Handler_ShadowItems);

        if (!listChild || !list || Field<uint32_t>(event, Event_Id) != Field<uint32_t>(listChild, Child_Id))
            return Original<OnEvent_t>(Slot_OnEvent)(self, event);

        const int16_t picked = Field<int16_t>(list, List_Selected);
        if (!IsExtra(picked))
            return Original<OnEvent_t>(Slot_OnEvent)(self, event);

        Field<int16_t>(list, List_Selected) = HighLevel;
        const bool result = Original<OnEvent_t>(Slot_OnEvent)(self, event);
        Field<int16_t>(list, List_Selected) = picked;

        *g_pendingLevel = picked;
        ShowLevel(self, picked);
        return result;
    }

    bool __fastcall Initialise(uint8_t* self, void*, void* package)
    {
        const bool wasInitialised = Field<bool>(self, Handler_Initialised);
        const bool ok = Original<Initialise_t>(Slot_Initialise)(self, package);
        if (!ok || wasInitialised)
            return ok;

        auto distanceChild = FindChild(self, Lst_ShadowDistance);
        if (auto distances = Element(distanceChild))
        {
            Show(distanceChild, false);
            Field<uint8_t>(distances, List_B6) = 1;
            if (ItemCount(distances) == 0)
            {
                for (float scale : Distances)
                    g_listAddItem(distances, DistanceText(scale).c_str(), 0);
                Field<uint8_t>(distances, List_Rows) = static_cast<uint8_t>(ItemCount(distances));
                g_listLayout(distances);
            }

            g_distance = TurnOffDistance_Scale();
            ShowDistance(self);
            spdlog::info("AdvancedPage: Shadow Distance row ready, {} items, showing {}", ItemCount(distances), g_distance);
        }
        else
        {
            spdlog::info("AdvancedPage: the Advanced page has no Shadow Distance row, stock options_PC in use");
        }

        g_smaa = Smaa_Enabled();
        ShowSmaa(self);

        g_pathTracing = PathTracing_Setting();
        ShowPathTracing(self);

        if (package && g_findArea && g_findArea(package, P_PathTracingOptions) && g_pageCtor)
        {
            auto menus = Field<void*>(self, Handler_Menus);
            if (!g_ptPopup || g_ptMenus != menus)
            {
                g_ptPopup = CreatePtPopup(menus);
                g_ptMenus = menus;
            }
            const bool bound = g_ptPopup && reinterpret_cast<Initialise_t>(g_ptPopupVTable[Slot_Initialise])(g_ptPopup, package);
            spdlog::info("AdvancedPage: P_PathTracingOptions handler {} {}", static_cast<void*>(g_ptPopup),
                bound ? "initialised" : "FAILED to initialise");
        }

        if (!g_pathTracingLogged)
        {
            g_pathTracingLogged = true;
            if (FindChild(self, B_PathTracing))
                spdlog::info("AdvancedPage: Path Tracing row ready, {}", pt::Device::Supported() ? "supported" : "not supported, greyed out");
            else
                spdlog::info("AdvancedPage: the Advanced page has no Path Tracing row");
        }

        auto list = Field<uint8_t*>(self, Handler_ShadowItems);
        if (!list)
            return ok;

        // Without HIGH (the device test the page makes) the extra levels are not offered either
        if (ItemCount(list) != HighLevel + 1)
        {
            spdlog::info("AdvancedPage: the shadow menu offers {} levels, none added", ItemCount(list));
            return ok;
        }

        for (int32_t level = HighLevel + 1; IsExtra(level); ++level)
            g_listAddItem(list, Text(level), 0);

        // As the page does after filling a list: every item shown, no scrolling
        Field<uint8_t>(list, List_Rows) = static_cast<uint8_t>(ItemCount(list));
        g_listLayout(list);

        spdlog::info("AdvancedPage: shadow levels 3-5 added, {} in the list", ItemCount(list));
        return ok;
    }

    bool __fastcall Uninitialise(uint8_t* self, void*)
    {
        if (g_ptPopup)
            PtPopupUninitialise(g_ptPopup, nullptr);
        return Original<Bool_t>(Slot_Uninit)(self);
    }

    void __fastcall Refresh(uint8_t* self, void*)
    {
        Original<Action_t>(Slot_Refresh)(self);

        auto engine = scct::GEngine;
        auto client = engine ? Field<uint8_t*>(static_cast<uint8_t*>(engine), Engine_Client) : nullptr;
        if (client)
            ShowLevel(self, Field<int32_t>(client, Client_ShadowLevel));

        g_distance = TurnOffDistance_Scale();
        ShowDistance(self);
        g_smaa = Smaa_Enabled();
        ShowSmaa(self);
        g_pathTracing = PathTracing_Setting();
        ShowPathTracing(self);
    }

    void __fastcall Localize(uint8_t* self, void*)
    {
        Original<Action_t>(Slot_Localize)(self);

        if (auto page = Field<void*>(self, Handler_Page))
        {
            g_setLocalized(page, L_ShadowDistance, DistanceSection, L"Label", Package, true);
            g_setLocalized(page, L_SMAA, L"SMAA", L"Label", Package, true);
            g_setLocalized(page, L_PathTracing, L"PathTracing", L"Label", Package, true);
            g_setLocalized(page, B_PathTracingOptions, PtSection, L"OptionsButton", Package, true);
        }
    }

    void __fastcall Apply(uint8_t* self, void*)
    {
        if (FindChild(self, B_ShadowDistance) && g_distance != TurnOffDistance_Scale() && !TurnOffDistance_Set(g_distance))
        {
            g_distance = TurnOffDistance_Scale();
            ShowDistance(self);
        }

        if (FindChild(self, B_SMAA) && g_smaa != Smaa_Enabled() && !Smaa_Set(g_smaa))
        {
            g_smaa = Smaa_Enabled();
            ShowSmaa(self);
        }

        if (FindChild(self, B_PathTracing) && g_pathTracing != PathTracing_Setting() && !PathTracing_Set(g_pathTracing))
        {
            g_pathTracing = PathTracing_Setting();
            ShowPathTracing(self);
        }

        Original<Action_t>(Slot_Apply)(self);
    }

    void __fastcall Defaults(uint8_t* self, void*)
    {
        Original<Action_t>(Slot_Defaults)(self);

        if (FindChild(self, B_SMAA))
        {
            g_smaa = false;   // default in EnhancedSCCT.ini
            ShowSmaa(self);
            if (g_smaa != Smaa_Enabled())
                Field<bool>(self, Handler_Modified) = true;
        }

        if (FindChild(self, B_PathTracing))
        {
            g_pathTracing = false;   // default in EnhancedSCCT.ini
            ShowPathTracing(self);
            if (g_pathTracing != PathTracing_Setting())
                Field<bool>(self, Handler_Modified) = true;
            PathTracing_SetRenderMode(0);
            PathTracing_SetUpscaler(0);
            PathTracing_SetUpscaleQuality(1);
            PathTracing_SetBounces(2);
            PathTracing_SetDenoiser(true);
            PathTracing_SetSharpness(0.25f);
        }

        if (!FindChild(self, B_ShadowDistance))
            return;

        g_distance = Distances[0];
        ShowDistance(self);
        if (g_distance != TurnOffDistance_Scale())
            Field<bool>(self, Handler_Modified) = true;
    }
}

FEATURE(PreInit, AdvancedPage)
{
    struct Patch
    {
        size_t slot;
        void*  replacement;
    };

    const Patch patches[] = {
        { Slot_OnEvent,    reinterpret_cast<void*>(&OnEvent) },
        { Slot_Initialise, reinterpret_cast<void*>(&Initialise) },
        { Slot_Uninit,     reinterpret_cast<void*>(&Uninitialise) },
        { Slot_Localize,   reinterpret_cast<void*>(&Localize) },
        { Slot_Apply,      reinterpret_cast<void*>(&Apply) },
        { Slot_Refresh,    reinterpret_cast<void*>(&Refresh) },
        { Slot_Defaults,   reinterpret_cast<void*>(&Defaults) },
    };

    auto advancedDtor = hook::pattern("C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? 74 3A E8 ? ? ? ? 8B 4E 48 8B 01 FF 50 38");
    auto pageCtor     = hook::pattern("56 8B F1 E8 ? ? ? ? 8B 44 24 08 C7 46 10 ? ? ? ? 50 8D 4E 18 C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? 89 46 14 E8 ? ? ? ? 33 C0 89 46 34 89 46 38");
    auto pureCall     = hook::pattern("A1 ? ? ? ? 85 C0 74 02 FF D0 6A 19");
    auto pendingRead  = hook::pattern("A1 ? ? ? ? 83 F8 FF 75 06 8B 87 B4 00 00 00");
    auto findArea     = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
    auto findChild    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto setText      = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
    auto setEnabled   = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
    auto setLocalized = hook::pattern("8B 4C 24 04 83 EC 48 85 C9 0F 84 ? ? ? ? 8B 44 24 50 50 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 56 8B 70 08 85 F6 0F 84 ? ? ? ? 8B 4C 24 60 8B 54 24 5C");
    auto localize     = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    auto setFocus     = hook::pattern("56 57 8B F9 8B 4F 24 85 C9 74 05 8B 01");
    auto listSelect   = hook::pattern("51 53 55 56 8B F1 8B 46 6C 57 66 8B BE A8 00 00 00");
    auto listAddItem  = hook::pattern("8B 44 24 08 83 EC 3C 55 8B 6C 24 44");
    auto listLayout   = hook::pattern("83 EC 0C 55 56 57 8B F1 8B 4E 04 33 FF");
    auto listClear    = hook::pattern("51 53 56 8B F1 8B 46 6C 57 8D 7E 68");
    auto assignCall   = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 28 E8 ? ? ? ? 5F 5E C2 04 00");
    if (advancedDtor.size() != 1 || pendingRead.size() != 1 || findChild.size() != 1 || setText.size() != 1 ||
        setEnabled.size() != 1 || setLocalized.size() != 1 || localize.size() != 1 || setFocus.size() != 1 || listSelect.size() != 1 ||
        listAddItem.size() != 1 || listLayout.size() != 1 || assignCall.size() != 1)
    {
        spdlog::error("AdvancedPage: pattern not found, not installed");
        return;
    }

    g_findChild    = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_setText      = reinterpret_cast<SetText_t>(setText.get_first(0));
    g_setEnabled   = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));
    g_setLocalized = reinterpret_cast<SetLocalized_t>(setLocalized.get_first(0));
    g_localize     = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_setFocus     = reinterpret_cast<SetFocus_t>(setFocus.get_first(0));
    g_listSelect   = reinterpret_cast<ListSelect_t>(listSelect.get_first(0));
    g_listAddItem  = reinterpret_cast<ListAddItem_t>(listAddItem.get_first(0));
    g_listLayout   = reinterpret_cast<ListLayout_t>(listLayout.get_first(0));
    g_assign       = reinterpret_cast<Assign_t>(injector::GetBranchDestination(assignCall.get_first(0x16)).as_int());
    g_pendingLevel = *pendingRead.get_first<int32_t*>(1);
    if (findArea.size() == 1)
        g_findArea = reinterpret_cast<FindArea_t>(findArea.get_first(0));
    if (listClear.size() == 1)
        g_listClear = reinterpret_cast<Action_t>(listClear.get_first(0));
    if (pageCtor.size() == 1 && pureCall.size() == 1)
    {
        auto candidateVTbl = *pageCtor.get_first<const uintptr_t*>(25);
        if (scct::IsExeCode(candidateVTbl[Slot_OnEvent]) && scct::IsExeCode(candidateVTbl[Slot_Initialise]) &&
            scct::IsExeCode(candidateVTbl[Slot_Uninit]) && candidateVTbl[Slot_Bind] == reinterpret_cast<uintptr_t>(pureCall.get_first(0)))
        {
            g_pageCtor = reinterpret_cast<Ctor_t>(pageCtor.get_first(0));
            g_pageVTbl = candidateVTbl;
            std::copy_n(g_pageVTbl, PageSlots, g_ptPopupVTable);
            g_ptPopupVTable[Slot_OnEvent]    = reinterpret_cast<uintptr_t>(&PtPopupOnEvent);
            g_ptPopupVTable[Slot_Initialise] = reinterpret_cast<uintptr_t>(&PtPopupInitialise);
            g_ptPopupVTable[Slot_Uninit]     = reinterpret_cast<uintptr_t>(&PtPopupUninitialise);
            g_ptPopupVTable[Slot_Bind]       = reinterpret_cast<uintptr_t>(&PtPopupBind);
            g_ptPopupVTable[Slot_Localize]   = reinterpret_cast<uintptr_t>(&PtPopupLocalize);
        }
    }

    // The Advanced handler's destructor puts its vtable back
    auto vtable = *advancedDtor.get_first<uintptr_t*>(2);

    for (const auto& patch : patches)
    {
        if (!scct::IsExeCode(vtable[patch.slot]))
        {
            spdlog::error("AdvancedPage: Advanced vtable slot {} is {:08X}, not the exe's code; not installed",
                patch.slot, vtable[patch.slot]);
            return;
        }
    }

    DWORD previous = 0;
    if (!VirtualProtect(vtable, AdvancedSlots * sizeof(uintptr_t), PAGE_READWRITE, &previous))
    {
        spdlog::error("AdvancedPage: VirtualProtect on the Advanced vtable failed ({})", GetLastError());
        return;
    }

    std::copy_n(vtable, AdvancedSlots, g_original);
    for (const auto& patch : patches)
        vtable[patch.slot] = reinterpret_cast<uintptr_t>(patch.replacement);

    VirtualProtect(vtable, AdvancedSlots * sizeof(uintptr_t), previous, &previous);
    spdlog::info("AdvancedPage: Advanced handler slots patched");
}

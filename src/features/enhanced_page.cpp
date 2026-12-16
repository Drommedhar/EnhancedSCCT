#include "stdafx.h"
#include "enhanced_page.hpp"

namespace EnhancedPage
{
    namespace
    {
        constexpr ptrdiff_t Menus_Handled    = 0x14;   // bool
        constexpr ptrdiff_t Child_Element    = 0x08;
        constexpr ptrdiff_t Child_Visible    = 0x18;   // bit 0
        constexpr ptrdiff_t Check_Checked    = 0x50;   // byte, a checkbox child's state after the click
        constexpr size_t    Check_SetChecked = 0x1C / sizeof(void*);
        constexpr ptrdiff_t Button_Label     = 0x28;   // wstring
        constexpr ptrdiff_t List_ItemsBegin  = 0x6C;
        constexpr ptrdiff_t List_ItemsEnd    = 0x70;
        constexpr size_t    List_ItemSize    = 0x3C;
        constexpr ptrdiff_t List_Rows        = 0xA6;   // byte, rows shown
        constexpr ptrdiff_t List_Selected    = 0xA8;   // short
        constexpr ptrdiff_t List_B6          = 0xB6;   // Bind sets it on the stock pages' lists; set alike
        constexpr ptrdiff_t Slider_Value     = 0x8C;   // float

        constexpr const wchar_t* GamePackage = L"Localization\\PreGame_PC";
        constexpr const wchar_t* GameSection = L"MenuSettings";

        using Action_t       = void(__thiscall*)(void* self);
        using FindArea_t     = void*(__thiscall*)(void* package, uint32_t id);
        using FindChild_t    = uint8_t*(__thiscall*)(void* page, uint32_t id);
        using SetChecked_t   = void(__thiscall*)(void* child, bool checked);
        using SetEnabled_t   = void(__thiscall*)(void* child, bool enabled);
        using SetText_t      = void(__thiscall*)(void* element, const wchar_t* text);
        using SetValue_t     = void(__thiscall*)(void* slider, float value);
        using SetFocus_t     = void(__thiscall*)(void* page, void* child);
        using ListSelect_t   = bool(__thiscall*)(void* list, int index, int unknown1, int unknown2);
        using ListAddItem_t  = void(__thiscall*)(void* list, const wchar_t* text, int unknown);
        using Assign_t       = void*(__thiscall*)(void* string, const wchar_t* text, size_t length);
        using SetLocalized_t = bool(__cdecl*)(void* page, uint32_t id, const wchar_t* section, const wchar_t* key,
                                              const wchar_t* package, bool caps);
        using Localize_t     = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                        const wchar_t* language, int unknown, int optional);

        FindArea_t     g_findArea = nullptr;
        FindChild_t    g_findChild = nullptr;
        SetText_t      g_setText = nullptr;
        SetEnabled_t   g_setEnabled = nullptr;
        SetValue_t     g_setValue = nullptr;
        SetLocalized_t g_setLocalized = nullptr;
        Localize_t     g_localize = nullptr;
        SetFocus_t     g_setFocus = nullptr;
        ListSelect_t   g_listSelect = nullptr;
        ListAddItem_t  g_listAddItem = nullptr;
        Action_t       g_listLayout = nullptr;
        Action_t       g_listClear = nullptr;
        Assign_t       g_assign = nullptr;

        uint8_t* Element(uint8_t* child)
        {
            return child ? Field<uint8_t*>(child, Child_Element) : nullptr;
        }
    }

    bool Resolve()
    {
        static const bool resolved = [] {
            auto findArea     = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
            auto findChild    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
            auto setText      = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
            auto setEnabled   = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
            auto setValue     = hook::pattern("51 D9 44 24 08 56 8B F1 D9 86 8C 00 00 00 DA E9 DF E0 F6 C4 44");
            auto setLocalized = hook::pattern("8B 4C 24 04 83 EC 48 85 C9 0F 84 ? ? ? ? 8B 44 24 50 50 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 56 8B 70 08 85 F6 0F 84 ? ? ? ? 8B 4C 24 60 8B 54 24 5C");
            auto localize     = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
            auto setFocus     = hook::pattern("56 57 8B F9 8B 4F 24 85 C9 74 05 8B 01");
            auto listSelect   = hook::pattern("51 53 55 56 8B F1 8B 46 6C 57 66 8B BE A8 00 00 00");
            auto listAddItem  = hook::pattern("8B 44 24 08 83 EC 3C 55 8B 6C 24 44");
            auto listLayout   = hook::pattern("83 EC 0C 55 56 57 8B F1 8B 4E 04 33 FF");
            auto listClear    = hook::pattern("51 53 56 8B F1 8B 46 6C 57 8D 7E 68");
            auto assignCall   = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 28 E8 ? ? ? ? 5F 5E C2 04 00");
            if (findArea.size() != 1 || findChild.size() != 1 || setText.size() != 1 || setEnabled.size() != 1 ||
                setValue.size() != 1 || setLocalized.size() != 1 || localize.size() != 1 || setFocus.size() != 1 ||
                listSelect.size() != 1 || listAddItem.size() != 1 || listLayout.size() != 1 || assignCall.size() != 1)
            {
                spdlog::error("EnhancedPage: pattern not found, the Enhanced tab's Graphics, Path tracing and HDR pages get no handler");
                return false;
            }

            g_findArea     = reinterpret_cast<FindArea_t>(findArea.get_first(0));
            g_findChild    = reinterpret_cast<FindChild_t>(findChild.get_first(0));
            g_setText      = reinterpret_cast<SetText_t>(setText.get_first(0));
            g_setEnabled   = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));
            g_setValue     = reinterpret_cast<SetValue_t>(setValue.get_first(0));
            g_setLocalized = reinterpret_cast<SetLocalized_t>(setLocalized.get_first(0));
            g_localize     = reinterpret_cast<Localize_t>(localize.get_first(0));
            g_setFocus     = reinterpret_cast<SetFocus_t>(setFocus.get_first(0));
            g_listSelect   = reinterpret_cast<ListSelect_t>(listSelect.get_first(0));
            g_listAddItem  = reinterpret_cast<ListAddItem_t>(listAddItem.get_first(0));
            g_listLayout   = reinterpret_cast<Action_t>(listLayout.get_first(0));
            g_assign       = reinterpret_cast<Assign_t>(injector::GetBranchDestination(assignCall.get_first(0x16)).as_int());
            if (listClear.size() == 1)
                g_listClear = reinterpret_cast<Action_t>(listClear.get_first(0));
            return true;
        }();
        return resolved;
    }

    bool Bind(uint8_t* handler, uint32_t pageId)
    {
        auto package = Field<void*>(handler, Handler_Package);
        Field<void*>(handler, Handler_Page) = package ? g_findArea(package, pageId) : nullptr;
        return Field<void*>(handler, Handler_Page) != nullptr;
    }

    uint8_t* Child(uint8_t* handler, uint32_t id)
    {
        auto page = Field<void*>(handler, Handler_Page);
        return page ? g_findChild(page, id) : nullptr;
    }

    void Handled(uint8_t* handler)
    {
        Field<bool>(Field<uint8_t*>(handler, Handler_Menus), Menus_Handled) = true;
    }

    void SetModified(uint8_t* handler, bool modified)
    {
        Field<bool>(handler, Handler_Modified) = modified;
    }

    bool FocusTab(uint8_t* page, uint32_t id)
    {
        auto child = page && g_findChild ? g_findChild(page, id) : nullptr;
        if (!child || !g_setFocus) return false;
        g_setFocus(page, child);
        return true;
    }

    void Focus(uint8_t* handler, uint32_t id)
    {
        if (auto child = Child(handler, id))
            g_setFocus(Field<void*>(handler, Handler_Page), child);
    }

    bool Visible(uint8_t* handler, uint32_t id)
    {
        auto child = Child(handler, id);
        return child && (Field<uint8_t>(child, Child_Visible) & 1);
    }

    void Show(uint8_t* handler, uint32_t id, bool visible)
    {
        if (auto child = Child(handler, id))
            Field<uint8_t>(child, Child_Visible) = static_cast<uint8_t>((Field<uint8_t>(child, Child_Visible) & ~1) | (visible ? 1 : 0));
    }

    void Enable(uint8_t* handler, uint32_t id, bool enabled)
    {
        if (auto child = Child(handler, id))
            g_setEnabled(child, enabled);
    }

    std::wstring Text(const wchar_t* section, const wchar_t* key, const wchar_t* package)
    {
        auto text = g_localize(section, key, package, nullptr, 0, 1);
        return std::wstring(text ? text : L"");
    }

    std::wstring OnOff(bool on)
    {
        return Text(GameSection, on ? L"ON" : L"OFF", GamePackage);
    }

    void SetText(uint8_t* handler, uint32_t id, const std::wstring& text)
    {
        if (auto element = Element(Child(handler, id)))
            g_setText(element, text.empty() ? L" " : text.c_str());
    }

    void Localize(uint8_t* handler, uint32_t id, const wchar_t* section, const wchar_t* key)
    {
        if (auto page = Field<void*>(handler, Handler_Page))
            g_setLocalized(page, id, section, key, Package, true);
    }

    void LocalizeBar(uint8_t* handler)
    {
        Localize(handler, B_EnhancedGeneral, L"EnhancedPages", L"General");
        Localize(handler, B_EnhancedGraphics, L"EnhancedPages", L"Graphics");
        Localize(handler, B_EnhancedPathTracing, L"EnhancedPages", L"PathTracing");
        Localize(handler, B_EnhancedHdr, L"EnhancedPages", L"Hdr");
    }

    bool Checked(uint8_t* handler, uint32_t id)
    {
        auto check = Child(handler, id);
        return check && Field<uint8_t>(check, Check_Checked) != 0;
    }

    void SetChecked(uint8_t* handler, uint32_t id, bool checked)
    {
        auto check = Child(handler, id);
        if (check && (Field<uint8_t>(check, Check_Checked) != 0) != checked)
            reinterpret_cast<SetChecked_t>((*reinterpret_cast<uintptr_t**>(check))[Check_SetChecked])(check, checked);
    }

    void SetLabel(uint8_t* handler, uint32_t button, const std::wstring& text)
    {
        if (auto element = Element(Child(handler, button)))
            g_assign(element + Button_Label, text.c_str(), text.size());
    }

    void FillList(uint8_t* handler, uint32_t id, const std::vector<std::wstring>& items)
    {
        auto list = Element(Child(handler, id));
        if (!list)
            return;
        if (g_listClear)
            g_listClear(list);
        else if (Field<uint8_t*>(list, List_ItemsEnd) != Field<uint8_t*>(list, List_ItemsBegin))
            return;
        for (const auto& text : items)
            g_listAddItem(list, text.c_str(), 0);
        Field<uint8_t>(list, List_B6) = 1;
        Field<uint8_t>(list, List_Rows) = static_cast<uint8_t>(
            (Field<uint8_t*>(list, List_ItemsEnd) - Field<uint8_t*>(list, List_ItemsBegin)) / List_ItemSize);
        g_listLayout(list);
    }

    bool FocusListItem(uint8_t* page, uint32_t id, int index)
    {
        if (!FocusTab(page, id)) return false;
        auto list = Element(g_findChild(page, id));
        if (!list || !g_listSelect) return false;
        g_listSelect(list, index, 0, 0);
        return Field<int16_t>(list, List_Selected) == index;
    }

    void SelectItem(uint8_t* handler, uint32_t id, int index)
    {
        if (auto list = Element(Child(handler, id)))
            g_listSelect(list, index, 0, 0);
    }

    int SelectedItem(uint8_t* handler, uint32_t id)
    {
        auto list = Element(Child(handler, id));
        return list ? Field<short>(list, List_Selected) : -1;
    }

    void SetSlider(uint8_t* handler, uint32_t id, int position)
    {
        if (auto slider = Element(Child(handler, id)))
            g_setValue(slider, static_cast<float>(position));
    }

    int SliderPosition(uint8_t* handler, uint32_t id)
    {
        auto slider = Element(Child(handler, id));
        return slider ? static_cast<int>(std::lround(Field<float>(slider, Slider_Value))) : 0;
    }

    void Dropdowns::Close(uint8_t* handler)
    {
        Show(handler, B_CatchAll, false);
        for (auto row : rows)
            Show(handler, row->other, false);
        open = 0;
    }

    bool Dropdowns::OnEvent(uint8_t* handler, uint32_t id, uint32_t fallbackFocus, const Row*& picked, int& index)
    {
        picked = nullptr;
        index = -1;
        for (auto row : rows)
        {
            if (id == row->control)
            {
                const bool opening = Child(handler, row->other) && !Visible(handler, row->other);
                Close(handler);
                if (opening)
                {
                    Show(handler, B_CatchAll, true);
                    Show(handler, row->other, true);
                    open = row->control;
                    Focus(handler, row->other);
                }
                else
                {
                    Focus(handler, row->control);
                }
                Handled(handler);
                return true;
            }

            if (id == row->other)
            {
                index = SelectedItem(handler, row->other);
                picked = row;
                Close(handler);
                Focus(handler, row->control);
                Handled(handler);
                return true;
            }
        }

        if (id == B_CatchAll)
        {
            const uint32_t refocus = open ? open : fallbackFocus;
            Close(handler);
            Focus(handler, refocus);
            Handled(handler);
            return true;
        }
        return false;
    }
}

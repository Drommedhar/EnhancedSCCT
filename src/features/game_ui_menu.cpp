#include "stdafx.h"
#include "game_ui.hpp"
#include "enhanced_page.hpp"
#include "scct_globals.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_menu.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_protocol.h"
#include <charconv>
#include <cmath>
#include <fstream>
#include <unordered_map>

namespace GameUI
{
    namespace
    {
        using namespace ee::gameui::menu;
        using EnhancedPage::Field;
        std::vector<SaveRow> saves;
        uint8_t* saveList = nullptr;
        struct Definition
        {
            Kind kind;
            std::string name;
        };
        struct Schema
        {
            std::string name;
            std::unordered_map<uint32_t, Definition> controls;
        };
        using Catalog = std::unordered_map<uint32_t, Schema>;

        std::string Caption(std::string name)
        {
            auto start = name.find('_');
            if (start != name.npos) name.erase(0, start + 1);
            std::string result;
            for (unsigned char ch : name)
            {
                if (isupper(ch) && !result.empty() && islower(static_cast<unsigned char>(result.back()))) result += ' ';
                result += ch == '_' ? ' ' : ch;
            }
            return result;
        }

        // Only identify control types and names. Geometry, palettes, textures and animation stay in the game.
        void IndexPackage(Catalog& catalog, const std::filesystem::path& path)
        {
            static const std::unordered_map<std::string, Kind> types{
                {"<BUTTONINST>", Kind::Button}, {"<TEXT>", Kind::Text}, {"<LIST>", Kind::Item},
                {"<EDITBOX>", Kind::Edit}, {"<SLIDER>", Kind::Slider}, {"<CHECKBOXINST>", Kind::Check},
                {"<RADIOBUTTONINST>", Kind::Check}};
            std::ifstream file(path);
            std::string line, tag;
            uint32_t id = 0;
            Schema* page = nullptr;
            while (std::getline(file, line))
            {
                if (line == "</Page>") page = nullptr;
                if (line == "<Page>" || (page && types.contains(line))) tag = line;
                else if (!tag.empty() && line.starts_with("<ID>"))
                    std::from_chars(line.data() + 4, line.data() + line.size(), id);
                else if (!tag.empty() && line.starts_with("<NAME>") && line.ends_with("</NAME>"))
                {
                    auto raw = line.substr(6, line.size() - 13);
                    if (tag == "<SLIDER>" && (raw.starts_with("Slider_") || raw.starts_with("SliderBar_")))
                    {
                        tag.clear();
                        continue;
                    }
                    auto name = Caption(raw);
                    if (tag == "<Page>")
                    {
                        page = &catalog[id];
                        page->name = name;
                    }
                    else if (page) page->controls[id] = {types.at(tag), name};
                    tag.clear();
                }
            }
        }

        Catalog ReadCatalog()
        {
            Catalog result;
            std::error_code ec;
            for (auto& entry : std::filesystem::directory_iterator(L"Enhanced\\Data\\Magma\\DataPC", ec))
                if (entry.path().extension() == L".mgm") IndexPackage(result, entry.path());
            spdlog::info("GameUI: indexed {} semantic pages", result.size());
            return result;
        }

        template<size_t N> void CopyText(char (&target)[N], const std::string& value)
        {
            size_t count = std::min(N - 1, value.size());
            while (count && count < value.size() && (value[count] & 0xc0) == 0x80) --count;
            std::memcpy(target, value.data(), count);
            target[count] = 0;
        }

        using EnhancedPage::Crc32;
        Role TableRole(uint32_t page, uint32_t child)
        {
            if (page == Crc32("P_MenuLoadGame") || page == Crc32("P_CoopLoadGame"))
            {
                if (child == Crc32("Lst_Saves")) return Role::SaveName;
                if (child == Crc32("L_Name")) return Role::NameHeader;
                if (child == Crc32("L_Date_time")) return Role::TimeHeader;
            }
            if (page != Crc32("P_Controls_keyboard") && page != Crc32("P_Controls_joystick")) return Role::Generic;
            switch (child)
            {
            case Crc32("Lst_ControlTitles"): return Role::Heading;
            case Crc32("Lst_ControlNames"): case Crc32("Lst_JoyActionNames"): return Role::Action;
            case Crc32("Lst_ControlItemA"): case Crc32("Lst_JoystickBindings"): return Role::Primary;
            case Crc32("Lst_ControlItemB"): return Role::Secondary;
            case Crc32("Lst_ControlItemC"): return Role::Third;
            case Crc32("B_Display"): case Crc32("B_Sounds"): case Crc32("B_Controls"):
            case Crc32("B_Enhanced"): return Role::Tab;
            default: return Role::Generic;
            }
        }
        struct Context
        {
            uint32_t page;
            uint8_t* focus;
            int first;
        };

        // All columns scroll as a unit, including group headings and empty key slots.
        Context TableContext(uint8_t* page)
        {
            Context result{Field<uint32_t>(page, 0x14), Field<uint8_t*>(page, 0x24), 0};
            if (!result.focus) return result;
            auto role = TableRole(result.page, Field<uint32_t>(result.focus, 4));
            if (role < Role::Primary || role > Role::SaveName) return result;
            auto list = Field<uint8_t*>(result.focus, 8);
            if (list) result.first = std::max(0, Field<int16_t>(list, 0xa8) - (role == Role::SaveName ? 4 : 7));
            return result;
        }
    }

    void UpdateSaveList(uint8_t* list, std::vector<SaveRow> names)
    {
        saveList = list;
        saves = std::move(names);
    }

    std::string MenuLabel(const uint8_t* item)
    {
        if (!item || !scct::IsReadable(item, 28)) return {};
        item += 4;
        uint32_t length, capacity;
        std::memcpy(&length, item + 16, sizeof length);
        std::memcpy(&capacity, item + 20, sizeof capacity);
        if (!length || length > 4096 || capacity < length) return {};
        auto text = capacity < 8 ? reinterpret_cast<const wchar_t*>(item) : *reinterpret_cast<const wchar_t* const*>(item);
        if (!text || !scct::IsReadable(text, (length + 1) * 2) || text[length]) return {};
        std::string utf8(length * 4, 0);
        auto n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, length, utf8.data(), int(utf8.size()), nullptr, nullptr);
        utf8.resize(n);
        return utf8;
    }

    namespace
    {
        void AddList(Page& out, uint8_t* element, Control row, int firstRow)
        {
            auto first = Field<uint8_t*>(element, 0x6c);
            auto end = Field<uint8_t*>(element, 0x70);
            if (!first || end <= first || end - first > 4096 * 0x3c) return;
            auto current = Field<int16_t>(element, 0xa8);
            auto total = int((end - first) / 0x3c);
            if (!scct::IsReadable(first, total * 0x3c)) return;
            bool focused = row.focused;
            bool table = row.role != Role::Generic;
            auto start = table ? firstRow : std::clamp(current - 5, 0, std::max(0, total - 12));
            int visible = visibleRows(row.role);
            for (int i = start; i < std::min(total, start + visible) && out.count < std::size(out.controls); ++i)
            {
                auto item = first + i * 0x3c;
                auto label = MenuLabel(item);
                bool fromSave = element == saveList && size_t(i) < saves.size();
                if (fromSave) label = saves[i].name;
                if (label.find_first_not_of(" \t") == label.npos || label.find("YOU SHOULD NOT SEE THIS") != label.npos) continue;
                if (row.role == Role::Heading || row.role == Role::Action) row.kind = Kind::Text;
                row.focused = focused && i == current;
                row.checked = (!table || row.role == Role::SaveName) && i == current;
                row.value = i;
                CopyText(row.text, label);
                out.controls[out.count++] = row;
                if (fromSave && row.role == Role::SaveName && out.count < std::size(out.controls))
                {
                    auto& date = out.controls[out.count++];
                    date = row;
                    date.role = Role::SaveTime;
                    date.checked = false;
                    CopyText(date.text, saves[i].date);
                }
            }
        }

        void AddControl(Page& out, uint8_t* child, const Definition& def, Context context)
        {
            auto element = Field<uint8_t*>(child, 8);
            if (!element || !(Field<uint8_t>(child, 0x18) & 1)) return;
            Control row{Field<uint32_t>(child, 4), def.kind, uint8_t(context.focus == child), 1};
            row.role = TableRole(context.page, row.id);
            if (context.page == Crc32("P_Controls_keyboard") &&
                (row.id == Crc32("L_SensitivityMouse") || row.id == Crc32("L_SensitivityValue") ||
                 row.id == Crc32("L_InvertMouse") || row.id == Crc32("L_InvertMouseValue"))) return;
            if (context.page == Crc32("P_Controls_joystick") &&
                (row.id == Crc32("T_CurrentJoyTitle") || row.id == Crc32("T_UseJoystick") ||
                 row.id == Crc32("L_UseJoystickValue") || row.id == Crc32("L_SensitivityJoystick") ||
                 row.id == Crc32("L_JoySensitivityValue"))) return;
            if (row.kind != Kind::Text) row.enabled = (Field<uint8_t>(child, 0x4c) & 2) != 0;
            std::string text;
            switch (def.kind)
            {
            case Kind::Item: return AddList(out, element, row, context.first);
            case Kind::Button: text = MenuLabel(element + 0x28); break;
            case Kind::Check: row.checked = Field<uint8_t>(child, 0x50) != 0; break;
            case Kind::Slider:
                row.value = int(std::lround(Field<float>(element, 0x8c)));
                break;
            case Kind::Edit:
                text = MenuLabel(element + 0x6c);
                if (def.name.find("Password") != std::string::npos || def.name.find("Pass") != std::string::npos)
                    text.assign(text.size(), '*');
                break;
            case Kind::Text:
                text = MenuLabel(element + 0x38);
                if (text.empty() || text == " ") return;
                break;
            }
            if (row.id == Crc32("B_CurrentJoystick") && !text.empty()) text = "Controller    " + text;
            CopyText(row.text, text.empty() ? def.name : text);
            out.controls[out.count++] = row;
        }
    }

    bool MenuSnapshot(ee::gameui::menu::Page& out, uint8_t* page)
    {
        static const auto pages = ReadCatalog();
        auto schema = pages.find(Field<uint32_t>(page, 0x14));
        if (schema == pages.end()) return false;
        out = {};
        CopyText(out.name, schema->second.name);
        auto context = TableContext(page);
        auto first = Field<uint8_t**>(page, 8);
        auto end = Field<uint8_t**>(page, 12);
        if (!first || end <= first || end - first > 2048) return false;
        for (; first < end && out.count < std::size(out.controls); ++first)
        {
            if (!*first) continue;
            auto def = schema->second.controls.find(Field<uint32_t>(*first, 4));
            if (def == schema->second.controls.end()) continue;
            if (Field<uint32_t>(*first, 4) == EnhancedPage::Crc32("L_Title"))
            {
                auto element = Field<uint8_t*>(*first, 8);
                auto title = element ? MenuLabel(element + 0x38) : std::string{};
                if (!title.empty() && title != " ") CopyText(out.name, title);
                continue;
            }
            AddControl(out, *first, def->second, context);
        }
        return true;
    }
}

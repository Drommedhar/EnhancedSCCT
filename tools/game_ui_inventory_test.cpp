// Exports the same UTF-8 detail strings used by the game bridge, without launching the game.
#include "../src/features/game_ui_inventory.hpp"
#include <filesystem>
#include <iostream>

std::string value(const std::wstring& path, const wchar_t* section, const wchar_t* key)
{
    wchar_t buffer[256]{};
    auto length = GetPrivateProfileStringW(section, key, L"", buffer, 256, path.c_str());
    char text[1024]{};
    auto bytes = WideCharToMultiByte(CP_UTF8, 0, buffer, length, text, sizeof text, nullptr, nullptr);
    return {text, size_t(bytes)};
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 2) return 1;
    auto data = std::filesystem::absolute(argv[1]);
    auto lighthouse = data / "Maps" / "01_Lighthouse.ini";
    auto seoul = data / "Maps" / "09_SeoulTwo.ini";
    if (!GameUI::HasBriefing(lighthouse) || GameUI::HasBriefing(seoul)) return 3;
    auto direct = std::filesystem::temp_directory_path() / ("gameui-direct-" + std::to_string(GetCurrentProcessId()) + ".ini");
    std::filesystem::copy_file(lighthouse, direct);
    bool skipped = WritePrivateProfileStringW(L"General", L"Flag", L"NoBriefing", direct.c_str()) &&
        WritePrivateProfileStringW(L"General", L"UseCustomEquipment", L"false", direct.c_str()) &&
        !GameUI::Setting(direct, L"BRIEFING", L"PersoName[0]").empty() && !GameUI::HasBriefing(direct);
    std::filesystem::remove(direct);
    if (!skipped) return 4;
    auto locale = data / L"System" / L"Localization";
    for (auto& file : std::filesystem::directory_iterator(data / L"Maps"))
    {
        auto map = file.path().stem().string();
        if (file.path().extension() != ".ini" || map.size() < 4 || map[2] != '_' ||
            !std::isdigit(map[0]) || !std::isdigit(map[1])) continue;
        for (unsigned type = 0; type < std::size(GameUI::InventorySections); ++type)
        {
            wchar_t probe[4];
            if (!GetPrivateProfileSectionW(GameUI::InventorySections[type], probe, 4, file.path().c_str())) continue;
            auto key = L"LoadOutType[" + std::to_wstring(type) + L"]";
            auto label = value(locale / "PreGameMenus.int", L"LOADOUT", key.c_str());
            auto items = GameUI::InventoryDetail(file.path(), type, [&](const wchar_t* item) {
                return value(locale / "Equipments.int", item, L"Name");
            });
            if (label.empty() || items.empty()) return 2;
            std::cout << map << '\t' << type << '\t' << label << '\n' << items << "\n\n";
        }
    }
}

#pragma once
#include <windows.h>
#include <string>

namespace GameUI
{
    inline constexpr const wchar_t* InventorySections[] = {
        L"Echelon.EMissionManager", L"LOADOUT_STEALTH", L"LOADOUT_ASSAULT"
    };

    inline std::wstring Setting(const std::wstring& ini, const wchar_t* section, const std::wstring& key)
    {
        wchar_t value[256]{};
        GetPrivateProfileStringW(section, key.c_str(), L"", value, std::size(value), ini.c_str());
        return value;
    }

    inline bool HasBriefing(const std::wstring& ini)
    {
        if (_wcsicmp(Setting(ini, L"General", L"Flag").c_str(), L"NoBriefing") == 0) return false;
        return !Setting(ini, L"BRIEFING", L"PersoName[0]").empty();
    }

    // Display only. The stock page includes the initial clip and the camera from
    // EMissionManager.InitInventory in addition to the map's extra quantities.
    template<class LocalizedName>
    std::string InventoryDetail(const std::wstring& ini, unsigned type, LocalizedName name)
    {
        if (type >= std::size(InventorySections)) return {};
        auto section = InventorySections[type];
        auto count = [&](const wchar_t* key) {
            unsigned value = GetPrivateProfileIntW(section, key, 0, ini.c_str());
            return value <= 999 ? value : 0u;
        };
        std::string rows;
        auto add = [&](const wchar_t* key, unsigned quantity, bool attachment = false) {
            if (!quantity) return;
            auto label = name(key);
            if (label.empty()) return;
            if (!rows.empty()) rows += '\n';
            rows += label;
            rows += '\t';
            if (!attachment) rows += std::to_string(quantity);
        };

        // EAmmoF2000, EAmmoFn7, EAmmoSniper and EAmmoShotgun define the clip sizes.
        add(L"FN2000", 30 * (1 + count(L"AmmoClipSC20k")));
        auto launcher = count(L"AttachLauncher");
        add(L"LAUNCHER", launcher, true);
        add(L"FOREGRIP", count(L"AttachForegrip"), true);
        if (count(L"AttachSniper")) add(L"SCOPE", 6 * (1 + count(L"AmmoClipSniper")));
        if (count(L"AttachShotgun")) add(L"SHOTGUN", 7 * (1 + count(L"AmmoClipShotgun")));
        add(L"FN7", 20 * (1 + count(L"AmmoClip57")));
        if (launcher)
        {
            add(L"STICKYCAMERA", 1 + count(L"StickyCamera"));
            add(L"STICKYSHOCKER", count(L"StickyShocker"));
            add(L"GAZGRENADE", count(L"GazGrenade"));
            add(L"RINGAIRFOILROUND", count(L"RingAirfoilRound"));
        }
        add(L"FRAGGRENADE", count(L"FragGrenade"));
        add(L"FLASHGRENADE", count(L"FlashGrenade"));
        add(L"SMOKEGRENADE", count(L"SmokeGrenade"));
        add(L"INFRAREDSTRESSGEN", count(L"InfraRedStressGen"));
        add(L"WALLMINE", count(L"WallMine"));
        return rows;
    }
}

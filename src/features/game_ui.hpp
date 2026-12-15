#pragma once

namespace GameUI
{
    void Install(const std::string& channel, bool diagnostics);
    void Playing();
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    void MenuTick(uint8_t* current);
    void Cancel();
    void Opened(uint8_t* loadout);
    void Accept(uint8_t* loadout);
}

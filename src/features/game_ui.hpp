#pragma once

namespace GameUI
{
    void Install(const std::string& channel);
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    void Cancel();
    void Opened(uint8_t* loadout);
    void Accept(uint8_t* loadout);
}

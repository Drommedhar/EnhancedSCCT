#pragma once

namespace GameUI
{
    void Install(const std::string& channel);
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    void Accept(uint8_t* loadout);
}

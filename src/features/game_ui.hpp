#pragma once

namespace GameUI
{
    void Install(const std::string& channel, bool diagnostics);
    void Playing();
    void BeforeStack(uint8_t* stack);
    bool Presenting();
    bool WaitingForChoice();
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    bool MenuTick(uint8_t* current);
    void Cancel();
    void Opened(uint8_t* loadout);
    void Accept(uint8_t* loadout);
}

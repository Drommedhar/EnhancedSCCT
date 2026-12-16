#pragma once

struct IDirect3DDevice9;
struct IDirect3DSurface9;

namespace GameUI
{
    void Install(const std::string& channel, bool diagnostics);
    void Playing();
    bool BeforeStack(uint8_t* stack);
    bool ProgressBar(float progress);
    bool GraphicsActive();
    void PausedCamera(IDirect3DDevice9*, IDirect3DSurface9*);
    void ReleaseTargets();
    enum class KeyResult { Native, Handled, Activate, Decrease, Increase };
    bool Enabled();
    struct SaveRow { std::string name, date; };
    void UpdateSaveList(uint8_t* list, std::vector<SaveRow> rows);
    bool MenuActive();
    bool MenuHover(uint8_t* stack, uint8_t* event);
    KeyResult MenuClick(uint8_t* page, POINT native);
    KeyResult SettingsKey(uint8_t* page, int key);
    int SettingsCommandKey(int key);
    bool CommandKey(int key);
    KeyResult SettingsCommand(uint8_t* page, unsigned command);
    KeyResult GraphicsKey(uint8_t* page, int key, POINT native);
    bool Presenting();
    bool WaitingForChoice();
    // The speaker our briefing shows, -1 before it shows one.
    int Speaker();
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    bool MenuTick(uint8_t* current);
    void Cancel();
    void Opened(uint8_t* loadout);
    void Accept(uint8_t* loadout);
}

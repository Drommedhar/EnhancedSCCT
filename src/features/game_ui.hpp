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
    KeyResult MenuClick(uint8_t* page, POINT native);
    KeyResult SettingsKey(uint8_t* page, int key);
    KeyResult GraphicsKey(uint8_t* page, int key, POINT native, void* menus);
    bool Presenting();
    bool WaitingForChoice();
    void Briefing(uint8_t* briefing, bool show, void* map);
    bool Ready(uint8_t* briefing);
    bool MenuTick(uint8_t* current);
    void Cancel();
    void Opened(uint8_t* loadout);
    void Accept(uint8_t* loadout);
}

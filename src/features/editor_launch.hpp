#pragma once

#include "sced_locate.hpp"

// What the editor launch (editor_launch.cpp) offers the SCCTEd link (scctedit_link.cpp). Execute, MainWindow and the
// link tick run on the editor's UI thread only.
namespace EditorHost
{
    // Runs an UnrealEd console command or a PLUGIN verb (COPYT3D, PASTET3D, MENU ID=<menu command>) the way the
    // command file does. Returns UEditorEngine::Exec's result (0 for failure).
    bool StartAt(const std::wstring& file, bool verify);
    bool Bind(const std::wstring& file, bool verify);
    bool Patrol(const std::wstring& file, bool verify);
    // PLUGIN WORLD FILE=<path>: the level's compiled BSP and zone records (scctedit/catalog.hpp World)
    bool World(const std::wstring& file);
    int Execute(const std::wstring& command);

    // The editor's main frame: its largest visible top-level window that is not a dialog. Null before it exists.
    HWND MainWindow();

    // True once the editor has run long enough to take commands.
    bool Ready();

    // GEditor (the UEditorEngine), or null.
    void* EditorEngine();

    // A function or global of the loaded SCCTEd.dll, whichever build it is (sced_locate.hpp), or null when this build's
    // address was not found (logged once).
    void* ScctEd(uint32_t ScctEdLocate::Addresses::* which);

    // The link's worker posts this to the main frame; the dispatch hook calls the tick for it on the UI thread.
    constexpr UINT LinkMessage = WM_APP + 0x3A2;
    void SetLinkTick(void (*tick)());
}

// Starts the live link with the engine editor on channel -eelink=<channel> (scctedit_link.cpp).
void StartEditorLink(const std::wstring& channel);

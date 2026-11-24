#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "save_snapshot.hpp"
#include "session_attributes.hpp"
#include <d3d9.h>
#include <optional>
#include <random>

// Co-op saves that are persistent after disconnecting from the session.
//
// The host's pause screen now has a Save Game option which opens P_CoopSaveGame, each game saves into its profile's Coop\Save, with a
// sidecar naming the map, difficulty, mode, role, teammate and id.
//
// Create Game now has a Progress option like the Xbox version which opens P_CoopLoadGame. Load hosts the save and the session carries its id.
// Each game attaches its own file to the launch, so the level starts from the save.
//
// Both pages are second instances of the stock Load Game / Save Game handlers.

constexpr bool bCoopSaves = true;

namespace
{
    constexpr size_t LoadSize = 0x74;                 // as the game allocates a Load Game handler
    constexpr size_t SaveSize = 0x80;                 // and a Save Game handler

    constexpr size_t HandlerSlots    = 19;
    constexpr size_t LoadSlots       = 20;
    constexpr size_t ListenerSlots   = 3;
    constexpr size_t EventsSlots     = 6;
    constexpr size_t Events_Shown    = 1;             // the page came up
    constexpr size_t Slot_OnEvent    = 3;
    constexpr size_t Slot_Initialize = 13;
    constexpr size_t Slot_Uninit     = 14;
    constexpr size_t Slot_Show       = 15;
    constexpr size_t Slot_Localize   = 18;
    constexpr size_t Slot_Info       = 19;            // fills the info panel from the selected save
    constexpr size_t Menus_GetPackage = 13;

    constexpr ptrdiff_t Handler_Events      = 0x08;   // page notifications
    constexpr ptrdiff_t Handler_Listener    = 0x10;   // message box replies
    constexpr ptrdiff_t Handler_Menus       = 0x14;
    constexpr ptrdiff_t Handler_Package     = 0x34;
    constexpr ptrdiff_t Handler_Page        = 0x38;
    constexpr ptrdiff_t Handler_Initialized = 0x3C;   // bool
    constexpr ptrdiff_t Load_List           = 0x40;
    constexpr ptrdiff_t Load_Info           = 0x58;   // the info panel area
    constexpr ptrdiff_t Load_PageId         = 0x5C;   // the page Bind looks for
    constexpr ptrdiff_t Save_Pending        = 0x74;   // FString: name awaiting an overwrite confirm
    constexpr ptrdiff_t List_Selected       = 0xA8;   // int16
    constexpr ptrdiff_t Child_Element       = 0x08;
    constexpr ptrdiff_t Menus_Handled       = 0x14;   // bool
    constexpr ptrdiff_t Menus_Profile       = 0x12C;
    constexpr ptrdiff_t Menus_ProfileName   = 0x130;  // FString; save paths are built from it
    constexpr ptrdiff_t Profile_Saves       = 0xAC;   // TArray<Record>
    constexpr size_t    ProfileSize         = 0xB8;
    constexpr ptrdiff_t Event_Id            = 0x04;
    constexpr ptrdiff_t Area_Id             = 0x14;
    constexpr ptrdiff_t Show_Refresh        = 0x0C;   // Show's call to the list refresh
    constexpr ptrdiff_t SaveFolder_Entry    = -0x72;  // pattern -> function start
    constexpr int       Reply_Delete        = 0x50;
    constexpr int       Reply_Overwrite     = 0x54;

    constexpr ptrdiff_t Menus_Client        = 0x04;
    constexpr ptrdiff_t Viewport_Players    = 0x64;   // -> { entries, count }, local player first
    constexpr ptrdiff_t Player_Controller   = 0x04;
    constexpr ptrdiff_t Controller_Info     = 0x920;
    constexpr ptrdiff_t Info_Name           = 0x2B4;  // FString
    constexpr ptrdiff_t Engine_Level        = 0x17C;
    constexpr ptrdiff_t Level_Game          = 0x28;   // -> -> game info
    constexpr ptrdiff_t Game_Difficulty     = 0x454;  // byte
    constexpr ptrdiff_t Game_Mode           = 0x455;  // byte
    constexpr ptrdiff_t Registry_Maps       = 0x70;
    constexpr ptrdiff_t Registry_MapCount   = 0x74;
    constexpr ptrdiff_t Registry_Current    = 0x94;   // index of the running map
    constexpr ptrdiff_t Map_Name            = 0x04;   // FString
    constexpr ptrdiff_t Map_Identity        = 0x34;
    constexpr ptrdiff_t Sys_CachePath       = 0x40;   // FString: where the stock co-op save goes
    constexpr ptrdiff_t QuickSave_Format    = 0x60;   // the save's read of the "CoopQuickSave%s" pointer
    constexpr ptrdiff_t SaveCtor_VTable     = 0x1C;
    constexpr ptrdiff_t CreateGame_Options  = 0x12;   // call that fills the game info
    constexpr ptrdiff_t LoadGate_Parsed     = 0x14;   // after Parse of COOPFRIENDLY=

    constexpr ptrdiff_t Pause_List          = -0x18;  // from the pause handler's Localize this
    constexpr ptrdiff_t PauseObject_List    = 0x2C;   // same list, from the pause object
    constexpr ptrdiff_t PauseRows_QuickLoad = 0x0B;   // after the QUICK LOAD row is added
    constexpr ptrdiff_t Lobby_List          = 0x24;   // LAN lobby: Lst_Players' element
    constexpr ptrdiff_t LobbyHandler_Base   = -0x54;  // -> { .., offset of the handler's base }
    constexpr ptrdiff_t LobbyBase_Page      = -0x1C;
    constexpr ptrdiff_t Lobby_Modify        = 0x44;   // B_Manage
    constexpr ptrdiff_t Lan_List            = 0x48;   // Games List: Lst_Server's element
    constexpr ptrdiff_t Item_Session        = 0x1C;   // -> the listed session's game info
    constexpr ptrdiff_t Pause_Menus         = 0x24;
    constexpr ptrdiff_t PauseLocalize_Menus = -0x20;
    constexpr ptrdiff_t Menus_CoopSaved     = 0xFEC;  // bool: enables QUICK LOAD
    constexpr ptrdiff_t RenDev_Direct3D     = 0x4D3C;
    constexpr ptrdiff_t RenDev_OtherView    = 0x4C7C;   // surface the other player's view is drawn into
    constexpr ptrdiff_t RenDev_BackBuffer   = 0x4B84;
    constexpr ptrdiff_t RenDev_Depth        = 0x4B90;
    constexpr ptrdiff_t Viewport_RenDev     = 0x60;
    constexpr ptrdiff_t DrawEnd_Hook        = 0x09;
    constexpr ptrdiff_t List_ItemsBegin     = 0x6C;
    constexpr ptrdiff_t List_ItemsEnd       = 0x70;
    constexpr size_t    List_ItemSize       = 0x3C;
    constexpr size_t    HostRows            = 6;      // restart, quick save, quick load, SAVE GAME, settings, quit
    constexpr int       Row_SaveGame        = 3;

    constexpr ptrdiff_t Info_Mission        = 0x45C;  // session game info
    constexpr ptrdiff_t Info_Difficulty     = 0x460;
    constexpr ptrdiff_t Info_Mode           = 0x468;
    constexpr ptrdiff_t Info_Saved          = 0x478;
    constexpr ptrdiff_t Info_SavedId        = 0x47C;  // 20 bytes
    constexpr ptrdiff_t Viewport_TravelMap  = 0x15C;  // FString: the map a pending TRAVEL goes to
    constexpr ptrdiff_t Viewport_TravelSave = 0x168;  // FString: the save it loads there

    constexpr const wchar_t* SessionKey = L"ESCCT_CoopSaveId";
    constexpr int      Message_Save   = 4;
    constexpr uint32_t Kind_NameFirst = 0x304E4345;   // "ECN0", the stock message's first dword is 0
    constexpr uint32_t Kind_NameNext  = 0x314E4345;
    constexpr uint32_t Kind_Id        = 0x44494345;
    constexpr size_t   MaxName        = 64;

    // Co-op message 4's payload, which the stock receiver ignores
    struct SaveMessage
    {
        uint32_t kind;
        union
        {
            wchar_t text[10];
            uint8_t id[20];
        };
    };
    static_assert(sizeof(SaveMessage) == 24);

    constexpr uint32_t Crc32(std::string_view text)
    {
        uint32_t crc = 0xFFFFFFFF;
        for (char c : text)
        {
            crc ^= static_cast<uint8_t>(c);
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
        }
        return ~crc;
    }

    constexpr uint32_t P_CoopLoadGame  = Crc32("P_CoopLoadGame");
    constexpr uint32_t P_CoopSaveGame  = Crc32("P_CoopSaveGame");
    constexpr uint32_t A_SaveInfo_coop = Crc32("A_SaveInfo_coop");
    constexpr uint32_t B_Progress      = Crc32("B_Progress");
    constexpr uint32_t B_Load          = Crc32("B_Load");
    constexpr uint32_t Lst_Saves       = Crc32("Lst_Saves");
    constexpr uint32_t L_Map           = Crc32("L_Map");
    constexpr uint32_t L_Difficulty    = Crc32("L_Difficulty");
    constexpr uint32_t L_Mode          = Crc32("L_Mode");
    constexpr uint32_t L_Teammate      = Crc32("L_Teammate");
    constexpr uint32_t L_SessionMap    = Crc32("L_SessionMap");
    constexpr uint32_t L_ModeValue     = Crc32("L_ModeValue");
    constexpr uint32_t L_TeammateValue = Crc32("L_TeammateValue");

    constexpr const char*    SaveLoadPackage = "Save_Load_PC";
    constexpr const wchar_t* MenusPackage    = L"Localization\\PreGameMenus";
    constexpr const wchar_t* CoopFolder      = L"\\Coop";
    constexpr const wchar_t* Sidecar         = L".coop";
    constexpr const wchar_t* SidecarSection  = L"CoopSave";

    struct GameFString
    {
        wchar_t* data;
        int32_t  count;
        int32_t  max;
    };

    // A profile's save record
    struct Record
    {
        GameFString name;
        uint8_t     map;          // identity, low byte
        uint8_t     difficulty;
        uint16_t    mapHigh;
    };
    static_assert(sizeof(Record) == 0x10);

    struct CoopSave
    {
        std::wstring name;
        int          map = 0;     // identity
        int          difficulty = 0;
        int          mode = 0;
        bool         host = false;
        std::wstring teammate;
        std::wstring id;
        std::wstring mapName;
        FILETIME     time{};
    };

    using Malloc_t       = void*(__thiscall*)(void* malloc, uint32_t size, const wchar_t* tag);
    using Ctor_t         = void*(__thiscall*)(void* self, void* menus);
    using OnEvent_t      = bool(__thiscall*)(void* self, void* event);
    using Initialize_t   = bool(__thiscall*)(void* self, void* package);
    using Action_t       = bool(__thiscall*)(void* self);
    using Show_t         = void(__thiscall*)(void* self, bool show);
    using GetPackage_t   = void*(__thiscall*)(void* menus, const char* name);
    using FindArea_t     = void*(__thiscall*)(void* package, uint32_t id);
    using SetLocalized_t = bool(__cdecl*)(void* page, uint32_t id, const wchar_t* section, const wchar_t* key,
                                          const wchar_t* package, bool caps);
    using FindChild_t    = uint8_t*(__thiscall*)(void* area, uint32_t id);
    using SetText_t      = void(__thiscall*)(void* label, const wchar_t* text);
    using FindMap_t      = void*(__thiscall*)(void* registry, int identity);
    using Viewport_t     = uint8_t*(__thiscall*)(void* client);
    using Send_t         = void(__cdecl*)(int message, const void* payload);
    using Shown_t        = bool(__thiscall*)(void* events, void* area);
    using AddRow_t       = void*(__thiscall*)(void* list, const wchar_t* text, int unknown);
    using SetColumn_t    = void(__thiscall*)(void* list, void* row, int column, const wchar_t* text);
    using SetEnabled_t   = void(__thiscall*)(void* button, bool enabled);
    using PauseSave_t    = void(__fastcall*)(uint8_t* pause);
    using CreateGame_t   = bool(__fastcall*)(uint8_t* create);
    using SaveFolder_t   = GameFString*(__cdecl*)(GameFString* folder, const GameFString* profileName);
    using ShowMessage_t  = bool(__thiscall*)(void* menus, int id, GameFString* title, GameFString* text, int buttons,
                                             int unknown1, int unknown2, GameFString* unknown3, GameFString* unknown4,
                                             int unknown5, int unknown6, int unknown7);
    using FStringCtor_t  = void*(__thiscall*)(GameFString* self, const wchar_t* text);
    using FStringDtor_t  = void(__thiscall*)(GameFString* self);
    using Localize_t     = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                    const wchar_t* language, int unknown, int optional);

    uintptr_t g_createOriginal[HandlerSlots]{};
    uintptr_t g_loadVTable[LoadSlots]{};
    uintptr_t g_saveVTable[LoadSlots]{};
    uintptr_t g_listenerVTable[ListenerSlots]{};
    uintptr_t g_eventsVTable[EventsSlots]{};
    Shown_t   g_saveShown = nullptr;
    const uintptr_t* g_loadBase = nullptr;
    const uintptr_t* g_saveBase = nullptr;

    void*    g_menus = nullptr;
    uint8_t* g_load = nullptr;            // our P_CoopLoadGame handler
    uint8_t* g_save = nullptr;            // our P_CoopSaveGame handler
    uint8_t* g_pause = nullptr;           // the pause handler whose SAVE GAME opened it
    uint8_t* g_gameMenus = nullptr;       // the menus object that last took a co-op message

    Ctor_t         g_loadCtor = nullptr;
    Ctor_t         g_saveCtor = nullptr;
    Viewport_t     g_viewport = nullptr;
    Send_t         g_send = nullptr;
    void**         g_sys = nullptr;
    const wchar_t** g_quickSaveFormat = nullptr;

    AddRow_t       g_addRow = nullptr;
    SetColumn_t    g_setColumn = nullptr;
    SetEnabled_t   g_setEnabled = nullptr;
    PauseSave_t    g_pauseSave = nullptr;   // stock QUICK SAVE

    CreateGame_t   g_createGame = nullptr;
    uint8_t*       g_create = nullptr;      // Create Game handler

    std::optional<CoopSave> g_hostSave;     // save the next Create Game hosts
    std::wstring   g_sessionId;             // host: id published with the session
    std::wstring   g_sessionTeammate;
    bool           g_modifyDisabled = false;

    SafetyHookInline g_lobbyPlayers{};
    SafetyHookInline g_lobbyLocalize{};
    SafetyHookInline g_joinSelected{};
    std::wstring   g_joinedId;              // client: last id a session named
    std::wstring   g_resume;                // this machine's file for the launch
    std::wstring   g_resumeMap;
    bool           g_launchedSave = false;  // the running mission started from a save

    SafetyHookMid    g_travelStart{};
    SafetyHookMid    g_loadGate{};
    SafetyHookMid    g_drawEnd{};
    bool             g_loadUngated = false;   // let the launch's LOADGAME through once

    SafetyHookInline g_createOptions{};
    SafetyHookInline g_pauseLocalize{};
    SafetyHookMid    g_pauseRows{};
    SafetyHookInline g_pauseButton{};
    SafetyHookInline g_saveCreate{};
    SafetyHookInline g_message{};
    SafetyHookInline g_quickSave{};

    // Name and id for the next co-op save
    struct
    {
        std::wstring name;
        uint8_t      id[20]{};
        bool         ready = false;
    } g_incoming;
    bool g_sentSave = false;              // this machine is the host of that save
    FindArea_t     g_findArea = nullptr;
    SetLocalized_t g_setLocalized = nullptr;
    FindChild_t    g_findChild = nullptr;
    SetText_t      g_setText = nullptr;
    Action_t       g_refresh = nullptr;
    SaveFolder_t   g_saveFolder = nullptr;
    FindMap_t      g_findMap = nullptr;
    void*          g_mapRegistry = nullptr;
    ShowMessage_t  g_showMessage = nullptr;
    FStringCtor_t  g_fstringCtor = nullptr;
    FStringDtor_t  g_fstringDtor = nullptr;
    Localize_t     g_localize = nullptr;
    const wchar_t* const* g_saveExtension = nullptr;

    // Co-op profile: the stock list code uses this instead of the solo mode's profile saves
    std::vector<CoopSave> g_saves;
    std::vector<Record>   g_records;
    uint8_t               g_profile[ProfileSize]{};
    std::wstring          g_profileName;
    std::wstring          g_folder;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template <typename Fn>
    Fn Slot(const uintptr_t* vtable, size_t slot)
    {
        return reinterpret_cast<Fn>(vtable[slot]);
    }

    void* SaveLoadPackageOf(void* menus)
    {
        auto vtable = *reinterpret_cast<uintptr_t**>(menus);
        return Slot<GetPackage_t>(vtable, Menus_GetPackage)(menus, SaveLoadPackage);
    }

    std::wstring Text(const wchar_t* section, const wchar_t* key)
    {
        const wchar_t* text = g_localize(section, key, MenusPackage, nullptr, 0, 1);
        return text ? text : L"";
    }

    std::string Narrow(const std::wstring& text)
    {
        std::string result(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
        return result;
    }

    GameFString View(const std::wstring& text)
    {
        const auto count = static_cast<int32_t>(text.size() + 1);
        return text.empty() ? GameFString{} : GameFString{ const_cast<wchar_t*>(text.c_str()), count, count };
    }

    void ShowMessage(void* menus, const std::wstring& text)
    {
        auto ctor = g_fstringCtor;
        auto dtor = g_fstringDtor;
        GameFString title{}, body{}, extra1{}, extra2{};
        ctor(&title, Text(L"LOADSAVE", L"LoadGame").c_str());
        ctor(&body, text.c_str());
        ctor(&extra1, L"");
        ctor(&extra2, L"");
        g_showMessage(menus, 0, &title, &body, 2, 1, 0, &extra1, &extra2, 0, 0, 0);   // no reply id, one OK button
        for (auto* s : { &extra2, &extra1, &body, &title })
            dtor(s);
    }

    // --- The co-op profile

    std::wstring SavePath(const std::wstring& name, const wchar_t* extension)
    {
        return g_folder + L"\\" + name + extension;
    }

    void SetProfile(const GameFString& profileName)
    {
        g_folder.clear();
        g_profileName = profileName.count > 1 ? std::wstring(profileName.data) + CoopFolder : std::wstring();
        if (!g_profileName.empty())
        {
            const GameFString name = View(g_profileName);
            GameFString folder{};
            g_saveFolder(&folder, &name);
            if (folder.count > 1)
                g_folder = folder.data;
            g_fstringDtor(&folder);
        }
    }

    void ReadSaves(uint8_t* menus)
    {
        g_saves.clear();
        g_records.clear();
        SetProfile(Field<GameFString>(menus, Menus_ProfileName));

        const size_t suffix = wcslen(Sidecar);
        WIN32_FIND_DATAW found{};
        const HANDLE find = g_folder.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW(SavePath(L"*", Sidecar).c_str(), &found);
        for (bool more = find != INVALID_HANDLE_VALUE; more; more = FindNextFileW(find, &found))
        {
            CoopSave save;
            save.name = found.cFileName;
            if (save.name.size() <= suffix || _wcsicmp(save.name.c_str() + save.name.size() - suffix, Sidecar) != 0)
                continue;
            save.name.resize(save.name.size() - suffix);
            if (GetFileAttributesW(SavePath(save.name, *g_saveExtension).c_str()) == INVALID_FILE_ATTRIBUTES)
                continue;

            const std::wstring sidecar = SavePath(save.name, Sidecar);
            wchar_t text[64]{};
            save.map = GetPrivateProfileIntW(SidecarSection, L"Identity", 0, sidecar.c_str());
            save.difficulty = GetPrivateProfileIntW(SidecarSection, L"Difficulty", 0, sidecar.c_str());
            save.mode = GetPrivateProfileIntW(SidecarSection, L"Mode", 0, sidecar.c_str());
            GetPrivateProfileStringW(SidecarSection, L"Role", L"", text, _countof(text), sidecar.c_str());
            save.host = _wcsicmp(text, L"Host") == 0;
            GetPrivateProfileStringW(SidecarSection, L"Teammate", L"", text, _countof(text), sidecar.c_str());
            save.teammate = text;
            GetPrivateProfileStringW(SidecarSection, L"Id", L"", text, _countof(text), sidecar.c_str());
            save.id = text;
            GetPrivateProfileStringW(SidecarSection, L"Map", L"", text, _countof(text), sidecar.c_str());
            save.mapName = text;
            save.time = found.ftLastWriteTime;

            // The info panel reads the map without a null check
            if (!g_findMap(g_mapRegistry, save.map) || save.difficulty < 1 || save.difficulty > 3)
            {
                spdlog::warn("CoopSaves: {} names map identity {} and difficulty {}, not listed", Narrow(save.name), save.map, save.difficulty);
                continue;
            }
            g_saves.push_back(std::move(save));
        }
        if (find != INVALID_HANDLE_VALUE)
            FindClose(find);

        std::sort(g_saves.begin(), g_saves.end(), [](const CoopSave& a, const CoopSave& b) { return CompareFileTime(&a.time, &b.time) > 0; });
        for (const auto& save : g_saves)
            g_records.push_back({ View(save.name), static_cast<uint8_t>(save.map), static_cast<uint8_t>(save.difficulty), static_cast<uint16_t>(save.map >> 8) });

        const auto count = static_cast<int32_t>(g_records.size());
        Field<Record*>(g_profile, Profile_Saves) = g_records.data();
        Field<int32_t>(g_profile, Profile_Saves + 4) = count;
        Field<int32_t>(g_profile, Profile_Saves + 8) = count;
    }

    // While one lives, the menus object's profile is the co-op one
    struct CoopProfile
    {
        uint8_t*    menus;
        void*       profile;
        GameFString name;

        explicit CoopProfile(uint8_t* handler)
            : menus(Field<uint8_t*>(handler, Handler_Menus)), profile(Field<void*>(menus, Menus_Profile)),
              name(Field<GameFString>(menus, Menus_ProfileName))
        {
            Field<void*>(menus, Menus_Profile) = g_profile;
            Field<GameFString>(menus, Menus_ProfileName) = View(g_profileName);
        }

        ~CoopProfile()
        {
            Field<void*>(menus, Menus_Profile) = profile;
            Field<GameFString>(menus, Menus_ProfileName) = name;
        }
    };

    const CoopSave* Selected(uint8_t* self)
    {
        auto list = Field<uint8_t*>(self, Load_List);
        const int index = list ? Field<int16_t>(list, List_Selected) : -1;
        return index >= 0 && index < static_cast<int>(g_saves.size()) ? &g_saves[index] : nullptr;
    }

    void SetLabel(void* area, uint32_t id, const wchar_t* text)
    {
        auto child = g_findChild(area, id);
        if (auto label = child ? Field<void*>(child, Child_Element) : nullptr)
            g_setText(label, text);
    }

    // --- Saving: the name and id travel ahead of the stock save message

    std::wstring PlayerName(uint8_t* menus, int index)
    {
        auto client = menus ? Field<uint8_t*>(menus, Menus_Client) : nullptr;
        auto viewport = client ? g_viewport(client) : nullptr;
        auto players = viewport ? Field<uint8_t*>(viewport, Viewport_Players) : nullptr;
        if (!players || index >= Field<int32_t>(players, 4))
            return {};

        auto controller = Field<uint8_t*>(Field<uint8_t**>(players, 0)[index], Player_Controller);
        auto info = controller ? Field<uint8_t*>(controller, Controller_Info) : nullptr;
        if (!info || Field<GameFString>(info, Info_Name).count <= 1)
            return {};
        return Field<GameFString>(info, Info_Name).data;
    }

    std::wstring HexId(const uint8_t* id)
    {
        std::wstring text;
        for (int i = 0; i < 20; ++i)
        {
            wchar_t hex[3];
            swprintf_s(hex, L"%02X", id[i]);
            text += hex;
        }
        return text;
    }

    void WriteSidecar(uint8_t* engine, bool host)
    {
        auto registry = static_cast<uint8_t*>(g_mapRegistry);
        const int32_t current = Field<int32_t>(registry, Registry_Current);
        auto map = current >= 0 && current < Field<int32_t>(registry, Registry_MapCount) ? Field<uint8_t**>(registry, Registry_Maps)[current] : nullptr;
        auto game = *Field<uint8_t**>(Field<uint8_t*>(engine, Engine_Level), Level_Game);

        const std::wstring sidecar = SavePath(g_incoming.name, Sidecar);
        std::ofstream(sidecar, std::ios::binary) << "\xFF\xFE";   // UTF-16, so the profile API keeps any name
        auto set = [&](const wchar_t* key, const std::wstring& value) { WritePrivateProfileStringW(SidecarSection, key, value.c_str(), sidecar.c_str()); };
        set(L"Map", map && Field<GameFString>(map, Map_Name).count > 1 ? Field<GameFString>(map, Map_Name).data : L"");
        set(L"Identity", std::to_wstring(map ? Field<int32_t>(map, Map_Identity) : 0));
        set(L"Difficulty", std::to_wstring(Field<uint8_t>(game, Game_Difficulty)));
        set(L"Mode", std::to_wstring(Field<uint8_t>(game, Game_Mode)));
        set(L"Role", host ? L"Host" : L"Client");
        set(L"Teammate", PlayerName(g_gameMenus, 1));
        set(L"Id", HexId(g_incoming.id));
    }

    void SendSave(const GameFString& name)
    {
        g_incoming = {};
        g_incoming.name = name.count > 1 ? name.data : L"";
        std::random_device random;
        for (auto& byte : g_incoming.id)
            byte = static_cast<uint8_t>(random());
        g_incoming.ready = true;
        g_sentSave = true;

        Slot<Show_t>(g_saveVTable, Slot_Show)(g_save, false);

        SaveMessage message{};
        for (size_t at = 0; at < g_incoming.name.size(); at += _countof(message.text))
        {
            message = { at ? Kind_NameNext : Kind_NameFirst };
            g_incoming.name.copy(message.text, _countof(message.text), at);
            g_send(Message_Save, &message);
        }
        message = { Kind_Id };
        std::copy_n(g_incoming.id, sizeof(message.id), message.id);
        g_send(Message_Save, &message);

        g_pauseSave(g_pause);
    }

    // Rebinds the handler to its page
    bool Rebind(uint8_t* handler)
    {
        auto vtable = *reinterpret_cast<uintptr_t**>(handler);
        auto package = SaveLoadPackageOf(Field<void*>(handler, Handler_Menus));
        Field<bool>(handler, Handler_Initialized) = false;
        if (!package || !Slot<Initialize_t>(vtable, Slot_Initialize)(handler, package))
            return false;

        Slot<Action_t>(vtable, Slot_Localize)(handler);
        return true;
    }

    void SetString(GameFString& string, const std::wstring& text)
    {
        GameFString fresh{};
        g_fstringCtor(&fresh, text.c_str());
        std::swap(string, fresh);
        g_fstringDtor(&fresh);
    }

    size_t Rows(uint8_t* list)
    {
        return (Field<uint8_t*>(list, List_ItemsEnd) - Field<uint8_t*>(list, List_ItemsBegin)) / List_ItemSize;
    }

    // The pause handler's Localize, in the host's rows, after QUICK LOAD (ESI = its `this`): SAVE GAME goes here,
    // above SETTINGS and QUIT TO LOBBY
    void PauseRows(SafetyHookContext& ctx)
    {
        if (auto list = Field<uint8_t*>(reinterpret_cast<uint8_t*>(ctx.esi), Pause_List))
            g_addRow(list, Text(L"LOADSAVE", L"SaveGame").c_str(), 0);
    }

    void __fastcall PauseLocalize_Hook(uint8_t* self, void*)
    {
        g_pauseLocalize.fastcall(self);

        // A mission started from a save offers QUICK LOAD at once
        g_joinedId.clear();
        auto menus = Field<uint8_t*>(self, PauseLocalize_Menus);
        if (g_launchedSave && menus)
            Field<bool>(menus, Menus_CoopSaved) = true;
    }

    // UGameEngine::Tick starting a pending TRAVEL (EDI = viewport). A travel with a save name loads that save
    // instead of a fresh level.
    void TravelStart(SafetyHookContext& ctx)
    {
        g_launchedSave = false;
        if (g_resume.empty())
            return;

        auto viewport = reinterpret_cast<uint8_t*>(ctx.edi);
        const auto& map = Field<GameFString>(viewport, Viewport_TravelMap);   // "map?options"
        const size_t length = g_resumeMap.size();
        if (map.count <= 1 || _wcsnicmp(map.data, g_resumeMap.c_str(), length) != 0 || (map.data[length] && map.data[length] != L'?'))
        {
            spdlog::warn("CoopSaves: travel to {} is not the save's map {}", Narrow(map.count > 1 ? map.data : L""), Narrow(g_resumeMap));
            return;
        }

        SetString(Field<GameFString>(viewport, Viewport_TravelSave), g_resume);
        g_launchedSave = true;
        g_loadUngated = true;
        spdlog::info("CoopSaves: launching {} into {}", Narrow(g_resumeMap), Narrow(g_resume));

        // A standard session from here on, the host can modify parameters again
        g_resume.clear();
        g_sessionId.clear();
    }

    // A net session skips LOADGAME without COOPFRIENDLY=1, which the initial load of a travel's save lacks
    // (EAX = the flag was parsed)
    void LoadGate(SafetyHookContext& ctx)
    {
        if (!std::exchange(g_loadUngated, false) || ctx.eax)
            return;

        ctx.eax = 1;
        spdlog::info("CoopSaves: the level's load of its save let through");
    }

    // End of UGameEngine::Draw (ESI = viewport). The other player's view is drawn into a texture that stays bound,
    // and a present takes the bound target as the back buffer from then on. The host draws that view last, so
    // the loading screen of a first-tick load would freeze its window.
    void DrawEnd(SafetyHookContext& ctx)
    {
        auto renderDevice = Field<uint8_t*>(reinterpret_cast<uint8_t*>(ctx.esi), Viewport_RenDev);
        auto device = renderDevice ? Field<IDirect3DDevice9*>(renderDevice, RenDev_Direct3D) : nullptr;
        IDirect3DSurface9* current = nullptr;
        if (!device || FAILED(device->GetRenderTarget(0, &current)))
            return;

        if (current == Field<IDirect3DSurface9*>(renderDevice, RenDev_OtherView))
        {
            device->SetRenderTarget(0, Field<IDirect3DSurface9*>(renderDevice, RenDev_BackBuffer));
            device->SetDepthStencilSurface(Field<IDirect3DSurface9*>(renderDevice, RenDev_Depth));
        }
        current->Release();
    }

    // --- Hosting a save

    // Fills the session's game info from Create Game's options
    void __fastcall CreateOptions_Hook(uint8_t* options, void*, uint8_t* info)
    {
        g_createOptions.thiscall(options, info);

        g_sessionId.clear();
        g_resume.clear();
        auto save = std::exchange(g_hostSave, std::nullopt);
        if (!save)
            return;

        Field<int32_t>(info, Info_Mission) = save->map;
        Field<int32_t>(info, Info_Difficulty) = save->difficulty;
        Field<int32_t>(info, Info_Mode) = save->mode;
        Field<int32_t>(info, Info_Saved) = 1;
        for (size_t i = 0; i < 20 && i * 2 + 1 < save->id.size(); ++i)
            Field<uint8_t>(info, Info_SavedId + i) = static_cast<uint8_t>(wcstoul(save->id.substr(i * 2, 2).c_str(), nullptr, 16));

        g_sessionId = save->id;
        g_sessionTeammate = save->teammate;
        g_resume = SavePath(save->name, *g_saveExtension);
        g_resumeMap = save->mapName;
        spdlog::info("CoopSaves: hosting {} (identity {}, difficulty {}, mode {}, id {})", Narrow(save->name), save->map,
                     save->difficulty, save->mode, Narrow(save->id));
    }

    // The stock MISSION caption is shared with the Games List header; the lobby gets its own
    void __fastcall LobbyLocalize_Hook(uint8_t* self, void*)
    {
        g_lobbyLocalize.fastcall(self);

        auto page = Field<void*>(self + Field<int32_t>(Field<uint8_t*>(self, LobbyHandler_Base), 4), LobbyBase_Page);
        if (page)
            g_setLocalized(page, L_SessionMap, L"CoopCommon", L"LobbyMapCaption", L"Localization\\PreGame_PC", true);
    }

    // LAN lobby player list refresh. A save's lobby locks MODIFY and names the teammate.
    void __fastcall LobbyPlayers_Hook(uint8_t* lobby, void*, float seconds)
    {
        g_lobbyPlayers.thiscall(lobby, seconds);

        const bool saved = !g_sessionId.empty();
        auto modify = Field<uint8_t*>(lobby, Lobby_Modify);
        if (modify && (saved || g_modifyDisabled))
        {
            g_setEnabled(modify, !saved);
            g_modifyDisabled = saved;
        }

        auto list = Field<uint8_t*>(lobby, Lobby_List);
        if (!saved || !list || Rows(list) != 1)
            return;

        std::wstring text = Text(L"LOBBY", L"WaitingFriendTeammateMsg");
        if (auto at = text.find(L"%s"); at != std::wstring::npos)
            text.replace(at, 2, g_sessionTeammate);
        g_setColumn(list, g_addRow(list, L"", 0), 0, text.c_str());
    }

    // Games List join: a save's match only takes the player with its other half
    bool __fastcall JoinSelected_Hook(uint8_t* lan, void*, int unknown)
    {
        // Drop state from an earlier host or join
        g_sessionId.clear();
        g_joinedId.clear();
        g_resume.clear();

        auto list = Field<uint8_t*>(lan, Lan_List);
        const int row = list ? Field<int16_t>(list, List_Selected) : -1;
        auto session = row >= 0 && row < static_cast<int>(Rows(list)) ? Field<uint8_t*>(Field<uint8_t*>(list, List_ItemsBegin) + row * List_ItemSize, Item_Session) : nullptr;
        if (session && Field<int32_t>(session, Info_Saved))
        {
            const std::wstring id = HexId(&Field<uint8_t>(session, Info_SavedId));
            auto menus = Field<uint8_t*>(lan, Handler_Menus);
            ReadSaves(menus);
            if (std::none_of(g_saves.begin(), g_saves.end(), [&](const CoopSave& s) { return !s.host && s.id == id; }))
            {
                spdlog::info("CoopSaves: join refused, the match continues save {} and this profile does not have it as client", Narrow(id));
                ShowMessage(menus, Text(L"MATCHLIST", L"JoinWrongTeammateMsg"));
                return false;
            }
        }
        return g_joinSelected.thiscall<bool>(lan, unknown);
    }

    std::wstring ProvideSaveId()
    {
        return g_sessionId;
    }

    // Session attribute: the save id. Ignored once a mission has destroyed the front end's menus object.
    void ReceiveSaveId(const wchar_t* value)
    {
        const std::wstring id = value ? value : L"";
        auto vtable = reinterpret_cast<const uintptr_t*>(scct::VTableOf(g_menus));
        if (id == g_sessionId || id == g_joinedId || !vtable || !scct::IsExeCode(vtable[Menus_GetPackage]))
            return;

        g_joinedId = id;
        g_resume.clear();
        if (id.empty())
            return;

        ReadSaves(static_cast<uint8_t*>(g_menus));
        auto save = std::find_if(g_saves.begin(), g_saves.end(), [&](const CoopSave& s) { return !s.host && s.id == id; });
        if (save == g_saves.end())
            return;

        g_resume = SavePath(save->name, *g_saveExtension);
        g_resumeMap = save->mapName;
        spdlog::info("CoopSaves: this match continues {}", Narrow(save->name));
    }

    uint8_t* CreatePage(void* menus, size_t size, Ctor_t ctor, uintptr_t* vtable, uint32_t page);

    void __fastcall PauseButton_Hook(uint8_t* pause, void*, int row)
    {
        // Rows after ours keep their stock indices
        auto list = Field<uint8_t*>(pause, PauseObject_List);
        if (!list || Rows(list) != HostRows || row != Row_SaveGame)
        {
            g_pauseButton.thiscall(pause, list && Rows(list) == HostRows && row > Row_SaveGame ? row - 1 : row);
            return;
        }

        // Each mission has its own menus object
        auto menus = Field<void*>(pause, Pause_Menus);
        if (!g_save || Field<void*>(g_save, Handler_Menus) != menus)
            g_save = CreatePage(menus, SaveSize, g_saveCtor, g_saveVTable, P_CoopSaveGame);

        if (!g_save || !Rebind(g_save))
        {
            spdlog::error("CoopSaves: P_CoopSaveGame did not bind in this mission");
            return;
        }
        g_pause = pause;
        Slot<Show_t>(g_saveVTable, Slot_Show)(g_save, true);
    }

    // The Save Game handler's single-player save, on our instance it starts the co-op save
    void __fastcall SaveCreate_Hook(uint8_t* self, void*, const GameFString* name)
    {
        if (self == g_save)
            SendSave(*name);
        else
            g_saveCreate.thiscall(self, name);
    }

    void __fastcall Message_Hook(uint8_t* menus, void*, int message, const SaveMessage* payload)
    {
        g_gameMenus = menus;
        if (message == Message_Save && payload)
        {
            switch (payload->kind)
            {
            case Kind_NameFirst:
                g_incoming = {};
                [[fallthrough]];
            case Kind_NameNext:
                for (wchar_t c : payload->text)
                {
                    if (!c || g_incoming.name.size() >= MaxName)
                        break;
                    g_incoming.name += c;
                }
                return;
            case Kind_Id:
                std::copy_n(payload->id, sizeof(payload->id), g_incoming.id);
                g_incoming.ready = true;
                return;
            }
        }
        g_message.thiscall(menus, message, payload);
    }

    // Stock co-op save (CoopQuickSave<role> in the cache folder), redirected for a named save
    int __fastcall QuickSave_Hook(uint8_t* self, void*, GameFString profileName, void* profile)
    {
        if (!std::exchange(g_incoming.ready, false) || g_incoming.name.empty())
            return g_quickSave.thiscall<int>(self, profileName, profile);

        const bool host = std::exchange(g_sentSave, false);
        SetProfile(profileName);
        std::error_code error;
        std::filesystem::create_directories(g_folder, error);

        const std::wstring folder = g_folder + L"\\";  // stock appends the name directly
        std::wstring format;                          // the name, used as a format string
        for (wchar_t c : g_incoming.name)
            format += c == L'%' ? L"%%" : std::wstring(1, c);

        auto& cache = Field<GameFString>(static_cast<uint8_t*>(*g_sys), Sys_CachePath);
        const GameFString stockCache = cache;
        const wchar_t* stockFormat = *g_quickSaveFormat;
        cache = View(folder);
        *g_quickSaveFormat = format.c_str();
        const int saved = g_quickSave.thiscall<int>(self, profileName, profile);
        cache = stockCache;
        *g_quickSaveFormat = stockFormat;

        if (saved)
        {
            WriteSidecar(Field<uint8_t*>(self, 0), host);
            SaveSnapshot_Write(SavePath(g_incoming.name, *g_saveExtension));
        }
        spdlog::info("CoopSaves: {} {} as {}", saved ? "saving" : "FAILED to save", Narrow(SavePath(g_incoming.name, *g_saveExtension)), host ? "host" : "client");
        g_incoming = {};
        return saved;
    }

    // --- The co-op pages: the solo mode's Load Game and Save Game handlers with their own pages

    const uintptr_t* Base(uint8_t* self)
    {
        return self == g_save ? g_saveBase : g_loadBase;
    }

    void __fastcall LoadLocalize(uint8_t* self, void*)
    {
        Slot<Action_t>(Base(self), Slot_Localize)(self);

        auto package = Field<void*>(self, Handler_Package);
        auto info = package ? g_findArea(package, A_SaveInfo_coop) : nullptr;
        if (!info)
            return;

        auto set = g_setLocalized;
        set(info, L_Map, L"LOADSAVE", L"MissionInfo", MenusPackage, true);
        set(info, L_Difficulty, L"LOADSAVE", L"DifficultyInfo", MenusPackage, true);
        set(info, L_Mode, L"LOADSAVE", L"SaveModeInfo", MenusPackage, true);
        set(info, L_Teammate, L"LOADSAVE", L"TeammateInfo", MenusPackage, true);
    }

    std::wstring ModeText(int mode)
    {
        return mode >= 1 && mode <= 3 ? Text(L"OPTIONSVALUE", (L"Mode[" + std::to_wstring(mode) + L"]").c_str()) : std::wstring();
    }

    void __fastcall LoadShow(uint8_t* self, void*, bool show)
    {
        if (show)
            ReadSaves(Field<uint8_t*>(self, Handler_Menus));

        CoopProfile coop(self);
        Slot<Show_t>(Base(self), Slot_Show)(self, show);
    }

    void __fastcall LoadInfo(uint8_t* self, void*)
    {
        {
            CoopProfile coop(self);
            Slot<Action_t>(Base(self), Slot_Info)(self);
        }

        auto info = Field<void*>(self, Load_Info);
        if (!info)
            return;

        auto save = Selected(self);
        SetLabel(info, L_ModeValue, ModeText(save ? save->mode : 0).c_str());
        SetLabel(info, L_TeammateValue, save ? save->teammate.c_str() : L"");
    }

    // The Save page opens on the running game: stock fills the name box, mission, difficulty and picture
    bool __fastcall SaveShown(uint8_t* events, void*, uint8_t* area)
    {
        const bool result = g_saveShown(events, area);

        auto self = events - Handler_Events;
        auto page = Field<uint8_t*>(self, Handler_Page);
        auto info = Field<void*>(self, Load_Info);
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        if (!page || !info || !engine || Field<uint32_t>(area, Area_Id) != Field<uint32_t>(page, Area_Id))
            return result;

        auto game = *Field<uint8_t**>(Field<uint8_t*>(engine, Engine_Level), Level_Game);
        SetLabel(info, L_ModeValue, ModeText(Field<uint8_t>(game, Game_Mode)).c_str());
        SetLabel(info, L_TeammateValue, PlayerName(Field<uint8_t*>(self, Handler_Menus), 1).c_str());
        return result;
    }

    bool __fastcall LoadOnEvent(uint8_t* self, void*, uint8_t* event)
    {
        const uint32_t id = Field<uint32_t>(event, Event_Id);
        if (id != B_Load && id != Lst_Saves)
            return Slot<OnEvent_t>(g_loadBase, Slot_OnEvent)(self, event);

        auto menus = Field<uint8_t*>(self, Handler_Menus);
        if (auto save = Selected(self))
        {
            if (!save->host)
            {
                ShowMessage(menus, Text(L"LOADSAVE", L"LoadSavedGameWrongRole"));
            }
            else
            {
                g_hostSave = *save;
                Slot<Show_t>(g_loadVTable, Slot_Show)(self, false);
                if (g_create)
                    g_createGame(g_create);
                g_hostSave.reset();
            }
        }
        Field<bool>(menus, Menus_Handled) = true;
        return true;
    }

    // The stock delete also rewrites the profile file, so a confirmed delete is done here
    void __fastcall LoadReply(uint8_t* listener, void*, int reply)
    {
        auto self = listener - Handler_Listener;
        if (self == g_save && reply == Reply_Overwrite)
        {
            SendSave(Field<GameFString>(self, Save_Pending));
            return;
        }

        auto save = reply == Reply_Delete ? Selected(self) : nullptr;
        if (!save)
            return;

        DeleteFileW(SavePath(save->name, *g_saveExtension).c_str());
        DeleteFileW(SavePath(save->name, Sidecar).c_str());
        ReadSaves(Field<uint8_t*>(self, Handler_Menus));
        {
            CoopProfile coop(self);
            g_refresh(self);
        }
        Slot<Action_t>(*reinterpret_cast<uintptr_t**>(self), Slot_Info)(self);
    }

    uint8_t* CreatePage(void* menus, size_t size, Ctor_t ctor, uintptr_t* vtable, uint32_t page)
    {
        auto malloc = scct::GMalloc;
        auto memory = (*reinterpret_cast<Malloc_t**>(malloc))[0](malloc, size, L"Menus");
        if (!memory)
            return nullptr;

        std::fill_n(static_cast<uint8_t*>(memory), size, uint8_t{ 0 });
        ctor(memory, menus);
        auto load = static_cast<uint8_t*>(memory);
        *reinterpret_cast<uintptr_t**>(load) = vtable;
        Field<uint32_t>(load, Load_PageId) = page;

        std::copy_n(Field<const uintptr_t*>(load, Handler_Listener), ListenerSlots, g_listenerVTable);
        g_listenerVTable[0] = reinterpret_cast<uintptr_t>(&LoadReply);
        Field<const uintptr_t*>(load, Handler_Listener) = g_listenerVTable;

        if (vtable == g_saveVTable)
        {
            std::copy_n(Field<const uintptr_t*>(load, Handler_Events), EventsSlots, g_eventsVTable);
            g_saveShown = reinterpret_cast<Shown_t>(g_eventsVTable[Events_Shown]);
            g_eventsVTable[Events_Shown] = reinterpret_cast<uintptr_t>(&SaveShown);
            Field<const uintptr_t*>(load, Handler_Events) = g_eventsVTable;
        }
        return load;
    }

    bool LoadReady()
    {
        return g_load && Field<bool>(g_load, Handler_Initialized);
    }

    // --- Create Game (P_MenuRoomCreateLan) handler slots

    bool __fastcall CreateInitialize(uint8_t* self, void*, void* package)
    {
        const bool ok = Slot<Initialize_t>(g_createOriginal, Slot_Initialize)(self, package);
        auto menus = Field<void*>(self, Handler_Menus);
        if (!ok || !menus)
            return ok;

        auto saveLoad = SaveLoadPackageOf(menus);
        if (!saveLoad || !g_findArea(saveLoad, P_CoopLoadGame))
        {
            spdlog::error("CoopSaves: {} has no P_CoopLoadGame; PROGRESS does nothing", SaveLoadPackage);
            return ok;
        }

        if (!g_load || g_menus != menus)
        {
            g_load = CreatePage(menus, LoadSize, g_loadCtor, g_loadVTable, P_CoopLoadGame);
            g_menus = menus;
        }

        const bool bound = g_load && Rebind(g_load);
        spdlog::info("CoopSaves: P_CoopLoadGame handler {} {}", static_cast<void*>(g_load), bound ? "initialized" : "FAILED to initialize");
        return ok;
    }

    bool __fastcall CreateUninitialize(uint8_t* self, void*)
    {
        if (LoadReady())
            Slot<Action_t>(g_loadVTable, Slot_Uninit)(g_load);
        return Slot<Action_t>(g_createOriginal, Slot_Uninit)(self);
    }

    void __fastcall CreateLocalize(uint8_t* self, void*)
    {
        Slot<Action_t>(g_createOriginal, Slot_Localize)(self);

        if (auto page = Field<void*>(self, Handler_Page))
            g_setLocalized(page, B_Progress, L"LOADSAVE", L"LoadSavedGame", MenusPackage, true);
    }

    bool __fastcall CreateOnEvent(uint8_t* self, void*, uint8_t* event)
    {
        if (Field<uint32_t>(event, Event_Id) == B_Progress && LoadReady())
        {
            g_create = self;
            Slot<Show_t>(g_loadVTable, Slot_Show)(g_load, true);
            Field<bool>(Field<uint8_t*>(self, Handler_Menus), Menus_Handled) = true;
            return true;
        }

        return Slot<OnEvent_t>(g_createOriginal, Slot_OnEvent)(self, event);
    }
}

FEATURE(PreInit, CoopSaves)
{
    if (!bCoopSaves)
        return;

    struct Patch { size_t slot; void* replacement; };
    const Patch createPatches[] = {
        { Slot_OnEvent,    reinterpret_cast<void*>(&CreateOnEvent) },
        { Slot_Initialize, reinterpret_cast<void*>(&CreateInitialize) },
        { Slot_Uninit,     reinterpret_cast<void*>(&CreateUninitialize) },
        { Slot_Localize,   reinterpret_cast<void*>(&CreateLocalize) },
    };
    const size_t loadSlots[] = { Slot_OnEvent, Slot_Initialize, Slot_Uninit, Slot_Show, Slot_Localize, Slot_Info };

    // Create Game's destructor stores its vtable first
    auto createDtor   = hook::pattern("56 8B F1 8A 46 3C 84 C0 C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? C7 46 40 ? ? ? ? 74 1A E8 ? ? ? ? 8B 86 10 09 00 00 8B 48 04 8B 51 04");
    auto loadCtor     = hook::pattern("A1 ? ? ? ? 56 57 8B 7C 24 0C 50 57 8B F1 E8 ? ? ? ? C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? 8B 0D ? ? ? ? 8B 11 68 ? ? ? ? 6A 58 FF 12 85 C0 74 12 57 8B C8 E8 ? ? ? ? 89 46 70 5F 8B C6 5E C2 04 00");
    auto findArea     = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
    auto setLocalized = hook::pattern("8B 4C 24 04 83 EC 48 85 C9 0F 84 ? ? ? ? 8B 44 24 50 50 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 56 8B 70 08 85 F6 0F 84 ? ? ? ? 8B 4C 24 60 8B 54 24 5C");
    auto loadInit     = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 84 C0 74 10 8B 4E 70 8B 01 57 FF 50 34");
    auto findChild    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto setText      = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38 E8 ? ? ? ? 8B 46 34 85 C0 74 09 8B 46 08 8D 4E 08 FF 50 14 5F 5E C2 04 00");
    auto saveFolder   = hook::pattern("A1 ? ? ? ? 8B 48 38 85 C9 74 05 8B 40 34 EB 05 B8 ? ? ? ? 50 8D 4C 24 08 E8 ? ? ? ? 8B 74 24 14 8D 4C 24 04 51 8B CE E8");
    auto saveExtension = hook::pattern("8B 15 ? ? ? ? 52 8D 4C 24 08 E8 ? ? ? ? 8B 74 24 14 8D 44 24 04 50 8B CE E8");
    auto showMessage  = hook::pattern("8B 44 24 2C 8B 54 24 28 50 8B 44 24 28");
    auto fstringCtor  = hook::pattern("53 56 8B 74 24 0C 66 83 3E 00 8B D9");
    auto fstringDtor  = hook::pattern("6A FF 68 ? ? ? ? 64 A1 00 00 00 00 50 64 89 25 00 00 00 00 51 56 8B F1 89 74 24 04 33 C0");
    auto localize     = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    auto mapName      = hook::pattern("8B 44 24 08 83 EC 0C 56 57 50 B9 ? ? ? ? E8 ? ? ? ? 8B F8 85 FF 74 75 8D 4C 24 08 51 8B CF E8");
    auto saveCtor     = hook::pattern("A1 ? ? ? ? 56 8B F1 8B 4C 24 08 50 51 8B CE E8 ? ? ? ? 33 C0 89 46 70 C7 06 ? ? ? ? C7 46 08 ? ? ? ? C7 46 10 ? ? ? ? 89 46 74");
    auto saveCreate   = hook::pattern("56 8B F1 8B 06 FF 50 40 84 C0 0F 84 ? ? ? ? 8B 46 14 8B 48 04 85 C9 74 07 E8 ? ? ? ? EB 02 33 C0");
    auto pauseSave    = hook::pattern("83 EC 44 A1 ? ? ? ? 53 55 56 8B F1 89 44 24 4C 8B 46 24 8B 48 04 57 E8");
    auto pauseLocalize = hook::pattern("83 EC 24 56 6A 01 8B F1 8B 46 C0 8B 48 04 8B 54 31 F8 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 68 ? ? ? ? 52 E8");
    auto pauseRows    = hook::pattern("8B 4E E8 6A 00 50 E8 ? ? ? ? 8D 4C 24 1C E8 ? ? ? ? 8D 4C 24 04 E8 ? ? ? ? EB 18");
    auto pauseButton  = hook::pattern("81 EC 90 00 00 00 53 55 56 57 8B F1 E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 8B 84 24 A4 00 00 00 83 F8 04");
    auto travelStart  = hook::pattern("8B 87 6C 01 00 00 83 C4 0C 3B C5 74 42 8D AF 68 01 00 00 55 8D 8E E0 00 00 00");
    auto loadGate     = hook::pattern("8B 4C 24 10 8D 44 24 14 50 68 ? ? ? ? 51 E8 ? ? ? ? 83 C4 0C 85 C0 75 16 68");
    auto drawEnd      = hook::pattern("8B 4E 64 55 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 11 55 55 FF 52 14 5F 5E 5D 5B 81 C4 74 02 00 00");
    auto createGame   = hook::pattern("83 EC 30 53 56 8B F1 8B 8E 14 09 00 00 57 8D 7E 44 57 E8");
    auto setColumn    = hook::pattern("83 EC 1C 56 57 8B 7C 24 30 33 C0 57 8B F1 C7 44 24 24 07 00 00 00");
    auto setEnabled   = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
    auto lobbyLocalize = hook::pattern("A1 ? ? ? ? 56 6A 01 68 ? ? ? ? 8B F1 8B 4E AC 8B 51 04 68 ? ? ? ? 68 ? ? ? ? 50 8B 44 32 E4 50 E8");
    auto lobbyPlayers = hook::pattern("55 8B EC 83 E4 F8 81 EC F4 00 00 00 A1 ? ? ? ? 53 56 57 89 84 24 FC 00 00 00 8B D9");
    auto joinSelected = hook::pattern("56 8B F1 57 8B 7E 48 8B 47 6C 85 C0");
    auto addRow       = hook::pattern("8B 44 24 08 83 EC 3C 55 8B 6C 24 44 56 57 50 83 EC 1C 8B FC C7 47 18 07 00 00 00");
    auto message      = hook::pattern("83 EC 34 A1 ? ? ? ? 89 44 24 30 8B 44 24 38 53 56 83 C0 FD 83 F8 0A 57 8B F1 0F 87");
    auto quickSave    = hook::pattern("83 EC 24 55 8B E9 8B 4D 00 8B 01 FF 90 D8 00 00 00 85 C0 0F 85 ? ? ? ? A1 ? ? ? ? 85 C0 0F 84 ? ? ? ? 8D 4C 24 2C 51 8B CD E8");
    auto send         = hook::pattern("83 EC 28 A1 ? ? ? ? 68 ? ? ? ? 89 44 24 28 C7 44 24 08 ? ? ? ? FF 15");
    auto viewport     = hook::pattern("8B 41 2C 85 C0 75 0B 8B 41 30 8B 48 28 8B 51 2C 8B 02 C3");

    const std::pair<const char*, hook::pattern*> scans[] = {
        { "Create Game destructor", &createDtor }, { "Load Game constructor", &loadCtor }, { "find area", &findArea },
        { "set localized", &setLocalized }, { "Load Game Initialize", &loadInit }, { "find child", &findChild },
        { "set text", &setText }, { "save folder", &saveFolder }, { "save extension", &saveExtension },
        { "show message", &showMessage }, { "FString constructor", &fstringCtor }, { "FString destructor", &fstringDtor },
        { "localize", &localize }, { "map name", &mapName }, { "Save Game constructor", &saveCtor },
        { "Save Game save", &saveCreate }, { "pause menu save", &pauseSave }, { "co-op message", &message },
        { "pause menu Localize", &pauseLocalize }, { "pause menu rows", &pauseRows }, { "pause menu button", &pauseButton }, { "add list row", &addRow },
        { "create game", &createGame }, { "travel start", &travelStart }, { "set list column", &setColumn },
        { "enable button", &setEnabled },
        { "lobby players", &lobbyPlayers }, { "join selected", &joinSelected }, { "lobby Localize", &lobbyLocalize },
        { "LOADGAME co-op check", &loadGate }, { "end of Draw", &drawEnd },
        { "co-op save", &quickSave }, { "send co-op message", &send }, { "viewport", &viewport },
    };
    bool found = true;
    for (const auto& [name, scan] : scans)
    {
        if (scan->size() != 1)
        {
            spdlog::error("CoopSaves: pattern for {} matched {} times, not installed", name, scan->size());
            found = false;
        }
    }
    if (!found)
        return;

    g_findArea      = reinterpret_cast<FindArea_t>(findArea.get_first(0));
    g_setLocalized  = reinterpret_cast<SetLocalized_t>(setLocalized.get_first(0));
    g_loadCtor      = reinterpret_cast<Ctor_t>(loadCtor.get_first(0));
    g_findChild     = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_setText       = reinterpret_cast<SetText_t>(setText.get_first(0));
    g_saveFolder    = reinterpret_cast<SaveFolder_t>(saveFolder.get_first(SaveFolder_Entry));
    g_saveExtension = *saveExtension.get_first<const wchar_t* const*>(2);
    g_showMessage   = reinterpret_cast<ShowMessage_t>(showMessage.get_first(0));
    g_fstringCtor   = reinterpret_cast<FStringCtor_t>(fstringCtor.get_first(0));
    g_fstringDtor   = reinterpret_cast<FStringDtor_t>(fstringDtor.get_first(0));
    g_localize      = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_mapRegistry   = *mapName.get_first<void*>(11);
    g_findMap       = reinterpret_cast<FindMap_t>(injector::GetBranchDestination(mapName.get_first(15)).as_int());
    g_saveCtor      = reinterpret_cast<Ctor_t>(saveCtor.get_first(0));
    g_send          = reinterpret_cast<Send_t>(send.get_first(0));
    g_addRow        = reinterpret_cast<AddRow_t>(addRow.get_first(0));
    g_setColumn     = reinterpret_cast<SetColumn_t>(setColumn.get_first(0));
    g_setEnabled    = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));
    g_createGame    = reinterpret_cast<CreateGame_t>(createGame.get_first(0));
    g_pauseSave     = reinterpret_cast<PauseSave_t>(pauseSave.get_first(0));
    g_viewport      = reinterpret_cast<Viewport_t>(viewport.get_first(0));
    g_sys           = *saveFolder.get_first<void**>(1);
    g_quickSaveFormat = *quickSave.get_first<const wchar_t**>(QuickSave_Format);

    auto create = *createDtor.get_first<uintptr_t*>(10);
    auto load   = *loadCtor.get_first<const uintptr_t*>(22);
    auto save   = *saveCtor.get_first<const uintptr_t*>(SaveCtor_VTable);
    g_loadBase = load;
    g_saveBase = save;

    for (const auto& patch : createPatches)
    {
        if (!scct::IsExeCode(create[patch.slot]))
        {
            spdlog::error("CoopSaves: Create Game vtable slot {} is {:08X}, not the exe's code; not installed", patch.slot, create[patch.slot]);
            return;
        }
    }
    for (size_t slot : loadSlots)
    {
        if (!scct::IsExeCode(load[slot]))
        {
            spdlog::error("CoopSaves: Load Game vtable slot {} is {:08X}, not the exe's code; not installed", slot, load[slot]);
            return;
        }
        if (!scct::IsExeCode(save[slot]))
        {
            spdlog::error("CoopSaves: Save Game vtable slot {} is {:08X}, not the exe's code; not installed", slot, save[slot]);
            return;
        }
    }

    // Load Game's own Initialize also binds a helper whose pages belong to the stock instance
    const auto baseInitialize = injector::GetBranchDestination(loadInit.get_first(9)).as_int();
    if (!scct::IsExeCode(baseInitialize))
    {
        spdlog::error("CoopSaves: save/load Initialize is {:08X}, not the exe's code; not installed", baseInitialize);
        return;
    }

    const auto refresh = injector::GetBranchDestination(load[Slot_Show] + Show_Refresh).as_int();
    if (!scct::IsExeCode(refresh))
    {
        spdlog::error("CoopSaves: Load Game list refresh is {:08X}, not the exe's code; not installed", refresh);
        return;
    }
    g_refresh = reinterpret_cast<Action_t>(refresh);

    std::copy_n(load, LoadSlots, g_loadVTable);
    g_loadVTable[Slot_OnEvent]    = reinterpret_cast<uintptr_t>(&LoadOnEvent);
    g_loadVTable[Slot_Initialize] = baseInitialize;
    g_loadVTable[Slot_Show]       = reinterpret_cast<uintptr_t>(&LoadShow);
    g_loadVTable[Slot_Localize]   = reinterpret_cast<uintptr_t>(&LoadLocalize);
    g_loadVTable[Slot_Info]       = reinterpret_cast<uintptr_t>(&LoadInfo);

    std::copy_n(save, LoadSlots, g_saveVTable);
    g_saveVTable[Slot_Show]       = reinterpret_cast<uintptr_t>(&LoadShow);
    g_saveVTable[Slot_Localize]   = reinterpret_cast<uintptr_t>(&LoadLocalize);
    g_saveVTable[Slot_Info]       = reinterpret_cast<uintptr_t>(&LoadInfo);

    std::copy_n(create, HandlerSlots, g_createOriginal);

    DWORD previous = 0;
    if (!VirtualProtect(create, HandlerSlots * sizeof(uintptr_t), PAGE_READWRITE, &previous))
    {
        spdlog::error("CoopSaves: VirtualProtect on the Create Game vtable failed ({})", GetLastError());
        return;
    }
    for (const auto& patch : createPatches)
        create[patch.slot] = reinterpret_cast<uintptr_t>(patch.replacement);
    VirtualProtect(create, HandlerSlots * sizeof(uintptr_t), previous, &previous);

    spdlog::info("CoopSaves: Create Game PROGRESS opens P_CoopLoadGame");

    g_lobbyLocalize = safetyhook::create_inline(lobbyLocalize.get_first(0), reinterpret_cast<void*>(LobbyLocalize_Hook));
    g_lobbyPlayers  = safetyhook::create_inline(lobbyPlayers.get_first(0), reinterpret_cast<void*>(LobbyPlayers_Hook));
    g_joinSelected  = safetyhook::create_inline(joinSelected.get_first(0), reinterpret_cast<void*>(JoinSelected_Hook));
    g_createOptions = safetyhook::create_inline(reinterpret_cast<void*>(injector::GetBranchDestination(createGame.get_first(CreateGame_Options)).as_int()), reinterpret_cast<void*>(CreateOptions_Hook));
    g_travelStart   = safetyhook::create_mid(travelStart.get_first(0), TravelStart);
    g_loadGate      = safetyhook::create_mid(loadGate.get_first(LoadGate_Parsed), LoadGate);
    g_drawEnd       = safetyhook::create_mid(drawEnd.get_first(DrawEnd_Hook), DrawEnd);
    g_pauseRows     = safetyhook::create_mid(pauseRows.get_first(PauseRows_QuickLoad), PauseRows);
    g_pauseLocalize = safetyhook::create_inline(pauseLocalize.get_first(0), reinterpret_cast<void*>(PauseLocalize_Hook));
    g_pauseButton   = safetyhook::create_inline(pauseButton.get_first(0), reinterpret_cast<void*>(PauseButton_Hook));
    g_saveCreate = safetyhook::create_inline(saveCreate.get_first(0), reinterpret_cast<void*>(SaveCreate_Hook));
    g_message    = safetyhook::create_inline(message.get_first(0), reinterpret_cast<void*>(Message_Hook));
    g_quickSave  = safetyhook::create_inline(quickSave.get_first(0), reinterpret_cast<void*>(QuickSave_Hook));
    if (!g_lobbyLocalize || !g_lobbyPlayers || !g_joinSelected || !g_drawEnd || !g_loadGate || !g_travelStart || !g_createOptions || !g_pauseLocalize || !g_pauseRows || !g_pauseButton || !g_saveCreate || !g_message || !g_quickSave)
    {
        spdlog::error("CoopSaves: a save hook FAILED; the pause menu has no SAVE GAME");
        g_createOptions = {};
        g_lobbyPlayers = {};
        g_lobbyLocalize = {};
        g_joinSelected = {};
        g_travelStart = {};
        g_loadGate = {};
        g_drawEnd = {};
        g_pauseLocalize = {};
        g_pauseRows = {};
        g_pauseButton = {};
        g_saveCreate = {};
        g_message = {};
        g_quickSave = {};
        return;
    }
    SessionAttributes_Register(SessionKey, ProvideSaveId, ReceiveSaveId);
    spdlog::info("CoopSaves: the host's pause menu SAVE GAME opens P_CoopSaveGame");
}

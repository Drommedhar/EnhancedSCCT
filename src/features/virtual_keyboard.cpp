#include "stdafx.h"
#include "feature.hpp"
#include "sdl_controller.hpp"
#include "button_prompts.hpp"
#include "menu_sounds.hpp"
#include "virtual_keyboard.hpp"

#include <cmath>

// The Xbox virtual keyboard wheel uses the left stick to select letters, A to confirm, X to delete,
// and Y to switch to numbers. RT adds a space,
// while center ACCEPT confirms the name on the page under it (a profile, a save game, a co-op match name).
// The ring shows selection through its animation frame (6 + slot), so only the frame, letters,
// and name are set here.

constexpr bool bVirtualKeyboard = true;

namespace
{
    constexpr ptrdiff_t Interaction_Menus = 0x40;
    constexpr ptrdiff_t Page_Id        = 0x14;
    constexpr ptrdiff_t Child_Id       = 0x04;
    constexpr ptrdiff_t Child_Element  = 0x08;
    constexpr ptrdiff_t Instance_Area  = 0x1C;
    constexpr ptrdiff_t Area_FrameTime = 0x1C;   // time per frame
    constexpr ptrdiff_t Edit_Text      = 0x6C;   // wstring
    constexpr ptrdiff_t Edit_Limit     = 0xC4;   // uint16, characters
    constexpr size_t    Menus_GetPackage = 0x34 / sizeof(void*);   // vtable, thiscall(menus, const char* name)
    constexpr int       Ring_FirstFrame = 6;     // ACCEPT; letter n is frame 6 + n
    constexpr int       Letters        = 26;
    constexpr float     StickCentered  = 0.5f;
    constexpr ptrdiff_t Interaction_SndLetter = 0x7C;   // m_sndProfileLetter, a slot change
    constexpr ptrdiff_t Interaction_SndName   = 0x80;   // m_sndProfileName, a letter typed or ACCEPT

    constexpr int IK_RightMouse = 0x02, IK_Escape = 0x1B;
    constexpr int IK_DPadUp = 0x97, IK_DPadRight = 0x9A, IK_AnalogUp = 0xC4, IK_Joy16 = 0xD7;
    constexpr int IK_Enter = 0x0D;
    constexpr int IK_Joy1 = 0xC8, IK_Joy2 = 0xC9, IK_Joy3 = 0xCA, IK_Joy4 = 0xCB, IK_Joy8 = 0xCF,
                  IK_Joy15 = 0xD6;   // Joy15: RT
    constexpr ptrdiff_t Child_Flags = 0x18;   // bit 0 visible
    constexpr size_t Slot_PressState = 56, Slot_ReleaseState = 58;   // the interaction's key handling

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

    constexpr uint32_t P_VirtualKeyboard = Crc32("P_VirtualKeyboard");
    constexpr uint32_t P_CreateProfile   = Crc32("P_CreateProfile");
    constexpr uint32_t E_Input           = Crc32("E_Input");
    constexpr uint32_t B_Create          = Crc32("B_Create");
    constexpr uint32_t AInst_VKeyboard   = Crc32("AInst_VKeyboard");
    constexpr uint32_t A_Text            = Crc32("A_Text");
    constexpr uint32_t A_Message         = Crc32("A_Message");
    constexpr uint32_t L_Text            = Crc32("L_Text");
    constexpr uint32_t L_Title           = Crc32("L_Title");
    constexpr uint32_t B_Accept          = Crc32("B_Accept");
    constexpr uint32_t P_MenuSaveGame    = Crc32("P_MenuSaveGame");

    constexpr uint32_t P_OptionPopup     = Crc32("P_OptionPopup");
    constexpr uint32_t P_IPJoin          = Crc32("P_IPJoin");
    constexpr uint32_t L_Option          = Crc32("L_Option");

    // A page whose name box the wheel fills: what ACCEPT presses (Enter on the box itself when it is the box), the
    // title, and whether the pad only ever sees the wheel there (it opens on arrival, and B leaves the page too)
    struct Opener
    {
        uint32_t       page;
        uint32_t       box;
        uint32_t       confirm;
        const wchar_t* section;
        const wchar_t* key;
        const wchar_t* package;
        bool           padSeesWheelOnly;
    };
    constexpr Opener Openers[] =
    {
        { P_CreateProfile, E_Input,             B_Create, L"MenuCreateProfile", L"Title", L"Localization\\PreGame_PC", true },
        { P_MenuSaveGame,  Crc32("E_SaveName"), B_Create, L"MenuSaveGame", L"Title", L"Localization\\PreGame_PC", false },
        { Crc32("P_CoopSaveGame"), Crc32("E_SaveName"), B_Create, L"MenuSaveGame", L"Title", L"Localization\\PreGame_PC", false },
        // The popup Create Game's Match Name opens; its list options show the same page with the box hidden
        { P_OptionPopup,   L_Option,            L_Option, L"OPTIONSTITLE", L"SessionName", L"Localization\\PreGameMenus", true },
        { P_IPJoin,        E_Input,             Crc32("B_Join"), L"IPJoin", L"Title", L"Localization\\Enhanced", true },
    };

    // VC7.1 std::wstring, as the game's magma controls hold text
    struct GameWString
    {
        uint32_t allocator;
        union { wchar_t buffer[8]; const wchar_t* pointer; };
        uint32_t size;
        uint32_t capacity;
    };
    static_assert(sizeof(GameWString) == 0x1C);

    using GetPackage_t  = void*(__thiscall*)(void* menus, const char* name);
    using FindArea_t    = uint8_t*(__thiscall*)(void* package, uint32_t id);
    using FindChild_t   = uint8_t*(__thiscall*)(void* area, uint32_t id);
    using SetFocus_t    = void(__thiscall*)(void* page, void* child);
    using SetText_t     = void(__thiscall*)(void* element, const wchar_t* text);
    using EditSetText_t = void(__thiscall*)(void* edit, const GameWString* text);
    using SetTime_t     = void(__thiscall*)(void* area, int time, int flag);
    using KeyState_t    = int(__thiscall*)(void* interaction, int key, float delta);
    using Localize_t    = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                   const wchar_t* language, int unknown, int optional);

    FindArea_t    g_findArea = nullptr;
    FindChild_t   g_findChild = nullptr;
    SetFocus_t    g_setFocus = nullptr;
    SetText_t     g_setText = nullptr;
    EditSetText_t g_editSetText = nullptr;
    SetTime_t     g_setTime = nullptr;
    Localize_t    g_localize = nullptr;

    uint8_t*     g_menus = nullptr;
    uint8_t*     g_page = nullptr;      // the wheel's page while it is open
    uint8_t*     g_opener = nullptr;    // the page whose box it fills
    const Opener* g_openerInfo = nullptr;
    uint8_t*     g_edit = nullptr;      // that box's element
    uint8_t*     g_ring = nullptr;
    std::wstring g_name;
    std::wstring g_sets[2];             // letters, numbers
    int          g_set = 0;
    int          g_slot = -1;
    size_t       g_limit = 0;
    void*        g_interaction = nullptr;
    uint32_t     g_lastTopId = 0;
    bool         g_pending = false;    // the name goes into the box once the opener is back on top
    bool         g_create = false;     // and CREATE is pressed
    bool         g_padWasInUse = false;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    uint8_t* Element(uint8_t* area, uint32_t id)
    {
        auto child = area ? g_findChild(area, id) : nullptr;
        return child ? Field<uint8_t*>(child, Child_Element) : nullptr;
    }

    uint8_t* InstanceArea(uint8_t* page, uint32_t id)
    {
        auto instance = Element(page, id);
        return instance ? Field<uint8_t*>(instance, Instance_Area) : nullptr;
    }

    std::wstring EditText(uint8_t* edit)
    {
        const auto& text = Field<GameWString>(edit, Edit_Text);
        const wchar_t* data = text.capacity < 8 ? text.buffer : text.pointer;
        return data ? std::wstring(data, text.size) : std::wstring();
    }

    void SetEditText(uint8_t* edit, const std::wstring& value)
    {
        GameWString text{};
        text.size = static_cast<uint32_t>(value.size());
        if (value.size() < 8)
        {
            std::copy(value.begin(), value.end(), text.buffer);
            text.capacity = 7;
        }
        else
        {
            text.pointer = value.c_str();
            text.capacity = text.size;
        }
        g_editSetText(edit, &text);   // copies it
    }

    std::wstring Localized(const wchar_t* section, const wchar_t* key, const wchar_t* package)
    {
        auto text = g_localize(section, key, package, nullptr, 0, 1);
        return text && wcsncmp(text, L"<?", 2) != 0 ? text : L"";
    }

    bool IsPadKey(int key)
    {
        return (key >= IK_DPadUp && key <= IK_DPadRight) || (key >= IK_AnalogUp && key <= IK_Joy16);
    }

    void ShowName()
    {
        if (auto text = Element(InstanceArea(g_page, A_Text), L_Text))
            g_setText(text, g_name.c_str());
    }

    void ShowLetters()
    {
        const std::wstring& set = g_sets[g_set];
        for (int i = 1; i <= Letters; ++i)
        {
            const std::string name = "L_" + std::to_string(i);
            auto letter = Element(g_ring, Crc32(name));
            const wchar_t character[2] = { i - 1 < static_cast<int>(set.size()) ? set[i - 1] : L' ', 0 };
            if (letter)
                g_setText(letter, character);
        }
    }

    void Select(int slot)
    {
        if (slot == g_slot || !g_ring)
            return;
        if (g_slot != -1 && slot != 0)
            MenuSounds_Play(g_menus, Interaction_SndLetter);
        g_slot = slot;
        g_setTime(g_ring, (Ring_FirstFrame + slot) * Field<int>(g_ring, Area_FrameTime), 1);

        // Xbox shows ACCEPT only while it is the selection
        if (auto accept = g_findChild(g_page, B_Accept))
        {
            uint8_t& flags = Field<uint8_t>(accept, Child_Flags);
            flags = static_cast<uint8_t>((flags & ~1) | (slot == 0 ? 1 : 0));
        }
    }

    // Clockwise from up, as the ring runs: A just right of the top, Z just left of it
    int StickSlot()
    {
        float x = 0.0f, y = 0.0f;
        if (!SDLController_LeftStick(x, y) || std::hypot(x, y) < StickCentered)
            return 0;

        float degrees = std::atan2(x, -y) * 57.29578f;
        if (degrees < 0.0f)
            degrees += 360.0f;
        return std::clamp(static_cast<int>(degrees * Letters / 360.0f) + 1, 1, Letters);
    }

    // The name goes to the box unless B dropped it, once the opener is back on top: the box loses text set while
    // the wheel is over it
    void Close(bool keep, bool create)
    {
        ButtonPrompts_ShowPage(g_menus, g_page, false);

        // Save Game keeps its list focused when B drops the name; its box is hidden for the pad
        auto box = g_opener ? g_findChild(g_opener, g_openerInfo->box) : nullptr;
        if (box && (keep || g_openerInfo->padSeesWheelOnly))
            g_setFocus(g_opener, box);

        g_pending = keep;
        g_create  = keep && create;
        g_page = nullptr;
        g_ring = nullptr;
        g_slot = -1;
    }

    // CREATE, as the keyboard presses it: focus, then Enter
    void PressCreate()
    {
        auto create = g_findChild(g_opener, g_openerInfo->confirm);
        if (!create || !g_interaction)
            return;

        g_setFocus(g_opener, create);
        auto keys = *reinterpret_cast<KeyState_t**>(g_interaction);
        keys[Slot_PressState](g_interaction, IK_Enter, 0.0f);
        keys[Slot_ReleaseState](g_interaction, IK_Enter, 0.0f);
    }

    const Opener* OpenerOf(uint8_t* page)
    {
        const uint32_t id = page ? Field<uint32_t>(page, Page_Id) : 0;
        auto at = std::find_if(std::begin(Openers), std::end(Openers), [id](const Opener& o) { return o.page == id; });
        return at != std::end(Openers) ? at : nullptr;
    }

    bool Open(uint8_t* menus, uint8_t* opener)
    {
        auto info = OpenerOf(opener);
        auto box = info ? g_findChild(opener, info->box) : nullptr;
        auto edit = box ? Field<uint8_t*>(box, Child_Element) : nullptr;
        if (!edit || !menus || (info->page == P_OptionPopup && !(Field<uint8_t>(box, Child_Flags) & 1)))
            return false;

        auto getPackage = (*reinterpret_cast<GetPackage_t**>(menus))[Menus_GetPackage];
        auto package = getPackage(menus, "system_PC");
        auto page = package ? g_findArea(package, P_VirtualKeyboard) : nullptr;
        if (!page)
        {
            spdlog::error("VirtualKeyboard: system_PC has no P_VirtualKeyboard");
            return false;
        }

        g_menus  = menus;
        g_opener = opener;
        g_openerInfo = info;
        g_edit   = edit;
        g_page   = page;
        g_ring   = InstanceArea(page, AInst_VKeyboard);
        g_name   = EditText(edit);
        g_limit  = Field<uint16_t>(edit, Edit_Limit);
        g_set    = info->page == P_IPJoin ? 1 : 0;   // an address is digits and dots
        g_slot   = -1;
        if (g_name.size() > g_limit)
            g_name.resize(g_limit);

        for (int i = 0; i < 2; ++i)
            g_sets[i] = Localized(L"VKEYBOARD", i == 0 ? L"VKBCharacters0" : L"VKBCharacters1", L"Localization\\PreGameMenus");

        ButtonPrompts_ShowPage(menus, page, true);

        if (auto title = Element(page, L_Title))
            g_setText(title, Localized(info->section, info->key, info->package).c_str());
        if (auto message = Element(InstanceArea(page, A_Message), L_Text))
            g_setText(message, L"");
        ShowLetters();
        ShowName();
        Select(0);

        spdlog::info("VirtualKeyboard: opened over {:08X}, ring {}, limit {}", Field<uint32_t>(opener, Page_Id),
            static_cast<void*>(g_ring), g_limit);
        return true;
    }

    void Type(wchar_t character)
    {
        if (g_name.size() < g_limit)
        {
            g_name += character;
            ShowName();
            if (character != L' ')
                MenuSounds_Play(g_menus, Interaction_SndName);
        }
    }
}

bool VirtualKeyboard_Key(void* interaction, uint8_t* top, int key)
{
    if (!g_setTime || !top)
        return false;

    g_interaction = interaction;

    auto info = OpenerOf(top);

    // A wheel left on screen without its state still goes away on B / Back / Escape
    if (!g_page && Field<uint32_t>(top, Page_Id) == P_VirtualKeyboard && (key == IK_Joy2 || key == IK_Joy8 || key == IK_Escape))
    {
        ButtonPrompts_ShowPage(Field<uint8_t*>(static_cast<uint8_t*>(interaction), Interaction_Menus), top, false);
        spdlog::info("VirtualKeyboard: closed a wheel that had lost its state");
        return true;
    }

    // Any pad key but B / Back (which go back from it) on a page the pad only sees as the wheel brings the wheel up
    // over it; on Save Game (solo or co-op), Y does, in place of its hidden name box and CREATE
    if (!g_page && info && ((info->padSeesWheelOnly && IsPadKey(key) && key != IK_Joy2 && key != IK_Joy8) ||
                            (!info->padSeesWheelOnly && key == IK_Joy4 && SDLController_InUse())))
        return Open(Field<uint8_t*>(static_cast<uint8_t*>(interaction), Interaction_Menus), top);

    if (!g_page || top != g_page)
        return false;

    // The keyboard and the mouse belong to PC's box: the name goes there and the key or click follows it
    if (!IsPadKey(key))
    {
        Close(true, false);
        if (g_edit)
            SetEditText(g_edit, g_name);   // now too, so the key lands after it
        return key == IK_Escape || key == IK_RightMouse;
    }

    switch (key)
    {
    case IK_Joy1:
        if (g_slot > 0 && g_slot <= static_cast<int>(g_sets[g_set].size()))
            Type(g_sets[g_set][g_slot - 1]);
        else if (g_slot == 0 && !g_name.empty())
        {
            MenuSounds_Play(g_menus, Interaction_SndName);
            Close(true, true);
        }
        break;
    case IK_Joy2:
    case IK_Joy8:
        Close(false, false);
        if (g_openerInfo->padSeesWheelOnly)
            return false;   // and on to the page under it, which goes back too
        break;
    case IK_Joy3:
        if (!g_name.empty())
        {
            g_name.pop_back();
            ShowName();
        }
        break;
    case IK_Joy4:
        g_set ^= 1;
        ShowLetters();
        break;
    case IK_Joy15:
        Type(L' ');
        break;
    default:
        break;   // the stick and the D-pad would move the page's focus; the ring follows the stick instead
    }
    return true;
}

void VirtualKeyboard_Tick(uint8_t* menus, uint8_t* top)
{
    // Another menus' tick (a co-op mission's HUD) knows nothing of the wheel's
    if ((g_page || g_pending) && menus != g_menus)
        return;

    const uint32_t topId = top ? Field<uint32_t>(top, Page_Id) : 0;
    const uint32_t lastTopId = std::exchange(g_lastTopId, topId);
    const bool pad = SDLController_InUse();
    const bool padTookOver = pad && !std::exchange(g_padWasInUse, pad);

    if (g_pending && top && top == g_opener)
    {
        g_pending = false;
        if (g_edit && (g_create || EditText(g_edit).empty()))
            SetEditText(g_edit, g_name);
        if (std::exchange(g_create, false))
            PressCreate();
        return;
    }

    // Create Profile (or Match Name's popup) coming up with the controller in use opens the wheel over it, as well as
    // a controller taking over from the keyboard there
    auto info = OpenerOf(top);
    const bool arrived = lastTopId != topId && lastTopId != P_VirtualKeyboard;
    if (!g_page && info && info->padSeesWheelOnly && pad && (arrived || padTookOver))
    {
        Open(menus, top);
        return;
    }

    if (!g_page)
        return;

    // Closed by something else (a level load, a message box over the opener)
    if (top != g_page)
    {
        if (!top || Field<uint32_t>(top, Page_Id) != P_VirtualKeyboard)
        {
            g_page = nullptr;
            g_ring = nullptr;
            g_slot = -1;
        }
        return;
    }
    Select(StickSlot());
}

const wchar_t* VirtualKeyboard_Prompts()
{
    return g_set == 0 ? L"A,VKeyboard_A,B,VKeyboard_B,Y,VKeyboardNumbers_Y,X,VKeyboard_X"
                      : L"A,VKeyboard_A,B,VKeyboard_B,Y,VKeyboardLetters_Y,X,VKeyboard_X";
}

VirtualKeyboardState VirtualKeyboard_Current(const uint8_t* page)
{
    if (!page || page != g_page) return {{}, {}, -1};
    return {g_name, g_sets[g_set], g_slot};
}

FEATURE(PreInit, VirtualKeyboard)
{
    if (!bVirtualKeyboard)
        return;

    auto findArea    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
    auto findChild   = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto setFocus    = hook::pattern("56 57 8B F9 8B 4F 24 85 C9 74 05 8B 01");
    auto setText     = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
    auto editSetText = hook::pattern("8B 44 24 04 83 EC 1C 56 8B F1 66 8B 8E C4 00 00 00");
    auto setTime     = hook::pattern("53 8B 5C 24 08 56 57 8B F9 8B 77 08 3B 77 0C 89 5F 18 74 24 55 8B 6C 24 18");
    auto localize    = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    if (findArea.size() != 1 || findChild.size() != 1 || setFocus.size() != 1 || setText.size() != 1 ||
        editSetText.size() != 1 || setTime.size() != 1 || localize.size() != 1)
    {
        spdlog::error("VirtualKeyboard: pattern not found, not installed");
        return;
    }

    g_findArea    = reinterpret_cast<FindArea_t>(findArea.get_first(0));
    g_findChild   = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_setFocus    = reinterpret_cast<SetFocus_t>(setFocus.get_first(0));
    g_setText     = reinterpret_cast<SetText_t>(setText.get_first(0));
    g_editSetText = reinterpret_cast<EditSetText_t>(editSetText.get_first(0));
    g_localize    = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_setTime     = reinterpret_cast<SetTime_t>(setTime.get_first(0));
    spdlog::info("VirtualKeyboard: installed");
}

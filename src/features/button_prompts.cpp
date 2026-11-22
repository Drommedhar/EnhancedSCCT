#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "sdl_controller.hpp"
#include "button_prompts.hpp"

#include <span>

// The Xbox button prompts, shown while the controller is in use. Each page has a panel (and some a panel_right)
// that cycles through up to four prompts. The game still fills them for the EEV, the optic cable and the
// interaction panel; the OPSAT, the computer and the sticky camera are filled here with what Xbox passes.
// The panels' contents are hidden in the .mgm and shown from each handler's per-frame tick.

constexpr bool bButtonPrompts = true;

namespace
{
    enum Handler : size_t { Opsat, Computer, Camera, Eev, OpticCable, Hud, HandlerCount };

    constexpr ptrdiff_t Page_Id        = 0x14;
    constexpr ptrdiff_t Page_Focus     = 0x24;
    constexpr ptrdiff_t Context_Pages  = 0x04;   // begin, end; 8-byte entries, the page first
    constexpr ptrdiff_t Area_Children  = 0x08;   // vector of children: begin, end
    constexpr ptrdiff_t Child_Element  = 0x08;
    constexpr ptrdiff_t Child_Flags    = 0x18;   // bit 0 visible
    constexpr ptrdiff_t Instance_Area  = 0x1C;
    constexpr ptrdiff_t Instance_Frame = 0x04;   // current frame, read on every draw
    constexpr ptrdiff_t Frame_Place    = 0x08;   // int16 x, y
    constexpr ptrdiff_t Image_Material = 0x2C;
    constexpr ptrdiff_t List_Flags     = 0xB4;   // bit 0 wraps around
    constexpr ptrdiff_t Camera_State   = 0x58;
    constexpr int       Camera_NoFeed  = 1;
    constexpr ptrdiff_t Controller_Interaction = 0x4AD;   // byte, the interaction view the player is in, 0 for none

    // Where each listener keeps the menus; the HUD's listener sits 8 bytes into its handler
    constexpr ptrdiff_t Opsat_Menus    = 0x10;
    constexpr ptrdiff_t Computer_Menus = 0x10;
    constexpr ptrdiff_t Camera_Menus   = 0x08;
    constexpr ptrdiff_t Hud_Listener   = 0x08;
    constexpr ptrdiff_t Hud_Menus      = 0x1C;
    constexpr ptrdiff_t Hud_PanelPage  = 0x2C;
    constexpr ptrdiff_t Hud_PanelPlace = 0x17C;  // int16 x, y: where the page itself puts the panel
    constexpr uint8_t   Interaction_Hacking = 1;
    constexpr int16_t   HackingPlace[2] = { 390, 259 };   // beside the device, as on Xbox

    // Magma names every element by the CRC-32 of its name in the .mgm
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

    constexpr uint32_t Panels[]   = { Crc32("panel"), Crc32("panel_right") };
    constexpr uint32_t FirstImage = Crc32("0_Image");
    constexpr uint32_t P_Camera   = Crc32("P_Camera");
    constexpr uint32_t P_Opsat    = Crc32("P_Opsat");
    constexpr uint32_t Lst_Main_Menu = Crc32("Lst_Main_Menu");
    constexpr uint32_t P_hud      = Crc32("P_hud");
    constexpr uint32_t P_hudCoop  = Crc32("P_hudCoop");

    // PC's own mouse and keyboard elements that lie where a panel goes
    constexpr uint32_t ComputerMouseOnly[] = { Crc32("B_Exit"), Crc32("green"), Crc32("green1"), Crc32("stroke2"), Crc32("stroke3") };
    constexpr uint32_t CameraMouseOnly[]   = { Crc32("A_Infos") };
    constexpr uint32_t OpsatMouseOnly[]    = { Crc32("B_BackToMain"), Crc32("B_BackToGame"), Crc32("green") };
    constexpr uint32_t OpsatMainMouseOnly[] = { Crc32("B_BackToGame"), Crc32("green"), Crc32("green1") };
    constexpr uint32_t MapMouseOnly[]      = { Crc32("B_BackToMain"), Crc32("B_BackToGame"), Crc32("green"),
                                               Crc32("stroke18"), Crc32("stroke19"), Crc32("stroke20"), Crc32("stroke21") };

    constexpr size_t   MaxMouseOnly        = std::size(MapMouseOnly);

    // The buttons among them, which also leave the pad's focus order
    constexpr uint32_t MouseOnlyButtons[]  = { Crc32("B_Exit"), Crc32("B_BackToMain"), Crc32("B_BackToGame") };

    // Xbox's own prompt on the map, A between HIDE and SHOW; its button image has no name, only an id
    constexpr uint32_t MapPadOnly[]        = { 830821598, Crc32("L_hide"), Crc32("L_show") };

    // Button and NAVIGATION key pairs, as the fill routine takes them
    struct Screen
    {
        uint32_t                  page;
        const wchar_t*            prompts[2];   // panel, panel_right
        std::span<const uint32_t> mouseOnly;
        std::span<const uint32_t> padOnly;

        constexpr Screen(std::string_view name, const wchar_t* left, const wchar_t* right = nullptr,
                         std::span<const uint32_t> mouseOnly = {}, std::span<const uint32_t> padOnly = {})
            : page(Crc32(name)), prompts{ left, right }, mouseOnly(mouseOnly), padOnly(padOnly) {}
    };

    constexpr wchar_t BackOnly[] = L"B,Common_B";

    constexpr Screen Screens[] =
    {
        { "P_Opsat",     L"A,OpsatMenu_A,B,OpsatMenu_B", nullptr, OpsatMainMouseOnly },
        { "P_Goals",     L"A,OpsatMenu_A,B,OpsatMenu_B", nullptr, OpsatMouseOnly },
        { "P_Notes",     L"A,OpsatMenu_A,B,OpsatMenu_B", nullptr, OpsatMouseOnly },
        { "P_Datas",     L"A,OpsatMenu_A,B,OpsatMenu_B", nullptr, OpsatMouseOnly },
        { "P_Map",       BackOnly, L"LT,OpsatMenuMap_LT,RT,OpsatMenuMap_RT,AL,OpsatMenuMap_AL,AR,OpsatMenuMap_AR", MapMouseOnly, MapPadOnly },
        { "P_Equipment", BackOnly, nullptr, OpsatMouseOnly },
        { "P_Computer",  L"A,Common_A,B,Common_B", nullptr, ComputerMouseOnly },
        { "P_Camera",    L"AL,StickyCamera_AL,B,StickyCamera_B,Y,StickyCamera_Y,X,StickyCamera_X",
                         L"DL,StickyCamera_DL,DR,StickyCamera_DR,LT,StickyCamera_LT,RT,StickyCamera_RT", CameraMouseOnly },
    };

    // What the fill routine reads of an FString; it copies the text
    struct Text
    {
        const wchar_t* data;
        int            count;   // with the terminator
        int            capacity;
    };

    // Every page's panel links the same area, so a fill shows on all of them
    struct Filled
    {
        uint8_t*     area;
        std::wstring prompts;
    };

    using FindChild_t  = uint8_t*(__thiscall*)(void* area, uint32_t id);
    using Context_t    = void*(__thiscall*)(void* menus);
    using ShowPanel_t  = void(__thiscall*)(void* hud, bool show);
    using SetEnabled_t = void(__thiscall*)(void* button, bool enabled);

    SafetyHookInline g_tick[HandlerCount]{};
    SafetyHookInline g_fill{};
    SafetyHookInline g_topPage{};
    SafetyHookInline g_showPage{};
    FindChild_t  g_findChild = nullptr;
    Context_t    g_context = nullptr;
    ShowPanel_t  g_showPanel = nullptr;
    SetEnabled_t g_setEnabled = nullptr;
    Filled g_filled[2]{};
    bool g_hiddenHere[std::size(Screens)][MaxMouseOnly]{};
    bool g_fillFailed = false;
    bool g_shown = false;
    uint64_t g_cameraOnTop = 0;
    uint8_t* g_hud = nullptr;           // the HUD handler, as of its last tick
    uint8_t* g_player = nullptr;
    uint8_t* g_panelPage = nullptr;     // the interaction panel's page while it is on the stack
    int  g_loggedInteraction = -1;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    void Show(uint8_t* child, bool visible)
    {
        uint8_t& flags = Field<uint8_t>(child, Child_Flags);
        flags = static_cast<uint8_t>((flags & ~1) | (visible ? 1 : 0));
    }

    // Both machines of a net session run every player's menus from the same keys, so there only what is drawn
    // may follow the local device
    bool IsNetSession()
    {
        constexpr ptrdiff_t Engine_bOnline = 0xA4, Engine_bMultiplayer = 0xA8, Engine_bRecordReplay = 0xB8;

        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto flag = [engine](ptrdiff_t offset) { return Field<int>(engine, offset) != 0; };
        return engine && ((flag(Engine_bMultiplayer) && flag(Engine_bOnline)) || flag(Engine_bRecordReplay));
    }

    // A page with nothing else to focus (an empty Notes or Data list) keeps its focused button: without a focus the
    // page passes every key to the game
    void ShowMouseOnlyElement(uint8_t* child, uint32_t id, bool visible, bool focused = false)
    {
        Show(child, visible);
        if (std::find(std::begin(MouseOnlyButtons), std::end(MouseOnlyButtons), id) != std::end(MouseOnlyButtons) &&
            !IsNetSession() && !focused)
            g_setEnabled(child, visible);
    }

    uint8_t* PanelArea(uint8_t* page, int side)
    {
        auto child = g_findChild(page, Panels[side]);
        auto instance = child ? Field<uint8_t*>(child, Child_Element) : nullptr;
        return instance ? Field<uint8_t*>(instance, Instance_Area) : nullptr;
    }

    bool IsFilled(uint8_t* area)
    {
        auto child = g_findChild(area, FirstImage);
        auto image = child ? Field<uint8_t*>(child, Child_Element) : nullptr;
        return image && Field<void*>(image, Image_Material);
    }

    bool IsOnStack(uint8_t* context, uint8_t* page)
    {
        auto begin = Field<uint8_t*>(context, Context_Pages);
        auto end   = Field<uint8_t*>(context, Context_Pages + 4);
        for (auto entry = begin; begin && entry < end; entry += 8)
            if (Field<uint8_t*>(entry, 0) == page)
                return true;
        return false;
    }

    uint8_t* TopPage(void* context)
    {
        return g_topPage.thiscall<uint8_t*>(context, 0);
    }

    bool IsTopPage(uint8_t* menus, uint8_t* page)
    {
        auto context = menus ? g_context(menus) : nullptr;
        return context && TopPage(context) == page;
    }

    // Every handler shows and hides its page by asking which page is on top. PC's handlers were written without
    // the interaction panel's page, so to them it is not there: the top page is the one under it, and it steps
    // aside before any other page goes on or comes off.
    uint8_t* __fastcall TopPage_Hook(uint8_t* context, void*, char withFocus)
    {
        auto top = g_topPage.thiscall<uint8_t*>(context, withFocus);
        if (!g_panelPage || top != g_panelPage)
            return top;

        auto begin = Field<uint8_t*>(context, Context_Pages);
        auto end   = Field<uint8_t*>(context, Context_Pages + 4);
        for (auto entry = end - 8; begin && entry >= begin; entry -= 8)
            if (Field<uint8_t*>(entry, 0) != g_panelPage)
                return Field<uint8_t*>(entry, 0);
        return nullptr;
    }

    bool __fastcall ShowPage_Hook(uint8_t* menus, void*, uint8_t* page, char show, char topLevel, char priority)
    {
        if (g_panelPage && page && page != g_panelPage && g_hud && IsTopPage(menus, g_panelPage))
        {
            g_showPanel(g_hud, false);
            g_panelPage = nullptr;
        }

        return g_showPage.thiscall<bool>(menus, page, show, topLevel, priority);
    }

    bool __stdcall Fill_Hook(uint8_t* page, const Text* prompts, int side)
    {
        const bool result = g_fill.stdcall<bool>(page, prompts, side);

        if (page && (side == 0 || side == 1))
        {
            g_filled[side].area = PanelArea(page, side);
            g_filled[side].prompts = prompts && prompts->data ? prompts->data : L"";
        }
        return result;
    }

    // A level load rebuilds every page, so a panel filled before can be empty again
    void Fill(uint8_t* page, uint8_t* area, int side, const wchar_t* prompts)
    {
        const Filled& filled = g_filled[side];
        if (filled.area == area && filled.prompts == prompts && (g_fillFailed || IsFilled(area)))
            return;

        const int count = static_cast<int>(wcslen(prompts)) + 1;
        const Text text{ prompts, count, count };
        Fill_Hook(page, &text, side);

        if (!IsFilled(area) && !g_fillFailed)
        {
            g_fillFailed = true;
            spdlog::error("ButtonPrompts: page {:08X} panel {} has no button image after a fill; is a Button_ material missing from system_PC?",
                Field<uint32_t>(page, Page_Id), side);
        }
    }

    // Only what this hid comes back, so an element the game itself hides stays hidden
    void ShowMouseOnly(uint8_t* page, const Screen& screen, bool* hiddenHere, bool padInUse)
    {
        for (size_t i = 0; i < screen.mouseOnly.size(); ++i)
        {
            auto child = g_findChild(page, screen.mouseOnly[i]);
            if (!child)
                continue;

            const bool visible = Field<uint8_t>(child, Child_Flags) & 1;
            if (padInUse && visible)
            {
                ShowMouseOnlyElement(child, screen.mouseOnly[i], false, child == Field<uint8_t*>(page, Page_Focus));
                hiddenHere[i] = true;
            }
            else if (!padInUse && hiddenHere[i])
            {
                ShowMouseOnlyElement(child, screen.mouseOnly[i], true);
                hiddenHere[i] = false;
            }
        }
    }

    // menus is null for a page the game fills itself
    void Update(uint8_t* page, uint8_t* menus, bool cameraNoFeed)
    {
        if (!page)
            return;

        const bool show = SDLController_InUse();
        if (show != g_shown)
        {
            g_shown = show;
            spdlog::info("ButtonPrompts: {}", show ? "controller in use, prompts shown" : "keyboard or mouse in use, prompts hidden");
        }

        const uint32_t id = Field<uint32_t>(page, Page_Id);
        auto screen = std::find_if(std::begin(Screens), std::end(Screens), [id](const Screen& s) { return s.page == id; });
        const bool fills = screen != std::end(Screens) && IsTopPage(menus, page);

        if (screen != std::end(Screens))
        {
            ShowMouseOnly(page, *screen, g_hiddenHere[screen - std::begin(Screens)], show);
            for (uint32_t element : screen->padOnly)
                if (auto child = g_findChild(page, element))
                    Show(child, show);

            // PC's main list ends at the Exit button under it; without the button it wraps, as Xbox's does
            auto list = id == P_Opsat && !IsNetSession() ? g_findChild(page, Lst_Main_Menu) : nullptr;
            if (list && Field<uint8_t*>(list, Child_Element))
            {
                uint8_t& flags = Field<uint8_t>(Field<uint8_t*>(list, Child_Element), List_Flags);
                flags = static_cast<uint8_t>((flags & ~1) | (show ? 1 : 0));
            }
        }

        for (int side = 0; side < 2; ++side)
        {
            auto area = PanelArea(page, side);
            if (!area)
                continue;

            if (fills && screen->prompts[side])
            {
                const bool backOnly = id == P_Camera && side == 0 && cameraNoFeed;
                Fill(page, area, side, backOnly ? BackOnly : screen->prompts[side]);
            }

            auto begin = Field<uint8_t**>(area, Area_Children);
            auto end   = Field<uint8_t**>(area, Area_Children + 4);
            for (auto child = begin; begin && child != end; ++child)
                Show(*child, show);
        }
    }

    template <size_t Which>
    bool __fastcall Tick(uint8_t* self, void*, uint8_t* page, float delta)
    {
        const bool result = g_tick[Which].thiscall<bool>(self, page, delta);

        if (Which == Hud)
            g_hud = self - Hud_Listener;
        else if (Which == Opsat)
            Update(page, Field<uint8_t*>(self, Opsat_Menus), false);
        else if (Which == Computer)
            Update(page, Field<uint8_t*>(self, Computer_Menus), false);
        else if (Which == Camera)
        {
            if (page && IsTopPage(Field<uint8_t*>(self, Camera_Menus), page))
                g_cameraOnTop = GetTickCount64();
            Update(page, Field<uint8_t*>(self, Camera_Menus), Field<int>(self, Camera_State) == Camera_NoFeed);
        }
        else
            Update(page, nullptr, false);

        return result;
    }
}

// PC never shows the interaction panel's page, and the HUD does not tick in an interaction view, so this runs from
// the input update. The game fills the panel when its page is pushed.
void ButtonPrompts_Update(void* localPlayer)
{
    // A new level has a new controller, and a new HUD handler once the HUD ticks
    auto controller = static_cast<uint8_t*>(localPlayer);
    if (controller != g_player)
    {
        g_player = controller;
        g_hud = nullptr;
        g_panelPage = nullptr;
    }

    if (!g_showPanel || !g_hud || !controller)
        return;

    const uint8_t interaction = Field<uint8_t>(controller, Controller_Interaction);
    if (interaction != g_loggedInteraction)
    {
        g_loggedInteraction = interaction;
        spdlog::info("ButtonPrompts: interaction view {}", interaction);
    }

    // Hacking, bomb, cryo tank, missile and crane: the views the game has prompts for
    const bool prompted = (interaction == 1 || (interaction >= 5 && interaction <= 8)) && !IsNetSession();
    if (!prompted && !g_panelPage)
        return;

    auto page = Field<uint8_t*>(g_hud, Hud_PanelPage);
    auto menus = Field<uint8_t*>(g_hud, Hud_Menus);
    auto context = page && menus ? static_cast<uint8_t*>(g_context(menus)) : nullptr;
    if (!context)
        return;

    // The page hides every page under it, and only the top page can be taken off. It goes on once the game has
    // taken the HUD off for the view.
    auto top = TopPage(context);
    const uint32_t topId = top ? Field<uint32_t>(top, Page_Id) : 0;
    const bool wanted = prompted && SDLController_InUse();
    const bool pushed = IsOnStack(context, page);

    if (wanted && !pushed && topId != P_hud && topId != P_hudCoop)
        g_showPanel(g_hud, true);
    else if (!wanted && pushed && top == page)
        g_showPanel(g_hud, false);

    g_panelPage = IsOnStack(context, page) ? page : nullptr;
    Update(page, nullptr, false);

    // Hacking has the panel beside the device; the other views leave it where the page puts it
    auto child = g_findChild(page, Panels[0]);
    auto instance = child ? Field<uint8_t*>(child, Child_Element) : nullptr;
    auto frame = instance ? Field<uint8_t*>(instance, Instance_Frame) : nullptr;
    if (frame)
    {
        auto place = interaction == Interaction_Hacking ? HackingPlace : &Field<int16_t>(g_hud, Hud_PanelPlace);
        Field<int16_t>(frame, Frame_Place)     = place[0];
        Field<int16_t>(frame, Frame_Place + 2) = place[1];
    }
}

bool ButtonPrompts_OnStickyCamera()
{
    constexpr uint64_t TickGapMs = 250;
    return g_cameraOnTop && GetTickCount64() - g_cameraOnTop < TickGapMs;
}

FEATURE(PreInit, ButtonPrompts)
{
    if (!bButtonPrompts)
        return;

    auto fill      = hook::pattern("81 EC D4 00 00 00 A1 ? ? ? ? 55 56 8B B4 24 E0 00 00 00 33 ED 3B F5 89 84 24 D8 00 00 00 74 3A 8B 84 24 E8 00 00 00 2B C5 74 0F 48 75 2C 68");
    auto findChild = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto context   = hook::pattern("8B 41 0C 50 E8 ? ? ? ? 8B C8 E8 ? ? ? ? C3 CC CC CC CC CC CC CC");
    auto topPage   = hook::pattern("8B 51 04 85 D2 56 74 0E 8B 71 08 8B C6 2B C2 C1 F8 03 85 C0 75 06 33 C0 5E C2 04 00 8A 44 24 08");
    auto showPage  = hook::pattern("51 53 8B 5C 24 0C 85 DB C7 44 24 04 00 00 00 00 75 07 32 C0 5B 59 C2 10 00 8B 41 0C 56 50 E8");
    auto setEnabled = hook::pattern("8A 51 4C 8A 44 24 04 53 8A DA D0 EB 80 E3 01 3A D8 5B 74 22");
    auto showPanel = hook::pattern("56 8B F1 8B 46 2C 85 C0 0F 84 8E 00 00 00 53 8B 5C 24 0C E8 ? ? ? ? 84 DB 74 62 85 C0 75 7B 8B 46 1C 33 C9 8A 48 0C 51 8B 48 04 E8");
    if (fill.size() != 1 || findChild.size() != 1 || context.size() != 1 || topPage.size() != 1 || showPanel.size() != 1 ||
        showPage.size() != 1 || setEnabled.size() != 1)
    {
        spdlog::error("ButtonPrompts: pattern not found, not installed");
        return;
    }

    hook::pattern ticks[HandlerCount] =
    {
        hook::pattern("56 8B F1 8B 4E 10 57 8D 46 3C 50 E8 ? ? ? ? 8B 4C 24 0C 8B 79 14 8D 54 24 0C 68 ? ? ? ? 52 E8 ? ? ? ? 8B 08 83 C4 08 3B F9 0F 85 60 01 00 00 8B 46 10 33 C9"),
        hook::pattern("51 56 57 8B 7C 24 10 68 ? ? ? ? 57 8B F1 C7 44 24 10 00 00 00 00 E8 ? ? ? ? 83 C4 08 85 C0 B2 02 74 09 84 57 20 0F 85 E1 00 00 00 8B 46 6C"),
        hook::pattern("8B 44 24 04 83 EC 0C 56 68 ? ? ? ? 50 8B F1 E8 ? ? ? ? 83 C4 08 85 C0 0F 84 00 04 00 00 8B 46 08 8B 48 04 53 33 DB 3B CB 55 57"),
        hook::pattern("8B 44 24 04 83 EC 08 56 68 ? ? ? ? 50 8B F1 E8 ? ? ? ? 83 C4 08 85 C0 0F 84 97 00 00 00 53 57 8B CE E8 ? ? ? ? 8D 4E 74 51 8B 4E 10 E8"),
        hook::pattern("56 57 8B 7C 24 0C 68 ? ? ? ? 57 8B F1 E8 ? ? ? ? 83 C4 08 85 C0 74 12 F6 47 20 02 74 0C 8B 4E 08 8D 46 18 50 E8"),
        hook::pattern("83 EC 10 8B 54 24 14 56 8B F1 8B 46 20 85 C0 57 C7 44 24 08 00 00 00 00 0F 84 FC 00 00 00 8B 4A 14 39 48 14 0F 85 F0 00 00 00 8A 86 F0 01 00 00"),
    };
    constexpr const char* names[HandlerCount] = { "OPSAT", "computer", "sticky camera", "EEV", "optic cable", "HUD" };
    void* const hooks[HandlerCount] =
    {
        reinterpret_cast<void*>(&Tick<Opsat>), reinterpret_cast<void*>(&Tick<Computer>), reinterpret_cast<void*>(&Tick<Camera>),
        reinterpret_cast<void*>(&Tick<Eev>), reinterpret_cast<void*>(&Tick<OpticCable>), reinterpret_cast<void*>(&Tick<Hud>),
    };

    g_findChild  = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_context    = reinterpret_cast<Context_t>(context.get_first(0));
    g_showPanel  = reinterpret_cast<ShowPanel_t>(showPanel.get_first(0));
    g_setEnabled = reinterpret_cast<SetEnabled_t>(setEnabled.get_first(0));

    g_fill     = safetyhook::create_inline(fill.get_first(0), reinterpret_cast<void*>(&Fill_Hook));
    g_topPage  = safetyhook::create_inline(topPage.get_first(0), reinterpret_cast<void*>(&TopPage_Hook));
    g_showPage = safetyhook::create_inline(showPage.get_first(0), reinterpret_cast<void*>(&ShowPage_Hook));
    if (!g_fill || !g_topPage || !g_showPage)
    {
        spdlog::error("ButtonPrompts: a hook FAILED (fill {}, top page {}, show page {}), not installed",
            static_cast<bool>(g_fill), static_cast<bool>(g_topPage), static_cast<bool>(g_showPage));
        g_fill = {};
        g_topPage = {};
        g_showPage = {};
        return;
    }

    for (size_t i = 0; i < HandlerCount; ++i)
    {
        if (ticks[i].size() != 1)
        {
            spdlog::error("ButtonPrompts: {} tick pattern not found, no prompts there", names[i]);
            continue;
        }

        g_tick[i] = safetyhook::create_inline(ticks[i].get_first(0), hooks[i]);
        if (g_tick[i])
            spdlog::info("ButtonPrompts: {} tick hooked at {:08X}", names[i], reinterpret_cast<uintptr_t>(ticks[i].get_first(0)));
        else
            spdlog::error("ButtonPrompts: {} tick hook at {:08X} FAILED", names[i], reinterpret_cast<uintptr_t>(ticks[i].get_first(0)));
    }
}

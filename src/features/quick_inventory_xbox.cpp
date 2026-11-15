#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "sdl_controller.hpp"

#include <span>

// While the controller is in use, the quick inventory opens as the Xbox page (P_QuickInventory_New in hud_PC).
// The PC handler still builds the item lists and equips on release; only the page, its drawing and the navigation
// are replaced. A net session keeps the PC row: co-op replays every key on both machines, and the two layouts pick
// different items from the same keys.

constexpr bool bQuickInventoryXbox = true;

namespace
{
    constexpr size_t Slot_KeyDown        = 0x14 / sizeof(void*);
    constexpr size_t Slot_Show           = 0x3C / sizeof(void*);
    constexpr size_t Slot_IsShown        = 0x40 / sizeof(void*);
    constexpr size_t Slot_Update         = 0x48 / sizeof(void*);
    constexpr size_t Slot_Navigate       = 0x54 / sizeof(void*);
    constexpr size_t QuickInventorySlots = 22;
    constexpr size_t Slot_Tick           = 0x14 / sizeof(void*);   // in the page-listener vtable

    // Quick inventory handler
    constexpr ptrdiff_t Handler_ButtonListener = 0x04;   // reference counted, count at +4
    constexpr ptrdiff_t Handler_PageListener   = 0x0C;   // reference counted, count at +4
    constexpr ptrdiff_t Listener_References    = 0x04;
    constexpr ptrdiff_t Handler_Menus       = 0x10;
    constexpr ptrdiff_t Handler_Package     = 0x14;
    constexpr ptrdiff_t Handler_Page        = 0x18;
    constexpr ptrdiff_t Handler_Selected    = 0x20;   // item equipped on release
    constexpr ptrdiff_t Handler_HeldTime    = 0x2C;   // float, seconds the button has been held
    constexpr ptrdiff_t Handler_NameLabel   = 0x34;   // L_SelectedItemName child
    constexpr ptrdiff_t Handler_Items       = 0x58;   // item array, count at +4
    constexpr ptrdiff_t Handler_Attachments = 0x64;   // the main gun's attachment array, count at +4
    constexpr ptrdiff_t Handler_Item        = 0x70;   // index into the items
    constexpr ptrdiff_t Handler_Attachment  = 0x74;   // index into the attachments
    constexpr ptrdiff_t Handler_OpenSounded = 0x29;   // bool
    constexpr ptrdiff_t Handler_Tick        = 0x08;   // the tick's this
    constexpr float     RevealDelay         = 0.15f;  // the stock tick's hold before the page shows

    constexpr ptrdiff_t Menus_Owner        = 0x04;
    constexpr ptrdiff_t Menus_Player       = 0x0C;   // byte
    constexpr ptrdiff_t Menus_EventHandled = 0x14;   // bool
    constexpr ptrdiff_t Owner_MoveSound    = 0x4C;
    constexpr ptrdiff_t Owner_OpenSound    = 0x50;
    constexpr ptrdiff_t Game_Players       = 0x64;
    constexpr ptrdiff_t Controller_Held    = 0x568;  // a tap can switch attachment only while these two match
    constexpr ptrdiff_t Controller_MainGun = 0x560;
    constexpr ptrdiff_t Gun_Attachment     = 0x558;
    constexpr ptrdiff_t Gun_Mounted        = 0x568;  // the handler offers attachments only while these two match
    constexpr ptrdiff_t Page_Id            = 0x14;
    constexpr ptrdiff_t Page_Flags         = 0x20;   // the stock tick reveals the page only while bit 1 is clear
    constexpr ptrdiff_t Child_Element      = 0x08;
    constexpr ptrdiff_t Child_Flags        = 0x18;   // bit 0 visible

    // The handler's directions, as its key handler passes them
    constexpr int Dir_Left  = 0;
    constexpr int Dir_Right = 1;
    constexpr int Dir_Up    = 2;
    constexpr int Dir_Down  = 3;

    constexpr int IK_DPadUp    = 0x97;   // IK_DPadUp, Down, Left, Right
    constexpr int IK_DPadRight = 0x9A;
    constexpr int DPadDirections[] = { Dir_Up, Dir_Down, Dir_Left, Dir_Right };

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

    constexpr uint32_t P_QuickInventory_New = Crc32("P_QuickInventory_New");
    constexpr uint32_t B_SlotCenter         = Crc32("B_SlotCenter");
    constexpr uint32_t B_SlotUp             = Crc32("B_SlotUp");
    constexpr uint32_t B_SlotDown           = Crc32("B_SlotDown");
    constexpr uint32_t B_SlotLeft           = Crc32("B_SlotLeft");
    constexpr uint32_t B_SlotRight          = Crc32("B_SlotRight");
    constexpr uint32_t arrows_top           = Crc32("arrows_top");
    constexpr uint32_t arrows_bottom        = Crc32("arrows_bottom");
    constexpr uint32_t L_SelectedItemName   = Crc32("L_SelectedItemName");
    constexpr uint32_t L_Switch             = Crc32("L_Switch");

    using KeyDown_t   = bool(__thiscall*)(void* self, void* unknown, int* event);
    using Show_t      = void(__thiscall*)(void* self, bool show);
    using Query_t     = bool(__thiscall*)(void* self);
    using Navigate_t  = bool(__thiscall*)(void* self, int direction);
    using FindPage_t  = uint8_t*(__thiscall*)(void* package, uint32_t id);
    using FindChild_t = uint8_t*(__thiscall*)(void* page, uint32_t id);
    using SetFocus_t  = void(__thiscall*)(void* page, void* child);
    using SetText_t   = void(__thiscall*)(void* element, const wchar_t* text);
    using Localize_t  = const wchar_t*(__cdecl*)(const wchar_t* section, const wchar_t* key, const wchar_t* package,
                                                 const wchar_t* language, int unknown, int optional);
    using SetSlot_t   = void(__thiscall*)(void* self, void* child, void* previous, void* vertical, void* item);
    using ShowName_t  = void(__thiscall*)(void* self, void* item);
    using AsMainGun_t = uint8_t*(__cdecl*)(void* item);
    using PlaySound_t = void(__thiscall*)(void* self, void* sound);
    using GetGame_t   = uint8_t*(__thiscall*)(void* owner);
    using FindPlayer_t = uint8_t*(__thiscall*)(void* players, int index);
    using CanSwitch_t = int(__thiscall*)(void* controller);
    using Listen_t    = void(__thiscall*)(void* page, void* listener);
    using Tick_t      = bool(__thiscall*)(void* self, void* page, float delta);
    using Reveal_t    = void(__thiscall*)(void* page, bool shown, int unknown);

    uintptr_t g_original[QuickInventorySlots]{};
    Tick_t    g_originalTick = nullptr;
    SafetyHookInline g_mouse[4]{};       // a page's mouse down, up, double click and move
    uint8_t*  g_stockPage = nullptr;      // the handler's own page, put back when the Xbox page closes
    bool      g_missingWarned = false;

    FindPage_t   g_findPage = nullptr;
    FindChild_t  g_findChild = nullptr;
    SetFocus_t   g_setFocus = nullptr;
    SetText_t    g_setText = nullptr;
    Localize_t   g_localize = nullptr;
    SetSlot_t    g_setSlot = nullptr;
    ShowName_t   g_showName = nullptr;
    AsMainGun_t  g_asMainGun = nullptr;
    PlaySound_t  g_playSound = nullptr;
    GetGame_t    g_getGame = nullptr;
    FindPlayer_t g_findPlayer = nullptr;
    CanSwitch_t  g_canSwitch = nullptr;
    Listen_t     g_listenButtons = nullptr;
    Listen_t     g_listenPage = nullptr;
    Reveal_t     g_reveal = nullptr;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    template <typename T>
    T Original(size_t slot)
    {
        return reinterpret_cast<T>(g_original[slot]);
    }

    std::span<uint8_t*> List(uint8_t* self, ptrdiff_t offset)
    {
        auto count = Field<int>(self, offset + 4);
        return { Field<uint8_t**>(self, offset), static_cast<size_t>(count > 0 ? count : 0) };
    }

    void Show(uint8_t* child, bool visible)
    {
        if (child)
            Field<uint8_t>(child, Child_Flags) = static_cast<uint8_t>((Field<uint8_t>(child, Child_Flags) & ~1) | (visible ? 1 : 0));
    }

    bool IsXboxPage(uint8_t* self)
    {
        auto page = Field<uint8_t*>(self, Handler_Page);
        return page && Field<uint32_t>(page, Page_Id) == P_QuickInventory_New;
    }

    // A page sends its keys and button events only to the listeners the handler gave it when it bound its own page
    void Listen(Listen_t listen, void* page, uint8_t* listener)
    {
        if (listener)
            ++Field<int>(listener, Listener_References);
        listen(page, listener);
    }

    bool IsNetSession()
    {
        constexpr ptrdiff_t Engine_bOnline = 0xA4, Engine_bMultiplayer = 0xA8, Engine_bRecordReplay = 0xB8;

        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto flag = [engine](ptrdiff_t offset) { return Field<int>(engine, offset) != 0; };
        return engine && ((flag(Engine_bMultiplayer) && flag(Engine_bOnline)) || flag(Engine_bRecordReplay));
    }

    // Up and down are offered only on the main gun, and only while it has an attachment to switch to
    bool OffersAttachments(uint8_t* item, size_t attachments)
    {
        auto gun = attachments > 1 ? g_asMainGun(item) : nullptr;
        return gun && Field<uint8_t*>(gun, Gun_Mounted) && Field<uint8_t*>(gun, Gun_Mounted) == Field<uint8_t*>(gun, Gun_Attachment);
    }

    void SetSlot(uint8_t* self, uint8_t* child, uint8_t* item)
    {
        if (!child)
            return;

        if (item)
            g_setSlot(self, child, nullptr, nullptr, item);
        else
            Show(child, false);
    }

    // What a tap of the quick inventory button does, as its release handler decides it
    bool TapSwitchesAttachment(uint8_t* self)
    {
        auto menus = Field<uint8_t*>(self, Handler_Menus);
        auto game = g_getGame(Field<void*>(menus, Menus_Owner));
        auto controller = game ? g_findPlayer(game + Game_Players, Field<uint8_t>(menus, Menus_Player)) : nullptr;
        return controller && Field<uint8_t*>(controller, Controller_Held) == Field<uint8_t*>(controller, Controller_MainGun) &&
            g_canSwitch(controller) != 0;
    }

    bool __fastcall Update(uint8_t* self, void*)
    {
        if (!IsXboxPage(self))
            return Original<Query_t>(Slot_Update)(self);

        auto page = Field<uint8_t*>(self, Handler_Page);
        auto items = List(self, Handler_Items);
        auto attachments = List(self, Handler_Attachments);
        const int item = Field<int>(self, Handler_Item);
        if (item < 0 || static_cast<size_t>(item) >= items.size())
            return false;

        const size_t count = items.size();
        auto center = g_findChild(page, B_SlotCenter);
        SetSlot(self, center, Field<uint8_t*>(self, Handler_Selected));
        SetSlot(self, g_findChild(page, B_SlotLeft), items[(item + count - 1) % count]);
        SetSlot(self, g_findChild(page, B_SlotRight), items[(item + 1) % count]);

        const bool vertical = OffersAttachments(items[item], attachments.size());
        const size_t mounts = attachments.size();
        const int attachment = Field<int>(self, Handler_Attachment);
        const size_t current = attachment >= 0 && static_cast<size_t>(attachment) < mounts ? attachment : 0;
        SetSlot(self, g_findChild(page, B_SlotUp), vertical ? attachments[(current + mounts - 1) % mounts] : nullptr);
        SetSlot(self, g_findChild(page, B_SlotDown), vertical ? attachments[(current + 1) % mounts] : nullptr);
        Show(g_findChild(page, arrows_top), vertical);
        Show(g_findChild(page, arrows_bottom), vertical);

        if (center)
            g_setFocus(page, center);

        // The handler writes the name into whichever label it holds
        auto stockLabel = Field<uint8_t*>(self, Handler_NameLabel);
        Field<uint8_t*>(self, Handler_NameLabel) = g_findChild(page, L_SelectedItemName);
        g_showName(self, Field<uint8_t*>(self, Handler_Selected));
        Field<uint8_t*>(self, Handler_NameLabel) = stockLabel;
        return true;
    }

    bool __fastcall Navigate(uint8_t* self, void*, int direction)
    {
        if (!IsXboxPage(self))
            return Original<Navigate_t>(Slot_Navigate)(self, direction);

        auto items = List(self, Handler_Items);
        auto attachments = List(self, Handler_Attachments);
        const int item = Field<int>(self, Handler_Item);
        if (item < 0 || static_cast<size_t>(item) >= items.size())
            return true;

        if (direction == Dir_Left || direction == Dir_Right)
        {
            const size_t count = items.size();
            const size_t next = (item + (direction == Dir_Right ? 1 : count - 1)) % count;
            Field<int>(self, Handler_Item) = static_cast<int>(next);
            Field<int>(self, Handler_Attachment) = 0;
            Field<uint8_t*>(self, Handler_Selected) = items[next];
        }
        else if (direction == Dir_Up || direction == Dir_Down)
        {
            if (!OffersAttachments(items[item], attachments.size()))
                return true;

            const size_t mounts = attachments.size();
            const int attachment = Field<int>(self, Handler_Attachment);
            const size_t current = attachment >= 0 && static_cast<size_t>(attachment) < mounts ? attachment : 0;
            const size_t next = (current + (direction == Dir_Down ? 1 : mounts - 1)) % mounts;
            Field<int>(self, Handler_Attachment) = static_cast<int>(next);
            Field<uint8_t*>(self, Handler_Selected) = attachments[next];
        }
        else
        {
            return false;
        }

        Update(self, nullptr);
        auto owner = Field<uint8_t*>(Field<uint8_t*>(self, Handler_Menus), Menus_Owner);
        g_playSound(self, Field<void*>(owner, Owner_MoveSound));
        return true;
    }

    // The PC row takes only the stick and the arrow keys; the Xbox page also takes the D-pad, as on Xbox
    bool __fastcall KeyDown(uint8_t* self, void*, void* unknown, int* event)
    {
        if (event && IsXboxPage(self) && *event >= IK_DPadUp && *event <= IK_DPadRight)
        {
            const bool handled = Navigate(self, nullptr, DPadDirections[*event - IK_DPadUp]);
            Field<bool>(Field<uint8_t*>(self, Handler_Menus), Menus_EventHandled) = handled;
            return handled;
        }

        return Original<KeyDown_t>(Slot_KeyDown)(self, unknown, event);
    }

    // The stock tick also gives the page the menu cursor and turns on the handler's mouse input, for the PC row;
    // the Xbox page is pad-only, so it only reveals the page and plays the opening sound
    bool __fastcall Tick(uint8_t* tick, void*, uint8_t* page, float delta)
    {
        auto self = tick - Handler_Tick;
        if (!IsXboxPage(self))
            return g_originalTick(tick, page, delta);

        auto xbox = Field<uint8_t*>(self, Handler_Page);
        if (Field<uint32_t>(page, Page_Id) != P_QuickInventory_New)
            return false;

        float& held = Field<float>(self, Handler_HeldTime);
        held += delta;
        if (held >= RevealDelay && !(Field<uint8_t>(xbox, Page_Flags) & 2))
        {
            g_reveal(xbox, true, 0);
            if (!Field<bool>(self, Handler_OpenSounded))
            {
                Field<bool>(self, Handler_OpenSounded) = true;
                auto owner = Field<uint8_t*>(Field<uint8_t*>(self, Handler_Menus), Menus_Owner);
                g_playSound(self, Field<void*>(owner, Owner_OpenSound));
            }
        }
        return true;
    }

    // Magma hit-tests the top page on every mouse event, and once when a page is pushed, whether or not it shows
    // a cursor; the Xbox page is pad-only, so its buttons are never hovered or clicked
    template <size_t Event>
    bool __fastcall PageMouse(uint8_t* page, void*, void* event)
    {
        if (Field<uint32_t>(page, Page_Id) == P_QuickInventory_New)
            return true;

        return g_mouse[Event].thiscall<bool>(page, event);
    }

    void __fastcall ShowPage(uint8_t* self, void*, bool show)
    {
        auto isShown = Original<Query_t>(Slot_IsShown);

        if (show && Field<void*>(self, Handler_Page) && !IsXboxPage(self) && !isShown(self) &&
            SDLController_InUse() && !IsNetSession())
        {
            auto package = Field<void*>(self, Handler_Package);
            auto xbox = package ? g_findPage(package, P_QuickInventory_New) : nullptr;
            if (xbox)
            {
                Listen(g_listenButtons, xbox, Field<uint8_t*>(self, Handler_ButtonListener));
                Listen(g_listenPage, xbox, Field<uint8_t*>(self, Handler_PageListener));
                g_stockPage = Field<uint8_t*>(self, Handler_Page);
                Field<uint8_t*>(self, Handler_Page) = xbox;
            }
            else if (!g_missingWarned)
            {
                g_missingWarned = true;
                spdlog::info("QuickInventoryXbox: hud_PC has no P_QuickInventory_New, the PC row is shown");
            }
        }

        Original<Show_t>(Slot_Show)(self, show);

        if (!IsXboxPage(self))
            return;

        if (!isShown(self))
        {
            Field<uint8_t*>(self, Handler_Page) = g_stockPage;
            return;
        }

        if (show)
        {
            const bool attachment = TapSwitchesAttachment(self);
            if (auto label = g_findChild(Field<uint8_t*>(self, Handler_Page), L_Switch))
                g_setText(Field<uint8_t*>(label, Child_Element), g_localize(L"HUD",
                    attachment ? L"SwitchAttach" : L"SwitchWeapon", L"Localization\\InGameMenus", nullptr, 0, 1));

            spdlog::info("QuickInventoryXbox: Xbox page shown, {} items, {} attachments, tap switches {}",
                List(self, Handler_Items).size(), List(self, Handler_Attachments).size(), attachment ? "attachment" : "weapon");
        }
    }
}

FEATURE(PreInit, QuickInventoryXbox)
{
    if (!bQuickInventoryXbox)
        return;

    struct Patch
    {
        size_t slot;
        void*  replacement;
    };

    const Patch patches[] = {
        { Slot_KeyDown,  reinterpret_cast<void*>(&KeyDown) },
        { Slot_Show,     reinterpret_cast<void*>(&ShowPage) },
        { Slot_Update,   reinterpret_cast<void*>(&Update) },
        { Slot_Navigate, reinterpret_cast<void*>(&Navigate) },
    };

    auto constructor = hook::pattern("33 C0 88 46 30 C7 06 ? ? ? ? C7 46 08 ? ? ? ? 89 46 40 89 46 44 89 46 48 89 46 4C 89 46 50 89 46 54");
    auto findPage    = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 14");
    auto setSlot     = hook::pattern("8B 44 24 10 55 56 8B 74 24 0C 8B 6E 08 57 50 8B F9 C7 45 44 00 00 00 00");
    auto showName    = hook::pattern("83 EC 24 53 8B D9 8B 43 20 56 50 8D 4C 24 0C 51 8B CB E8 ? ? ? ? 8B 53 20 52 E8 ? ? ? ? 8B F0 83 C4 04 85 F6 0F 84 97 00 00 00");
    auto playSound   = hook::pattern("56 57 8B F9 8B 77 10 8B 4E 04 85 C9 74 56 E8");
    auto release     = hook::pattern("56 8B F1 8B 46 10 33 C9 8A 48 0C 51 8B 48 04 E8 ? ? ? ? 8B 48 64 E8 ? ? ? ? 8B C8 85 C9 75 04 32 C0 5E C3");
    auto listen      = hook::pattern("FF 40 04 8B 4E 18 E8 ? ? ? ? 8B 46 0C 85 C0 51 8B CC 89 01 74 03 FF 40 04 8B 4E 18 E8 ? ? ? ? 8B CE E8 ? ? ? ? B0 01 88 46 30 5E C2 04 00");
    auto tapCheck    = hook::pattern("8B 91 68 05 00 00 3B 91 60 05 00 00 75 09 E8 ? ? ? ? 85 C0 75 14 8B CF E8 ? ? ? ? 5F B0 01 5E C3 52 8B CF E8");
    auto findChild   = hook::pattern("8B 41 08 8B 49 0C 3B C1 56 74 13 8B 54 24 08 90 8B 30 39 56 04");
    auto setFocus    = hook::pattern("56 57 8B F9 8B 4F 24 85 C9 74 05 8B 01");
    auto setText     = hook::pattern("56 57 8B 7C 24 0C 57 8B F1 E8 ? ? ? ? 83 C4 04 50 57 8D 4E 38");
    auto localize    = hook::pattern("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00");
    auto mouseDown   = hook::pattern("56 8B F1 8B 46 30 85 C0 57 8B 7C 24 0C 75 09 8D 47 04 50 E8 ? ? ? ? 85 C0 89 46 2C 74 4E 8B 48 08");
    auto mouseUp     = hook::pattern("53 56 8B F1 8B 46 30 33 DB 3B C3 57 74 34 8B 7C 24 10 8B 48 08 8B 11 57 50 FF 52 2C");
    auto mouseDouble = hook::pattern("53 8B 5C 24 08 56 57 8B F9 8B 77 30 85 F6 75 0F 8D 43 04 50 E8 ? ? ? ? 8B F0 85 F6 74 2A 8B 4E 08");
    auto mouseMove   = hook::pattern("56 57 8B F9 8B 47 30 85 C0 74 15 8B 74 24 0C 8B 48 08 8B 11 56 50 FF 52 34 5F B0 01 5E C2 04 00 53 8B 5C 24 10");
    auto tick        = hook::pattern("8B 54 24 04 56 8B F1 8B 4E 10 8B 41 14 39 42 14 75 5D D9 44 24 0C D8 46 24 D9 56 24 D8 1D ? ? ? ? DF E0 F6 C4 01 75 40 85 C9 74 3C F6 41 20 02 75 36 6A 00 6A 01 E8");
    if (constructor.size() != 1 || findPage.size() != 1 || setSlot.size() != 1 || showName.size() != 1 ||
        playSound.size() != 1 || release.size() != 1 || listen.size() != 1 || tapCheck.size() != 1 || findChild.size() != 1 ||
        setFocus.size() != 1 || setText.size() != 1 || localize.size() != 1 || tick.size() != 1 ||
        mouseDown.size() != 1 || mouseUp.size() != 1 || mouseDouble.size() != 1 || mouseMove.size() != 1)
    {
        spdlog::error("QuickInventoryXbox: pattern not found, not installed");
        return;
    }

    g_findPage   = reinterpret_cast<FindPage_t>(findPage.get_first(0));
    g_setSlot    = reinterpret_cast<SetSlot_t>(setSlot.get_first(0));
    g_showName   = reinterpret_cast<ShowName_t>(showName.get_first(0));
    g_asMainGun  = reinterpret_cast<AsMainGun_t>(injector::GetBranchDestination(showName.get_first(0x1B)).as_int());
    g_playSound  = reinterpret_cast<PlaySound_t>(playSound.get_first(0));
    g_getGame    = reinterpret_cast<GetGame_t>(injector::GetBranchDestination(release.get_first(0x0F)).as_int());
    g_findPlayer = reinterpret_cast<FindPlayer_t>(injector::GetBranchDestination(release.get_first(0x17)).as_int());
    g_canSwitch  = reinterpret_cast<CanSwitch_t>(injector::GetBranchDestination(tapCheck.get_first(0x0E)).as_int());
    g_listenButtons = reinterpret_cast<Listen_t>(injector::GetBranchDestination(listen.get_first(0x06)).as_int());
    g_listenPage    = reinterpret_cast<Listen_t>(injector::GetBranchDestination(listen.get_first(0x1D)).as_int());
    g_findChild  = reinterpret_cast<FindChild_t>(findChild.get_first(0));
    g_setFocus   = reinterpret_cast<SetFocus_t>(setFocus.get_first(0));
    g_setText    = reinterpret_cast<SetText_t>(setText.get_first(0));
    g_localize   = reinterpret_cast<Localize_t>(localize.get_first(0));
    g_reveal     = reinterpret_cast<Reveal_t>(injector::GetBranchDestination(tick.get_first(0x37)).as_int());

    auto vtable = *constructor.get_first<uintptr_t*>(7);
    auto tickVtable = *constructor.get_first<uintptr_t*>(14);

    if (tickVtable[Slot_Tick] != reinterpret_cast<uintptr_t>(tick.get_first(0)))
    {
        spdlog::error("QuickInventoryXbox: tick slot is {:08X}, not the stock tick; not installed", tickVtable[Slot_Tick]);
        return;
    }

    for (const auto& patch : patches)
    {
        if (!scct::IsExeCode(vtable[patch.slot]))
        {
            spdlog::error("QuickInventoryXbox: quick inventory vtable slot {} is {:08X}, not the exe's code; not installed",
                patch.slot, vtable[patch.slot]);
            return;
        }
    }

    DWORD previous = 0;
    if (!VirtualProtect(vtable, QuickInventorySlots * sizeof(uintptr_t), PAGE_READWRITE, &previous))
    {
        spdlog::error("QuickInventoryXbox: VirtualProtect on the quick inventory vtable failed ({})", GetLastError());
        return;
    }

    std::copy_n(vtable, QuickInventorySlots, g_original);
    for (const auto& patch : patches)
        vtable[patch.slot] = reinterpret_cast<uintptr_t>(patch.replacement);

    VirtualProtect(vtable, QuickInventorySlots * sizeof(uintptr_t), previous, &previous);

    g_originalTick = reinterpret_cast<Tick_t>(tickVtable[Slot_Tick]);
    injector::WriteMemory<uintptr_t>(&tickVtable[Slot_Tick], reinterpret_cast<uintptr_t>(&Tick), true);

    g_mouse[0] = safetyhook::create_inline(mouseDown.get_first(0), reinterpret_cast<void*>(&PageMouse<0>));
    g_mouse[1] = safetyhook::create_inline(mouseUp.get_first(0), reinterpret_cast<void*>(&PageMouse<1>));
    g_mouse[2] = safetyhook::create_inline(mouseDouble.get_first(0), reinterpret_cast<void*>(&PageMouse<2>));
    g_mouse[3] = safetyhook::create_inline(mouseMove.get_first(0), reinterpret_cast<void*>(&PageMouse<3>));
    if (!g_mouse[0] || !g_mouse[1] || !g_mouse[2] || !g_mouse[3])
        spdlog::error("QuickInventoryXbox: a page mouse hook failed, the mouse can still reach the Xbox page");

    spdlog::info("QuickInventoryXbox: quick inventory slots patched; the controller opens the Xbox page");
}

#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "widescreen_bink.hpp"
#include "widescreen_sides.hpp"

// The menu, credits and training movies are 640x480, which the movie draw stretches over the
// whole screen. At 16:9 or wider, "<name>_Widescreen.bik" beside the original is opened instead when it
// exists, the draw fits any other size to the screen at its own aspect.

static Config::Value bWidescreenBink("Display", "WidescreenMenus", false);

namespace
{
    constexpr ptrdiff_t Engine_Client    = 0x44;
    constexpr ptrdiff_t Client_Viewports = 0x2C;
    constexpr ptrdiff_t Viewport_SizeX   = 0x8C;
    constexpr ptrdiff_t Viewport_SizeY   = 0x90;

    constexpr uint32_t BinkFileHandle = 0x00800000;   // the name is a HANDLE

    constexpr ptrdiff_t Menus_MoviePlayer = 0xC8;
    constexpr ptrdiff_t Player_Name       = 0x10;     // FString
    constexpr ptrdiff_t Player_Attached   = 0x3C;     // Attach opens the movie only while this is 0
    constexpr ptrdiff_t PlayerCtor_VTable = 0x06;

    using Attach_t = void(__thiscall*)(void* player, void* page);

    Attach_t  g_attach       = nullptr;
    uintptr_t g_playerVTable = 0;
    bool      g_openedWide   = false;

    constexpr std::string_view Extension = ".bik";
    constexpr std::string_view Suffix    = "_Widescreen";
    constexpr std::string_view Movies[]  = { "back_menu_PC", "credits", "introteaser_PC", "training_" };

    SafetyHookInline g_binkOpen{};

    template <typename T>
    T At(const uint8_t* base, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(base + offset);
    }

    bool ViewportSize(int32_t& width, int32_t& height)
    {
        auto engine = static_cast<const uint8_t*>(scct::GEngine);
        if (!engine || !scct::IsReadable(engine + Engine_Client, sizeof(void*)))
            return false;

        auto client = At<const uint8_t*>(engine, Engine_Client);
        if (!client || !scct::IsReadable(client + Client_Viewports, sizeof(void*)))
            return false;

        auto viewports = At<const uint8_t* const*>(client, Client_Viewports);
        if (!viewports || !scct::IsReadable(viewports, sizeof(void*)))
            return false;

        auto viewport = viewports[0];
        if (!viewport || !scct::IsReadable(viewport + Viewport_SizeX, 2 * sizeof(int32_t)))
            return false;

        width  = At<int32_t>(viewport, Viewport_SizeX);
        height = At<int32_t>(viewport, Viewport_SizeY);
        return width > 0 && height > 0;
    }

    bool IsWide(int32_t& width, int32_t& height)
    {
        return ViewportSize(width, height) && int64_t(width) * 9 >= int64_t(height) * 16;
    }

    bool HasWidescreenVersion(std::string_view path)
    {
        auto slash = path.find_last_of("\\/");
        auto file  = slash == std::string_view::npos ? path : path.substr(slash + 1);
        if (file.size() <= Extension.size() ||
            _strnicmp(file.data() + file.size() - Extension.size(), Extension.data(), Extension.size()) != 0)
            return false;

        return std::any_of(std::begin(Movies), std::end(Movies), [&](std::string_view movie)
            { return file.size() > movie.size() && _strnicmp(file.data(), movie.data(), movie.size()) == 0; });
    }

    void* __stdcall BinkOpen_Hook(const char* name, uint32_t flags)
    {
        WidescreenSides_Opened(nullptr, nullptr);
        if (!name || (flags & BinkFileHandle) || !HasWidescreenVersion(name))
            return g_binkOpen.stdcall<void*>(name, flags);

        int32_t width = 0, height = 0;
        g_openedWide = bWidescreenBink && IsWide(width, height);
        if (!bWidescreenBink)
            return g_binkOpen.stdcall<void*>(name, flags);
        // Narrower than 16:9 the original still gets the sides, WidescreenSides decides each frame whether it is wider than 4:3
        if (!g_openedWide)
        {
            spdlog::info("WidescreenBink: {}x{} is narrower than 16:9, playing {}", width, height, name);
            auto bink = g_binkOpen.stdcall<void*>(name, flags);
            WidescreenSides_Opened(name, bink);
            return bink;
        }

        std::string widescreen(name);
        widescreen.insert(widescreen.size() - Extension.size(), Suffix);

        if (GetFileAttributesA(widescreen.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            if (auto bink = g_binkOpen.stdcall<void*>(widescreen.c_str(), flags))
            {
                spdlog::info("WidescreenBink: {}x{}, playing {}", width, height, widescreen);
                return bink;
            }
            spdlog::error("WidescreenBink: {} would not open, playing {}", widescreen, name);
        }
        else
        {
            spdlog::info("WidescreenBink: no {}, playing {}", widescreen, name);
        }

        auto bink = g_binkOpen.stdcall<void*>(name, flags);
        WidescreenSides_Opened(name, bink);
        return bink;
    }
}

bool WidescreenBink_Enabled()
{
    return bWidescreenBink;
}

void WidescreenBink_Set(bool enabled)
{
    bWidescreenBink.value = enabled ? 1.0f : 0.0f;
    Config::Write(bWidescreenBink);
    spdlog::info("WidescreenBink: {} from the next movie", enabled ? "on" : "off");
}

void WidescreenBink_Reopen(void* menus, void* page)
{
    auto owner = static_cast<uint8_t*>(menus);
    if (!g_attach || !owner || !page || !scct::IsReadable(owner + Menus_MoviePlayer, sizeof(void*)))
        return;

    auto player = At<uint8_t*>(owner, Menus_MoviePlayer);
    if (!player || !scct::IsReadable(player, Player_Attached + sizeof(int32_t)) || At<uintptr_t>(player, 0) != g_playerVTable)
    {
        spdlog::error("WidescreenBink: no menu movie player at {}+{:X}, movie not reopened", menus, Menus_MoviePlayer);
        return;
    }

    auto name  = At<const wchar_t*>(player, Player_Name);
    auto count = At<int32_t>(player, Player_Name + sizeof(void*));
    if (!name || count <= 1 || !scct::IsReadable(name, count * sizeof(wchar_t)))
        return;

    std::string file;
    for (int32_t i = 0; i + 1 < count; ++i)
        file += static_cast<char>(name[i]);
    if (!HasWidescreenVersion(file))
        return;

    spdlog::info("WidescreenBink: reopening {}", file);
    *reinterpret_cast<int32_t*>(player + Player_Attached) = 0;
    g_attach(player, page);
}

void WidescreenBink_Recheck(void* menus, void* page)
{
    int32_t width = 0, height = 0;
    if ((bWidescreenBink && IsWide(width, height)) != g_openedWide)
        WidescreenBink_Reopen(menus, page);
}

// Installed whatever the setting, since the Enhanced page can turn it on in game
FEATURE(PreInit, WidescreenBink)
{
    auto bink = GetModuleHandleW(L"binkw32.dll");
    auto binkOpen = bink ? GetProcAddress(bink, "_BinkOpen@8") : nullptr;
    if (!binkOpen)
    {
        spdlog::error("WidescreenBink: binkw32.dll BinkOpen not found, not installed");
        return;
    }

    g_binkOpen = safetyhook::create_inline(reinterpret_cast<void*>(binkOpen), reinterpret_cast<void*>(&BinkOpen_Hook));
    if (!g_binkOpen)
    {
        spdlog::error("WidescreenBink: hook failed to install");
        return;
    }

    auto attach     = hook::pattern("51 56 8B F1 8B 46 3C 85 C0 0F 85 ? ? ? ? 55 8D 6E 20 66 C7 45 00 00 00 66 C7 46 22 00 00");
    auto playerCtor = hook::pattern("C6 46 08 01 C7 06 ? ? ? ? 57 33 FF 89 7E 04 89 7E 0C");
    if (attach.size() == 1 && playerCtor.size() == 1)
    {
        g_attach       = reinterpret_cast<Attach_t>(attach.get_first(0));
        g_playerVTable = *playerCtor.get_first<uintptr_t>(PlayerCtor_VTable);
    }
    else
    {
        spdlog::error("WidescreenBink: attach {} / player {} pattern not found, the menu movie changes on its next open only",
            attach.size(), playerCtor.size());
    }

    spdlog::info("WidescreenBink: installed, {}", bWidescreenBink ? "on" : "off");
}

#include "stdafx.h"
#include "game_ui.hpp"
#include "game_ui_inventory.hpp"
#include "game_ui_composite.hpp"
#include "raw_input.hpp"
#include "display_mode.hpp"
#include "elite_difficulty.hpp"
#include "scct_globals.hpp"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <thread>
#include <array>
#include <utility>

namespace GameUI
{
    using namespace ee::gameui;
    using ee::sim::ensure;

    void PrepareDepth(SafetyHookContext&);
    void SelectCamera(SafetyHookContext&);
    void SelectWorld(SafetyHookContext&);
    void WorldDrawn(SafetyHookContext&);
    bool SaveMenuLoad();
    bool Capture(uint8_t*, uint8_t*, bool);
    void PublishSaveProgress(Producer&, float);
    void SendLayer(Producer&, uint8_t*, uint8_t*, bool);
    void Media(Producer&, uint64_t, std::string, std::string, std::vector<std::string>);
    namespace
    {
        Producer* game = nullptr;
        SafetyHookMid begin, package, actors, menus, loaded;
        SafetyHookInline loadSave, done, present;
        SafetyHookMid depth, camera, worldGate, worldDrawn;
        uint8_t* pendingLoadout = nullptr;
        uint8_t* loadoutPage = nullptr;
        uint8_t* loadingPage = nullptr;
        uint8_t* top = nullptr;
        using Localize = const wchar_t*(__cdecl*)(const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, int, int);
        Localize localize;
        using GetOption = const wchar_t*(__thiscall*)(void*, const wchar_t*, const wchar_t*);
        GetOption option;
        using AcceptPage = void(__thiscall*)(void*);
        AcceptPage acceptPage, refreshPage;
        using Controller = uint8_t*(__thiscall*)(void*, int);
        Controller controllerFor;
        uint8_t playerIndex = 0;
        bool trace = false;
        ULONGLONG nextTrace = 0;
        bool playing = false;
        bool inventoryApplied = false;
        const uint32_t* pressKey;
        uint8_t* page = nullptr;
        std::wstring mission;
        std::vector<uint32_t> offered;
        ULONGLONG started = 0, finished = 0, confirmed = 0;
        bool releasing = false;
        bool sentKey = false;
        bool preload = false;
        bool restoringSave = false;
        bool saveLoaded = false;
        uint8_t* pendingScreen = nullptr;

        template<class T> T& Field(uint8_t* object, size_t offset)
        {
            return *reinterpret_cast<T*>(object + offset);
        }

        uint8_t* Viewport(uint8_t* engine)
        {
            auto client = Field<uint8_t*>(engine, 0x44);
            if (!client || Field<int>(client, 0x30) < 1) return nullptr;
            return *Field<uint8_t**>(client, 0x2c);
        }

        HWND Window(uint8_t* engine)
        {
            auto view = Viewport(engine);
            auto window = view ? Field<uint8_t*>(view, 0x1f0) : nullptr;
            return window ? Field<HWND>(window, 4) : nullptr;
        }

        // The solo page resolves its player by index through the viewport's player list.
        uint8_t* Manager(uint8_t* view)
        {
            auto players = view ? Field<void*>(view, 0x64) : nullptr;
            auto controller = players ? controllerFor(players, playerIndex) : nullptr;
            return controller ? Field<uint8_t*>(controller, 0x5c0) : nullptr;
        }

        std::string Text(const wchar_t* group, const wchar_t* key, const wchar_t* package)
        {
            auto wide = localize(group, key, package, nullptr, 0, 1);
            if (!wide || !*wide) return {};
            int size = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
            if (size <= 1) return {};
            std::string result(size, 0);
            WideCharToMultiByte(CP_UTF8, 0, wide, -1, result.data(), size, nullptr, nullptr);
            result.pop_back();
            return result;
        }

        std::string Lower(const std::wstring& key)
        {
            std::string result;
            for (auto c : key)
            {
                if (c > 127 || (!iswalnum(c) && c != '_')) return {};
                result += char(towlower(c));
            }
            return result;
        }

        void Content(const std::wstring& ini)
        {
            auto packageName = Setting(ini, L"General", L"LocalizationFile");
            auto icon = Lower(Setting(ini, L"General", L"MapIcon"));
            game->text(EE_UI_TEXT_TITLE, 0, Text(L"GENERAL", L"MapName", packageName.c_str()));
            std::vector<std::string> people;
            for (unsigned i = 0; i < 5; ++i)
            {
                auto name = Setting(ini, L"BRIEFING", std::format(L"PersoName[{}]", i));
                if (name.empty()) break;
                auto story = Text(L"GENERAL", (L"Briefing_" + name).c_str(), packageName.c_str());
                auto split = story.find(" - ");
                game->text(EE_UI_TEXT_PERSON_NAME, i, split == story.npos ? Lower(name) : story.substr(0, split));
                game->text(EE_UI_TEXT_PERSON_DETAIL, i, split == story.npos ? story : story.substr(split + 3));
                people.push_back(Lower(name));
            }
            for (unsigned i = 0; i < offered.size(); ++i)
            {
                auto key = std::format(L"LoadOutType[{}]", offered[i]);
                game->text(EE_UI_TEXT_LOADOUT_LABEL, i, Text(L"LOADOUT", key.c_str(), L"Localization\\PreGameMenus"));
                auto detail = InventoryDetail(ini, offered[i], [](const wchar_t* item) {
                    return Text(item, L"Name", L"Localization\\Equipments");
                });
                game->text(EE_UI_TEXT_LOADOUT_DETAIL, i, detail);
            }
            game->loadout(offered, offered.front());
            std::thread(Media, std::ref(*game), game->activeLoad(), Lower(mission), icon, people).detach();
        }

        void ResetLoad()
        {
            if (game)
            {
                game->scene(EE_UI_SURFACE_NONE, 0);
                game->abort(EE_UI_ABORT_FALLBACK);
            }
            page = pendingLoadout = loadoutPage = loadingPage = nullptr;
            top = pendingScreen = nullptr;
            started = confirmed = finished = 0;
            inventoryApplied = playing = releasing = false;
            sentKey = saveLoaded = false;
            preload = false;
            mission.clear();
            offered.clear();
        }

        struct SaveRestore
        {
            const bool previous = std::exchange(restoringSave, true);
            ~SaveRestore() { restoringSave = previous; }
        };

        int __fastcall LoadSave(uint8_t* engine, void*, const wchar_t* filename)
        {
            // Quickload and the save menu both enter LoadGame, even for an in-place restore.
            const SaveRestore restore;
            ResetLoad();
            if (trace) spdlog::info("GameUI: restoring save");
            const auto result = loadSave.thiscall<int>(engine, filename);
            saveLoaded = result != 0 && game && game->linked();
            if (trace) spdlog::info("GameUI: save restore finished {}", result);
            return result;
        }

        void Begin(SafetyHookContext& ctx)
        {
            if (trace) spdlog::info("GameUI: load event connected {}", game && game->linked());
            ResetLoad();
            if (!game || !game->linked()) return;
            auto engine = reinterpret_cast<uint8_t*>(ctx.ebx);
            auto url = *reinterpret_cast<void**>(ctx.ebp + 8);
            const bool saved = restoringSave || SaveMenuLoad() || (url && option(url, L"load", nullptr));
            if (trace && engine && ctx.eax)
                spdlog::info("GameUI: load map {} net {} save {}", Lower(reinterpret_cast<const wchar_t*>(ctx.eax)),
                    Field<int>(engine, 0xa8), saved);
            if (saved || !ctx.eax || !engine || Field<int>(engine, 0xa8) || wcsstr(GetCommandLineW(), L"-playtimedemo")) return;
            try
            {
                mission = reinterpret_cast<const wchar_t*>(ctx.eax);
                auto name = Lower(mission);
                if (name.empty() || name.size() >= EE_UI_MAP_NAME) return;
                auto ini = std::filesystem::absolute(L"Enhanced\\Data\\Maps\\" + mission + L".ini").wstring();
                if (!std::filesystem::exists(ini))
                    ini = std::filesystem::absolute(L"..\\Data\\Maps\\" + mission + L".ini").wstring();
                if (!HasBriefing(ini))
                {
                    if (trace) spdlog::info("GameUI: native start without presenter briefing for {}", name);
                    return;
                }
                wchar_t probe[4];
                for (uint32_t i = 0; i < std::size(InventorySections); ++i)
                    if (GetPrivateProfileSectionW(InventorySections[i], probe, std::size(probe), ini.c_str())) offered.push_back(i);
                if (offered.empty()) return;
                auto window = Window(engine);
                preload = !window;
                auto mode = DisplayMode_Current();
                if (!window)
                {
                    if (wcsstr(GetCommandLineW(), L"-windowed")) mode = EE_UI_DISPLAY_WINDOWED;
                    if (wcsstr(GetCommandLineW(), L"-borderless")) mode = EE_UI_DISPLAY_BORDERLESS;
                    MONITORINFO info{sizeof info};
                    GetMonitorInfoW(MonitorFromPoint({}, MONITOR_DEFAULTTOPRIMARY), &info);
                    game->display({uint32_t(mode), 1024, 768, info.rcMonitor});
                }
                game->window(window, mode == 0, mode == 1);
                if (!game->beginLoad(name, EE_UI_LOAD_SOLO | EE_UI_LOAD_BRIEFING | EE_UI_LOAD_VIDEO | EE_UI_LOAD_LOADOUT | EE_UI_LOAD_PRELOAD)) return;
                started = GetTickCount64();
                spdlog::info("GameUI: begin {} at {} preload {} mode {} choices {}", name, started, preload, mode, offered.size());
                Content(ini);
            }
            catch (const std::exception& e)
            {
                game->abort(EE_UI_ABORT_FALLBACK);
                spdlog::warn("GameUI: {}", e.what());
            }
        }

        void Progress(unsigned step)
        {
            if (!game || !game->activeLoad()) return;
            game->progress(step / 5.f, step, 5);
            spdlog::info("GameUI: step {} at {}", step, GetTickCount64());
            if (step == 4)
            {
                finished = GetTickCount64();
                game->endLoad(true);
            }
        }

        void __fastcall Done(uint8_t* screen, void*, bool wait)
        {
            done.thiscall<void>(screen, wait);
            if (!game || !wait || sentKey || (!game->activeLoad() && !saveLoaded) || !screen[0x5d]) return;
            if (trace) spdlog::info("GameUI: loading prompt after save {}", saveLoaded);
            pendingScreen = screen;
            loadingPage = Field<uint8_t*>(screen, 4);
        }

        void AdvancePrompt()
        {
            auto screen = pendingScreen;
            if (!screen || (!saveLoaded && (!finished || !game->presenting()))) return;
            pendingScreen = nullptr;
            if (!screen[0x5d]) return;
            sentKey = true;
            saveLoaded = false;
            uint32_t event[] = {0, *pressKey, 0};
            using Key = bool(__thiscall*)(void*, void*, int);
            auto listener = screen + 8;
            (*reinterpret_cast<Key**>(listener))[6](listener, event, 0);
            spdlog::info("GameUI: loading key at {}", GetTickCount64());
        }

        void __fastcall Present(uint8_t* device, void*, uint8_t* viewport, int force)
        {
            if (game)
            {
                auto window = game->linked() && viewport ? Field<uint8_t*>(viewport, 0x1f0) : nullptr;
                if (window)
                    game->window(Field<HWND>(window, 4), DisplayMode_Current() == 0, DisplayMode_Current() == 1);
                SendLayer(*game, device, viewport, trace);
                // Exclusive fullscreen: the presenter's briefing reaches the screen only through this back buffer.
                LoadFrame(*game, Field<IDirect3DDevice9*>(device, 0x4d3c));
            }
            present.thiscall<void>(device, viewport, force);
            if (!game || !game->activeLoad()) return;
            if (releasing && playing)
            {
                releasing = false;
                game->handover();
                spdlog::info("GameUI: handover at {}", GetTickCount64());
                return;
            }
            Choice choice;
            auto now = GetTickCount64();
            auto decision = game->decide(choice);
            if (decision == Decision::Apply && page && !confirmed) confirmed = now;
            if ((!page && finished && now - finished > 5000) || (!finished && now - started > 60000) ||
                (confirmed && now - confirmed > 2000) || decision == Decision::Stock)
                Cancel();
        }
    }

    bool BeforeStack(uint8_t* stack)
    {
        if (!game || !scct::GEngine || !game->linked() || game->activeLoad()) return false;
        if (!(game->capabilities() & EE_UI_CAP_SEMANTIC)) return false;
        if (DisplayMode_Current() == 0 && !(game->capabilities() & EE_UI_CAP_COMPOSITE)) return false;
        return Capture(stack, Viewport(static_cast<uint8_t*>(scct::GEngine)), (game->capabilities() & EE_UI_CAP_GRAPHICS) != 0);
    }

    bool ProgressBar(float progress)
    {
        if (!game || !game->linked() || !(game->capabilities() & EE_UI_CAP_SEMANTIC)) return false;
        if (DisplayMode_Current() == 0 && !(game->capabilities() & EE_UI_CAP_COMPOSITE)) return false;
        if (!game->activeLoad()) PublishSaveProgress(*game, progress);
        return true;
    }

    bool Enabled()
    {
        return game && (game->capabilities() & EE_UI_CAP_SEMANTIC);
    }

    bool MenuActive()
    {
        return game && !game->activeLoad() && game->sceneShown() == EE_UI_SURFACE_MENU;
    }

    bool GraphicsActive()
    {
        return game && !game->activeLoad() && game->sceneShown() == EE_UI_SURFACE_GRAPHICS;
    }

    bool Presenting()
    {
        return game && game->presenting();
    }

    // The speaker our briefing shows, until the player's choice opens the loadout: then no voice is wanted.
    int Speaker()
    {
        return game && game->activeLoad() && !pendingLoadout && !releasing ? game->speaker() : -1;
    }

    bool WaitingForChoice()
    {
        return !restoringSave && game && game->activeLoad() && page;
    }

    void Playing()
    {
        if (!inventoryApplied) return;
        playing = true;
        if (!trace || GetTickCount64() < nextTrace || !game->linked()) return;
        nextTrace = GetTickCount64() + 1000;
        if (auto manager = Manager(Viewport(static_cast<uint8_t*>(scct::GEngine))))
            spdlog::info("GameUI: in-game manager loadout {} at {}", manager[0x84], GetTickCount64());
    }

    bool MenuTick(uint8_t* current)
    {
        if (!game || (!game->activeLoad() && !(saveLoaded && pendingScreen))) return false;
        bool stable = top == current;
        top = current;
        if (!top || !stable) return false;
        // The game queues a transition after LoadingDone. Dispatching inside it can leave
        // the loading page above the HUD. Advance only after the menu stack has ticked.
        if (pendingScreen && top == loadingPage)
        {
            AdvancePrompt();
            return sentKey;
        }
        if (pendingLoadout && top == loadoutPage && (current[0x20] & 2))
        {
            auto handler = pendingLoadout;
            pendingLoadout = nullptr;
            Accept(handler);
            return true;
        }
        return false;
    }

    void Cancel()
    {
        if (game) game->abort(EE_UI_ABORT_FALLBACK);
        page = pendingLoadout = nullptr;
    }

    void Opened(uint8_t* loadout)
    {
        if (!WaitingForChoice()) return;
        pendingLoadout = loadout;
        loadoutPage = Field<uint8_t*>(loadout, 0x2c);
        spdlog::info("GameUI: loadout opened");
    }

    void Briefing(uint8_t* briefing, bool show, void* map)
    {
        if (!game || !game->activeLoad() || releasing) return;
        auto name = map ? *static_cast<const wchar_t**>(map) : nullptr;
        if (!show || !name || _wcsicmp(name, mission.c_str()) || EliteDifficulty_IsElite())
        {
            game->abort(EE_UI_ABORT_FALLBACK);
            return;
        }
        page = briefing;
        spdlog::info("GameUI: briefing at {}", GetTickCount64());
    }

    bool Ready(uint8_t* briefing)
    {
        if (!game || !game->activeLoad() || page != briefing || top != Field<uint8_t*>(briefing, 0x20) || pendingLoadout || !finished || (!sentKey && !preload) || releasing) return false;
        Choice choice;
        return game->decide(choice) == Decision::Apply;
    }

    void Accept(uint8_t* loadout)
    {
        if (!WaitingForChoice()) return;
        Choice choice;
        auto menusObject = Field<uint8_t*>(loadout, 0x10);
        if (!menusObject || Field<int>(menusObject, 0x18) != 1 || game->decide(choice) != Decision::Apply ||
            std::find(offered.begin(), offered.end(), choice.loadout) == offered.end() || EliteDifficulty_IsElite())
        {
            game->abort(EE_UI_ABORT_FALLBACK);
            return;
        }
        playerIndex = menusObject[0x0c];
        auto engine = static_cast<uint8_t*>(scct::GEngine);
        auto manager = engine ? Manager(Viewport(engine)) : nullptr;
        auto owner = manager ? Field<uint8_t*>(manager, 0x28) : nullptr;
        if (!owner || !Field<void*>(owner, 0x4a0))
        {
            game->abort(EE_UI_ABORT_FALLBACK);
            return;
        }

        // Accept alone closes the menu. A stock row change rebuilds the inventory first.
        if (Field<int>(loadout, 0x28) != int(choice.loadout))
        {
            Field<int>(loadout, 0x28) = choice.loadout;
            refreshPage(loadout);
        }
        if (manager[0x84] != choice.loadout)
        {
            game->abort(EE_UI_ABORT_FALLBACK);
            return;
        }
        inventoryApplied = true;
        releasing = true;
        playing = false;
        nextTrace = 0;
        acceptPage(loadout);
        spdlog::info("GameUI: accepted {} at {}", choice.loadout, GetTickCount64());
    }

    void Install(const std::string& channel, bool diagnostics)
    {
        auto site = [](const char* bytes)
        {
            auto match = hook::pattern(bytes);
            ensure(match.size() == 1, "Game UI pattern missing or ambiguous");
            return match.get_first<uint8_t>();
        };
        auto first = site("50 8D 8C 24 94 0A 00 00 68 ? ? ? ? 51 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 44 24 2C");
        auto restore = site("81 EC 3C 08 00 00 A1 ? ? ? ? 53 55 8B E9 8B 0D ? ? ? ? 56 89 84 24 44 08 00 00");
        auto world = site("68 ? ? ? ? 56 52 E8 ? ? ? ? 89 83 7C 01 00 00 8B 0D ? ? ? ? 8B 01 83 C4 18");
        auto setup = site("68 ? ? ? ? 8B CE 89 38 E8 ? ? ? ? 6A 00 68 ? ? ? ? 8B CE 8B F8 E8");
        auto ui = site("68 ? ? ? ? 89 7C 24 24 8B 01 68 ? ? ? ? FF 10 8B 0D ? ? ? ? 6A 00 8D 54 24 14");
        auto last = site("50 8D 94 24 94 0A 00 00 68 ? ? ? ? 52 E8 ? ? ? ? 8B 0D ? ? ? ? 8B 54 24 40");
        auto find = site("8B 4D 08 6A 00 68 ? ? ? ? E8 ? ? ? ? 85 C0 0F 85 ? ? ? ? 8B BB 7C 01 00 00");
        option = reinterpret_cast<GetOption>(injector::GetBranchDestination(find + 10).as_int());
        localize = reinterpret_cast<Localize>(site("81 EC 04 02 00 00 A1 ? ? ? ? 89 84 24 00 02 00 00 A1 ? ? ? ? 56 8B F0 81 E6 FF 00 00 00"));
        auto refresh = site("56 8B F1 8B 46 10 33 C9 8A 48 0C 57 51 8B 48 04 E8 ? ? ? ? 8B 48 64 E8 ? ? ? ? 8B F8 85 FF 74 22 8B 8F C0 05 00 00");
        controllerFor = reinterpret_cast<Controller>(injector::GetBranchDestination(refresh + 0x18).as_int());
        refreshPage = reinterpret_cast<AcceptPage>(refresh);
        acceptPage = reinterpret_cast<AcceptPage>(site("56 8B F1 57 8B BE 80 00 00 00 8D 4E 1C 51 E8 ? ? ? ? 8B 4E 10 68 ? ? ? ? 89 BE 80"));
        auto key = site("8B 44 24 04 8B 40 04 56 8B F1 3B 05 ? ? ? ? 75 2E 8A 46 55 84 C0 74 21 8B 0D ? ? ? ? 8B 11 6A 00 6A 19 FF 52 14 8B 46 FC 8B 4E 10 6A 00 6A 01 6A 00 50 E8 ? ? ? ? B0 01 5E C2 08 00 32 C0 5E C2 08 00 CC CC CC CC CC CC CC CC CC CC 8B 44 24 04");
        pressKey = *reinterpret_cast<const uint32_t**>(key + 12);
        auto screenDone = site("53 8A 5C 24 08 84 DB 56 6A 01 8B F1 68 ? ? ? ? 74 16 A1 ? ? ? ? 8B 4E 04");
        auto ctor = site("C7 06 ? ? ? ? C7 46 28 ? ? ? ? C7 86 EC 40 00 00 01 00 00 00");
        auto frame = (*reinterpret_cast<void***>(ctor + 2))[60];
        auto producer = std::make_unique<Producer>(ProducerConfig{{channel.begin(), channel.end()}, 3, 6, 921600});
        auto clear = site("8B 56 58 8B 82 88 00 00 00 8B 96 90 00 00 00 8B 8E 90 01 00 00 52");
        auto canvas = site("39 A8 88 00 00 00 75 43 8B 4E 5C 3B CD 74 1D E8");
        auto scene = site("8B 4E 04 8B 51 30 F6 82 98 03 00 00 10 74 0F 8B 0D");
        auto drawn = site("55 6A 01 57 8B CE E8 ? ? ? ? 8B 0D ? ? ? ? 3B EB 5D 0F 85");
        depth = safetyhook::create_mid(clear + 9, PrepareDepth);
        camera = safetyhook::create_mid(canvas + 6, SelectCamera);
        worldGate = safetyhook::create_mid(scene + 13, SelectWorld);
        if (diagnostics) worldDrawn = safetyhook::create_mid(drawn + 11, WorldDrawn);
        ensure(depth && camera && worldGate && (!diagnostics || worldDrawn), "Game UI camera hook failed");
        loadSave = safetyhook::create_inline(restore, LoadSave);
        begin = safetyhook::create_mid(first, Begin);
        package = safetyhook::create_mid(world, [](SafetyHookContext&){ Progress(1); });
        actors = safetyhook::create_mid(setup, [](SafetyHookContext&){ Progress(2); });
        menus = safetyhook::create_mid(ui, [](SafetyHookContext&){ Progress(3); });
        loaded = safetyhook::create_mid(last, [](SafetyHookContext&){ Progress(4); });
        done = safetyhook::create_inline(screenDone, Done);
        present = safetyhook::create_inline(frame, Present);
        ensure(loadSave && begin && package && actors && menus && loaded && done && present, "Game UI hook failed");
        producer->start();
        trace = diagnostics;
        game = producer.release();
        GameInput::SetUiTap([](HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
            return game && LoadInput(*game, window, message, wParam, lParam);
        });
        spdlog::info("GameUI: presenter enabled");
    }
}

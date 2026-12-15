#include "stdafx.h"
#include "common.hpp"
#include "ue_reflect.hpp"
#include <fstream>
#include "scct_globals.hpp"
#include "editor_launch.hpp"
#include "editor_command_file.hpp"
#include "scctedit/ee_scctedit_transport.hpp"

#include <atomic>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>

// The live link with the engine editor (engine docs/scctedit.md). The engine editor starts this game process as
// SCCTEd with -editor -eelink=<channel> and keeps it hidden: SCCTEd's main frame and viewports stay out of sight, its
// tool windows are docked in the engine editor, and the engine renderer shows the level.
//
// - A worker thread waits for the editor, creates the channel (the backend side of ee_scctedit_protocol.h), sends
//   heartbeats and reports SCCTEd's modal message boxes, and posts a tick message to the main frame every 50 ms.
// - The tick runs on SCCTEd's UI thread: it applies the engine editor's commands, moves, selection and camera, and
//   reports what changed in the level (actors by name, selection, the perspective viewport's camera, tool windows).
// - Actor state is read and written through the engine's own reflection: UProperty offsets are looked up by name on
//   the Actor class, as the game bridge does.

namespace
{
    using Object = uint8_t*;
    using namespace ee::sced;

    // UObject and UField layout of the game's engine (UE2)
    constexpr size_t ObjectOuter = 0x18, ObjectName = 0x20, ObjectClass = 0x24;
    constexpr size_t FieldSuper = 0x28, FieldNext = 0x2C, StructChildren = 0x48;
    constexpr size_t PropertyOffset = 0x44, BoolMask = 0x54;
    // ULevel's actor array and UEngine::Client, UClient's viewports and UViewport::Actor
    constexpr size_t LevelActors = 0x28, EngineClient = 0x44, ClientViewports = 0x2C, ViewportActor = 0x30;
    // UE2's orthographic and browser viewport modes (ERenderType)
    constexpr int RenderOrthXY = 13;
    constexpr uint32_t TickMs = 50, CameraMs = 100, LevelMs = 100;

    template <class T> T Field(const void* object, size_t offset)
    {
        T value{};
        auto at = static_cast<const uint8_t*>(object) + offset;
        if (object && scct::IsReadable(at, sizeof value))
            std::memcpy(&value, at, sizeof value);
        return value;
    }

    // A read from an object already checked readable over the offset
    template <class T> T Raw(const void* object, size_t offset)
    {
        T value{};
        std::memcpy(&value, static_cast<const uint8_t*>(object) + offset, sizeof value);
        return value;
    }

    template <class T> bool Store(void* object, size_t offset, const T& value)
    {
        auto at = static_cast<uint8_t*>(object) + offset;
        if (!object || !offset || !scct::IsReadable(at, sizeof value))
            return false;
        std::memcpy(at, &value, sizeof value);
        return true;
    }

    const char* NameOf(const void* object)
    {
        auto name = object ? scct::NameAnsi(Field<int32_t>(object, ObjectName)) : nullptr;
        return name ? name : "";
    }

    Object ClassOf(const void* object) { return Field<Object>(object, ObjectClass); }

    // Package.Group.Name
    std::string PathOf(const void* object)
    {
        std::vector<std::string> parts;
        for (int i = 0; object && i < 16; ++i, object = Field<Object>(object, ObjectOuter))
            parts.emplace_back(NameOf(object));
        std::string path;
        for (auto it = parts.rbegin(); it != parts.rend(); ++it)
            path += (path.empty() ? "" : ".") + *it;
        return path;
    }

    struct Property
    {
        size_t offset = 0;
        uint32_t mask = 0;
        explicit operator bool() const { return offset != 0; }
    };

    // A property by name on a class or its super classes
    Property FindProperty(Object cls, const char* name)
    {
        for (int depth = 0; cls && depth < 64; ++depth, cls = Field<Object>(cls, FieldSuper))
        {
            Object field = Field<Object>(cls, StructChildren);
            for (int i = 0; field && i < 4096; ++i, field = Field<Object>(field, FieldNext))
            {
                if (_stricmp(NameOf(field), name) != 0 || !std::strstr(NameOf(ClassOf(field)), "Property"))
                    continue;
                auto offset = Field<int32_t>(field, PropertyOffset);
                if (offset <= 0 || offset >= 0x10000)
                    return {};
                bool isBool = std::strcmp(NameOf(ClassOf(field)), "BoolProperty") == 0;
                return {size_t(offset), isBool ? Field<uint32_t>(field, BoolMask) : 0};
            }
        }
        return {};
    }

    struct ActorFields
    {
        Property location, rotation, drawScale, drawScale3D, staticMesh, selected, hidden, brush, special;
        size_t extent = 0;
        bool resolved = false;

        void Resolve(Object anyActor)
        {
            Object cls = ClassOf(anyActor);
            while (cls && std::strcmp(NameOf(cls), "Actor") != 0)
                cls = Field<Object>(cls, FieldSuper);
            if (!cls)
                return;
            location = FindProperty(cls, "Location");
            rotation = FindProperty(cls, "Rotation");
            drawScale = FindProperty(cls, "DrawScale");
            drawScale3D = FindProperty(cls, "DrawScale3D");
            staticMesh = FindProperty(cls, "StaticMesh");
            selected = FindProperty(cls, "bSelected");
            hidden = FindProperty(cls, "bHidden");
            brush = FindProperty(cls, "Brush");
            special = FindProperty(cls, "bIsSpecial");
            resolved = location && rotation && selected.mask;
            for (auto* p : {&location, &rotation, &drawScale, &drawScale3D, &staticMesh, &selected, &hidden, &brush, &special})
                extent = (std::max)(extent, p->offset + 16);
            spdlog::info("EditorLink: Actor fields: Location {:X} Rotation {:X} DrawScale {:X} DrawScale3D {:X} StaticMesh {:X} "
                         "bSelected {:X}/{:X} bHidden {:X}/{:X} Brush {:X} bIsSpecial {:X}/{:X}",
                location.offset, rotation.offset, drawScale.offset, drawScale3D.offset, staticMesh.offset, selected.offset,
                selected.mask, hidden.offset, hidden.mask, brush.offset, special.offset, special.mask);
        }

        // Raw reads: callers check the actor readable over extent first
        bool Flag(Object actor, const Property& p) const { return p.mask && (Raw<uint32_t>(actor, p.offset) & p.mask); }

        void SetFlag(Object actor, const Property& p, bool on) const
        {
            if (!p.mask)
                return;
            auto bits = Raw<uint32_t>(actor, p.offset);
            Store(actor, p.offset, on ? bits | p.mask : bits & ~p.mask);
        }
    };

    struct Cached
    {
        uint64_t id = 0;
        ee_sced_actor message{};
    };

    struct Window
    {
        uint32_t id = 0, kind = 0;
    };

    Link g_link;
    std::mutex g_sendLock;
    std::deque<Packet> g_outbox;
    std::wstring g_channel;
    std::atomic<bool> g_tickPending = false, g_acked = false, g_quit = false;
    uint64_t g_session = 0;

    // UI thread state
    ActorFields g_fields;
    // The level and its first actor (the LevelInfo): MAP LOAD keeps SCCTEd's MyLevel package but makes new actors
    Object g_level = nullptr, g_levelInfo = nullptr;
    // The map file of the last MAP LOAD or SAVE, for the MAP message
    std::string g_mapFile;
    uint32_t g_generation = 0;
    std::map<Object, Cached> g_actors;
    std::map<uint64_t, Object> g_byId;
    std::vector<uint64_t> g_selection;
    bool g_snapshotWanted = false;
    ee_sced_camera g_camera{};
    ULONGLONG g_cameraAt = 0;
    std::map<HWND, Window> g_windows;
    uint32_t g_nextWindow = 1;
    std::vector<HWND> g_containers;
    bool g_menuSent = false;
    std::vector<uint64_t> g_pendingSelect;

    template <class T> void Post(T message, uint16_t type)
    {
        message.header = ee_sced_header{EE_SCED_MAGIC, EE_SCED_MAJOR, EE_SCED_MINOR, type, 0, sizeof(T), 0, 0};
        std::lock_guard lock(g_sendLock);
        g_outbox.push_back(pack(message));
    }

    void Flush()
    {
        std::lock_guard lock(g_sendLock);
        while (!g_outbox.empty() && g_link.sendPacket(g_outbox.front()))
            g_outbox.pop_front();
    }

    std::string Utf8(const std::wstring& text)
    {
        int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
        std::string out(size > 0 ? size_t(size) : 0, '\0');
        if (size > 0)
            WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), out.data(), size, nullptr, nullptr);
        return out;
    }

    std::wstring Wide(const std::string& text)
    {
        int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0);
        std::wstring out(size > 0 ? size_t(size) : 0, L'\0');
        if (size > 0)
            MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), size);
        return out;
    }

    // The editor's level: EditorEngine.Level, else the first viewport actor's XLevel
    Object EditorLevel()
    {
        Object editor = static_cast<Object>(EditorHost::EditorEngine());
        if (!editor)
            return nullptr;
        static Property level = FindProperty(ClassOf(editor), "Level");
        Object found = level ? Field<Object>(editor, level.offset) : nullptr;
        if (!found)
        {
            Object client = Field<Object>(editor, EngineClient);
            Object* views = Field<Object*>(client, ClientViewports);
            Object actor = Field<int32_t>(client, ClientViewports + 4) > 0 ? Field<Object>(Field<Object>(views, 0), ViewportActor) : nullptr;
            static Property xlevel = actor ? FindProperty(ClassOf(actor), "XLevel") : Property{};
            found = xlevel ? Field<Object>(actor, xlevel.offset) : nullptr;
        }
        return found && std::strcmp(NameOf(ClassOf(found)), "Level") == 0 ? found : nullptr;
    }

    // Names by name index, class names by class and mesh paths by mesh: one level scan reads thousands of actors
    std::unordered_map<int32_t, std::string> g_names;
    std::unordered_map<Object, std::string> g_classNames, g_meshPaths;

    const std::string& CachedName(int32_t index)
    {
        auto it = g_names.find(index);
        return it != g_names.end() ? it->second : g_names.emplace(index, scct::NameAnsi(index) ? scct::NameAnsi(index) : "").first->second;
    }

    template <class F> const std::string& Cache(std::unordered_map<Object, std::string>& cache, Object key, F make)
    {
        auto it = cache.find(key);
        return it != cache.end() ? it->second : cache.emplace(key, make()).first->second;
    }

    // The actor's state; false for a slot that is not a readable named actor
    bool Describe(Object actor, ee_sced_actor& m)
    {
        if (!scct::IsReadable(actor, (std::max<size_t>)(g_fields.extent, ObjectClass + 4)))
            return false;
        auto& name = CachedName(Raw<int32_t>(actor, ObjectName));
        if (name.empty())
            return false;
        m = {};
        m.actor_id = ee_sced_actor_id(name.c_str());
        m.generation = g_generation;
        copyText(m.name, name);
        Object cls = Raw<Object>(actor, ObjectClass);
        copyText(m.actor_class, Cache(g_classNames, cls, [&] { return std::string(NameOf(cls)); }));
        auto location = Raw<std::array<float, 3>>(actor, g_fields.location.offset);
        auto rotation = Raw<std::array<int32_t, 3>>(actor, g_fields.rotation.offset);
        std::memcpy(m.location, location.data(), sizeof m.location);
        std::memcpy(m.rotation, rotation.data(), sizeof m.rotation);
        float uniform = g_fields.drawScale ? Raw<float>(actor, g_fields.drawScale.offset) : 1.f;
        auto scale3 = g_fields.drawScale3D ? Raw<std::array<float, 3>>(actor, g_fields.drawScale3D.offset) : std::array<float, 3>{1, 1, 1};
        for (int k = 0; k < 3; ++k)
            m.scale[k] = uniform * scale3[k];
        Object mesh = g_fields.staticMesh ? Raw<Object>(actor, g_fields.staticMesh.offset) : nullptr;
        if (mesh)
            copyText(m.mesh, Cache(g_meshPaths, mesh, [&] { return PathOf(mesh); }));
        m.flags = (g_fields.Flag(actor, g_fields.selected) ? EE_SCED_ACTOR_SELECTED : 0)
            | (g_fields.Flag(actor, g_fields.hidden) ? EE_SCED_ACTOR_HIDDEN : 0)
            | (g_fields.brush && Raw<Object>(actor, g_fields.brush.offset) ? EE_SCED_ACTOR_BRUSH : 0)
            | (g_fields.Flag(actor, g_fields.special) ? EE_SCED_ACTOR_SPECIAL : 0)
            | (mesh ? EE_SCED_ACTOR_STATIC_MESH : 0);
        return true;
    }

    bool SameState(const ee_sced_actor& a, const ee_sced_actor& b)
    {
        return a.flags == b.flags && !std::memcmp(a.location, b.location, sizeof a.location) && !std::memcmp(a.rotation, b.rotation, sizeof a.rotation)
            && !std::memcmp(a.scale, b.scale, sizeof a.scale) && !std::strcmp(a.name, b.name) && !std::strcmp(a.mesh, b.mesh);
    }

    void SendSelection()
    {
        uint32_t first = 0;
        do
        {
            ee_sced_selection s{};
            s.generation = g_generation;
            s.total = uint32_t(g_selection.size());
            s.first = first;
            s.count = (std::min<uint32_t>)(EE_SCED_SELECTION_IDS, s.total - first);
            std::memcpy(s.actor_ids, g_selection.data() + first, s.count * sizeof(uint64_t));
            Post(s, EE_SCED_SELECTION);
            first += s.count;
        } while (first < g_selection.size());
    }

    // Reads the level and reports what changed; the whole level after a map change or on request
    void ScanLevel()
    {
        static ULONGLONG scannedAt = 0;
        if (!g_snapshotWanted && GetTickCount64() - scannedAt < LevelMs)
            return;
        scannedAt = GetTickCount64();
        Object level = EditorLevel();
        int32_t count = Field<int32_t>(level, LevelActors + 4);
        Object* actors = Field<Object*>(level, LevelActors);
        if (!level || !actors || count < 0 || count > 200000 || !scct::IsReadable(actors, size_t(count) * sizeof(Object)))
            return;
        if (!g_fields.resolved)
            for (int32_t i = 0; i < count && !g_fields.resolved; ++i)
                if (actors[i])
                    g_fields.Resolve(actors[i]);
        if (!g_fields.resolved)
            return;

        bool snapshot = g_snapshotWanted || level != g_level || actors[0] != g_levelInfo;
        if (snapshot)
        {
            g_level = level;
            g_levelInfo = actors[0];
            g_actors.clear();
            g_byId.clear();
            g_selection.clear();
            g_meshPaths.clear();
            ee_sced_map m{};
            m.generation = ++g_generation;
            m.actor_count = uint32_t(count);
            auto stem = std::filesystem::path(g_mapFile).stem().string();
            copyText(m.name, stem.empty() ? std::string(NameOf(Field<Object>(level, ObjectOuter))) : stem);
            copyText(m.file, g_mapFile);
            Post(m, EE_SCED_MAP);
            spdlog::info("EditorLink: snapshot {} of {} ({} actor slots)", g_generation, m.name, count);
        }
        // An actor may come back at a new address under the same name: a removal is reported only for names that
        // are gone
        std::set<Object> seen;
        std::set<uint64_t> seenIds;
        std::map<uint64_t, std::string> gone;
        auto retire = [&](std::map<Object, Cached>::iterator it) {
            gone.emplace(it->second.id, it->second.message.name);
            if (auto at = g_byId.find(it->second.id); at != g_byId.end() && at->second == it->first)
                g_byId.erase(at);
            return g_actors.erase(it);
        };
        std::vector<uint64_t> selection;
        uint32_t live = 0;
        for (int32_t i = 0; i < count; ++i)
        {
            Object actor = actors[i];
            ee_sced_actor described;
            if (!actor || !Describe(actor, described))
                continue;
            seen.insert(actor);
            seenIds.insert(described.actor_id);
            ++live;
            if (described.flags & EE_SCED_ACTOR_SELECTED)
                selection.push_back(described.actor_id);
            auto it = g_actors.find(actor);
            if (it != g_actors.end() && it->second.id != described.actor_id)
            {
                retire(it);
                it = g_actors.end();
            }
            if (it == g_actors.end() || !SameState(it->second.message, described))
            {
                Post(described, EE_SCED_ACTOR);
                g_actors[actor] = {described.actor_id, described};
                g_byId[described.actor_id] = actor;
            }
        }
        for (auto it = g_actors.begin(); it != g_actors.end();)
        {
            if (seen.contains(it->first))
            {
                ++it;
                continue;
            }
            it = retire(it);
        }
        for (auto& [id, name] : gone)
        {
            if (seenIds.contains(id))
                continue;
            ee_sced_actor_removed r{};
            r.actor_id = id;
            r.generation = g_generation;
            copyText(r.name, name);
            Post(r, EE_SCED_ACTOR_REMOVED);
        }
        if (snapshot)
        {
            ee_sced_snapshot_end e{};
            e.generation = g_generation;
            e.actor_count = live;
            Post(e, EE_SCED_SNAPSHOT_END);
            g_snapshotWanted = false;
        }
        if (snapshot || selection != g_selection)
        {
            g_selection = std::move(selection);
            SendSelection();
        }
    }

    // The perspective viewport's camera actor: the first viewport not in an orthographic or browser mode
    Object CameraActor()
    {
        Object editor = static_cast<Object>(EditorHost::EditorEngine());
        Object client = Field<Object>(editor, EngineClient);
        Object* views = Field<Object*>(client, ClientViewports);
        int32_t count = Field<int32_t>(client, ClientViewports + 4);
        if (!views || count <= 0 || count > 64)
            return nullptr;
        Object first = nullptr;
        for (int32_t i = 0; i < count; ++i)
        {
            Object actor = Field<Object>(Field<Object>(views, size_t(i) * sizeof(Object)), ViewportActor);
            if (!actor)
                continue;
            static Property rendMap = FindProperty(ClassOf(actor), "RendMap");
            int mode = rendMap ? Field<uint8_t>(actor, rendMap.offset) : -1;
            if (!first)
                first = actor;
            if (mode > 0 && mode < RenderOrthXY)
                return actor;
        }
        return first;
    }

    void ScanCamera()
    {
        Object actor = CameraActor();
        if (!actor || !g_fields.resolved || GetTickCount64() - g_cameraAt < CameraMs)
            return;
        ee_sced_camera c{};
        auto location = Field<std::array<float, 3>>(actor, g_fields.location.offset);
        auto rotation = Field<std::array<int32_t, 3>>(actor, g_fields.rotation.offset);
        std::memcpy(c.location, location.data(), sizeof c.location);
        std::memcpy(c.rotation, rotation.data(), sizeof c.rotation);
        c.fov_deg = 90;
        if (!std::memcmp(c.location, g_camera.location, sizeof c.location) && !std::memcmp(c.rotation, g_camera.rotation, sizeof c.rotation))
            return;
        g_camera = c;
        g_cameraAt = GetTickCount64();
        Post(c, EE_SCED_CAMERA);
    }

    uint32_t KindOf(const std::string& title, const std::string& cls)
    {
        auto has = [&](const char* word) { return title.find(word) != std::string::npos || cls.find(word) != std::string::npos; };
        if (cls == "EEScctDock")
            return EE_SCED_WINDOW_TOOLBAR;
        if (has("Properties"))
            return EE_SCED_WINDOW_PROPERTIES;
        if (has("Browser"))
            return EE_SCED_WINDOW_BROWSER;
        if (has("Navigation") || has("NavMesh") || has("NMTools"))
            return EE_SCED_WINDOW_NAVIGATION;
        if (has("Build"))
            return EE_SCED_WINDOW_BUILD;
        if (has("Surface"))
            return EE_SCED_WINDOW_SURFACE;
        if (has("Search") || has("Find"))
            return EE_SCED_WINDOW_SEARCH;
        return EE_SCED_WINDOW_OTHER;
    }

    // A message box: a dialog with only static text, an icon and the standard buttons
    bool IsMessageBox(HWND window)
    {
        wchar_t cls[64]{};
        GetClassNameW(window, cls, 64);
        if (wcscmp(cls, L"#32770") != 0)
            return false;
        struct Probe { bool onlyBoxParts = true; int buttons = 0, children = 0; } probe;
        EnumChildWindows(window, [](HWND child, LPARAM data) -> BOOL {
            auto& p = *reinterpret_cast<Probe*>(data);
            wchar_t k[64]{}, text[64]{};
            GetClassNameW(child, k, 64);
            GetWindowTextW(child, text, 64);
            static const std::set<std::wstring> boxButtons{L"OK", L"&OK", L"Cancel", L"&Yes", L"&No", L"&Retry", L"&Abort", L"&Ignore", L"&Help"};
            ++p.children;
            if (!wcscmp(k, L"Button"))
            {
                ++p.buttons;
                p.onlyBoxParts &= boxButtons.contains(text);
            }
            else if (wcscmp(k, L"Static") != 0)
                p.onlyBoxParts = false;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&probe));
        return probe.onlyBoxParts && probe.buttons > 0 && probe.children <= 8;
    }

    std::wstring DialogText(HWND window)
    {
        wchar_t title[256]{};
        GetWindowTextW(window, title, 256);
        std::wstring text = title;
        EnumChildWindows(window, [](HWND child, LPARAM data) -> BOOL {
            wchar_t t[1024]{};
            GetWindowTextW(child, t, 1024);
            if (t[0])
                *reinterpret_cast<std::wstring*>(data) += std::wstring(L" | ") + t;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&text));
        return text;
    }

    void Undecorate(HWND window)
    {
        auto style = GetWindowLongW(window, GWL_STYLE);
        auto ex = GetWindowLongW(window, GWL_EXSTYLE);
        SetWindowLongW(window, GWL_STYLE, (style & ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) | WS_POPUP);
        SetWindowLongW(window, GWL_EXSTYLE, (ex & ~(WS_EX_APPWINDOW | WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE)) | WS_EX_TOOLWINDOW);
        SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    LRESULT CALLBACK ContainerProc(HWND window, UINT message, WPARAM wp, LPARAM lp)
    {
        if (message == WM_SIZE)
            if (HWND child = GetWindow(window, GW_CHILD))
                SetWindowPos(child, nullptr, 0, 0, LOWORD(lp), HIWORD(lp), SWP_NOZORDER | SWP_NOACTIVATE);
        if (message == WM_COMMAND || message == WM_NOTIFY)
            if (HWND frame = EditorHost::MainWindow())
                return SendMessageW(frame, message, wp, lp);
        return DefWindowProcW(window, message, wp, lp);
    }

    // The main frame's tool bars (brush builders and CSG on the left, build buttons on top) in popups of their own, so
    // they can be docked while the frame with its viewports stays hidden
    void MoveToolbars(HWND frame)
    {
        static bool registered = false;
        if (!registered)
        {
            WNDCLASSW wc{};
            wc.lpfnWndProc = ContainerProc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = L"EEScctDock";
            wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            registered = RegisterClassW(&wc) != 0;
        }
        struct Bars { std::vector<std::pair<HWND, std::wstring>> found; } bars;
        // The class names carry the game's prefix (SplinterCell3UnrealWButtonBar)
        EnumChildWindows(frame, [](HWND child, LPARAM data) -> BOOL {
            wchar_t cls[96]{};
            GetClassNameW(child, cls, 96);
            std::wstring name = cls;
            if (name.ends_with(L"WButtonBar") || name.ends_with(L"WTopBar"))
                reinterpret_cast<Bars*>(data)->found.emplace_back(child, name);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&bars));
        for (auto& [bar, name] : bars.found)
        {
            // The bars sit in the frame's own panels; a bar inside another found bar moves with it
            bool nested = std::ranges::any_of(bars.found, [&](auto& other) { return other.first != bar && IsChild(other.first, bar); });
            if (nested)
                continue;
            RECT r{};
            GetWindowRect(bar, &r);
            auto title = name.ends_with(L"WButtonBar") ? L"Brush tools" : L"Build bar";
            HWND container = CreateWindowExW(WS_EX_TOOLWINDOW, L"EEScctDock", title, WS_POPUP | WS_CLIPCHILDREN, r.left, r.top,
                (std::max)(64L, r.right - r.left), (std::max)(32L, r.bottom - r.top), frame, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (!container)
                continue;
            SetParent(bar, container);
            SetWindowLongW(bar, GWL_STYLE, (GetWindowLongW(bar, GWL_STYLE) | WS_CHILD) & ~WS_POPUP);
            SetWindowPos(bar, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ShowWindow(container, SW_SHOWNOACTIVATE);
            g_containers.push_back(container);
            spdlog::info("EditorLink: {} moved from the frame into a dock container {:08X}", Utf8(name), reinterpret_cast<uintptr_t>(container));
        }
    }

    // Catalogs SCCTEd's tool windows for docking, keeps the main frame hidden, closes the startup tip
    void ScanWindows()
    {
        HWND frame = EditorHost::MainWindow();
        static HWND hiddenFrame = nullptr;
        if (frame && frame != hiddenFrame)
        {
            MoveToolbars(frame);
            hiddenFrame = frame;
            spdlog::info("EditorLink: hiding the main frame {:08X} and its viewports", reinterpret_cast<uintptr_t>(frame));
        }
        if (hiddenFrame && IsWindowVisible(hiddenFrame))
            ShowWindow(hiddenFrame, SW_HIDE);

        struct Search { DWORD pid; HWND frame; std::vector<HWND> found; } search{GetCurrentProcessId(), hiddenFrame, {}};
        EnumWindows([](HWND window, LPARAM data) -> BOOL {
            auto& s = *reinterpret_cast<Search*>(data);
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            if (pid == s.pid && window != s.frame)
                s.found.push_back(window);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&search));

        for (HWND window : search.found)
        {
            if (g_windows.contains(window) || !IsWindowVisible(window) || IsMessageBox(window))
                continue;
            wchar_t titleW[128]{}, clsW[64]{};
            GetWindowTextW(window, titleW, 128);
            GetClassNameW(window, clsW, 64);
            auto title = Utf8(titleW), cls = Utf8(clsW);
            if (title == "Startup Tip")
            {
                PostMessageW(window, WM_CLOSE, 0, 0);
                continue;
            }
            static const std::set<std::string> skipped{"tooltips_class32", "IME", "MSCTFIME UI", "#32768", "WToolTip"};
            RECT r{};
            GetWindowRect(window, &r);
            if (title.empty() || title == "Progress" || skipped.contains(cls) || cls.ends_with("WEditorFrame") || r.right - r.left < 32
                || r.bottom - r.top < 24)
                continue;
            if (cls != "EEScctDock")
                Undecorate(window);
            Window w{g_nextWindow++, KindOf(title, cls)};
            g_windows[window] = w;
            ee_sced_window m{};
            m.hwnd = uint64_t(reinterpret_cast<uintptr_t>(window));
            m.window_id = w.id;
            m.kind = w.kind;
            m.flags = EE_SCED_WINDOW_VISIBLE;
            copyText(m.title, title);
            copyText(m.window_class, cls);
            Post(m, EE_SCED_WINDOW);
            spdlog::info("EditorLink: tool window {} '{}' ({}) kind {}", w.id, title, cls, w.kind);
        }
        for (auto it = g_windows.begin(); it != g_windows.end();)
        {
            if (IsWindow(it->first))
            {
                ++it;
                continue;
            }
            ee_sced_window m{};
            m.window_id = it->second.id;
            m.flags = EE_SCED_WINDOW_CLOSED;
            Post(m, EE_SCED_WINDOW);
            it = g_windows.erase(it);
        }
    }

    void SendMenu(HMENU menu, uint32_t depth, uint32_t& index, std::vector<ee_sced_menu>& items)
    {
        int count = GetMenuItemCount(menu);
        for (int i = 0; i < count && items.size() < 2048; ++i)
        {
            wchar_t text[256]{};
            MENUITEMINFOW info{sizeof info};
            info.fMask = MIIM_ID | MIIM_FTYPE | MIIM_STATE | MIIM_SUBMENU | MIIM_STRING;
            info.dwTypeData = text;
            info.cch = 255;
            if (!GetMenuItemInfoW(menu, UINT(i), TRUE, &info))
                continue;
            ee_sced_menu m{};
            m.command_id = info.wID;
            m.depth = depth;
            m.index = index++;
            m.flags = (info.hSubMenu ? EE_SCED_MENU_POPUP : 0) | (info.fType & MFT_SEPARATOR ? EE_SCED_MENU_SEPARATOR : 0)
                | (info.fState & MFS_DISABLED ? EE_SCED_MENU_DISABLED : 0) | (info.fState & MFS_CHECKED ? EE_SCED_MENU_CHECKED : 0);
            copyText(m.text, Utf8(text));
            items.push_back(m);
            if (info.hSubMenu)
                SendMenu(info.hSubMenu, depth + 1, index, items);
        }
    }

    void ScanMenu()
    {
        HWND frame = EditorHost::MainWindow();
        HMENU menu = frame ? GetMenu(frame) : nullptr;
        if (g_menuSent || !menu)
            return;
        std::vector<ee_sced_menu> items;
        uint32_t index = 0;
        SendMenu(menu, 0, index, items);
        if (items.empty())
            return;
        items.back().flags |= EE_SCED_MENU_LAST;
        for (auto& item : items)
            Post(item, EE_SCED_MENU);
        g_menuSent = true;
        spdlog::info("EditorLink: sent {} menu items", items.size());
    }

    void Result(uint32_t request, int status, const std::string& text)
    {
        ee_sced_result r{};
        r.request_id = request;
        r.status = status;
        copyText(r.text, text);
        Post(r, EE_SCED_RESULT);
    }

    std::string Trim(std::string_view line)
    {
        auto begin = line.find_first_not_of(" \t\r");
        if (begin == std::string_view::npos)
            return {};
        return std::string(line.substr(begin, line.find_last_not_of(" \t\r") - begin + 1));
    }

    // MAP SAVE drops plain Movers that have neither a brush nor a static mesh as degenerate. Lighthouse has three
    // (Mover1/3/7, hidden and triggered by pattern events) and Mover1 carries the RemoveBlock blocker planes. The
    // replacements keep every property and add a hidden static mesh without collision, which MAP SAVE keeps (the mod's
    // tools/mapedit/bundle.py keep_movers does the same for the command file).
    std::string KeptMovers(const std::string& t3d)
    {
        std::set<std::string> meshes;
        for (auto& [actor, cached] : g_actors)
            if (cached.message.mesh[0])
                meshes.insert(cached.message.mesh);
        auto collision = std::ranges::find_if(meshes, [](const std::string& m) { return m.ends_with("_COL"); });
        std::string mesh = collision != meshes.end() ? *collision : meshes.empty() ? "" : *meshes.begin();
        if (mesh.empty())
            return {};
        std::string kept, name;
        std::vector<std::string> body;
        bool inMover = false;
        std::istringstream lines(t3d);
        for (std::string raw; std::getline(lines, raw);)
        {
            auto line = Trim(raw);
            if (!inMover)
            {
                constexpr std::string_view begin = "Begin Actor Class=Mover Name=";
                if (line.starts_with(begin) && line.find(' ', begin.size()) == std::string::npos)
                {
                    inMover = true;
                    name = line.substr(begin.size());
                    body.clear();
                }
                continue;
            }
            if (line != "End Actor")
            {
                if (!line.empty())
                    body.push_back(line);
                continue;
            }
            inMover = false;
            bool degenerate = std::ranges::none_of(body, [](const std::string& l) { return l.starts_with("Begin Brush") || l.starts_with("StaticMesh="); });
            if (!degenerate)
                continue;
            kept += "Begin Actor Class=Mover Name=" + name + "\n";
            for (auto& l : body)
                if (!l.starts_with("Name=") && !l.starts_with("bHidden="))
                    kept += l + "\n";
            kept += "StaticMesh=StaticMesh'" + mesh + "'\nDrawType=DT_StaticMesh\nbHidden=True\n";
            for (auto flag : {"Player", "NPC", "Havok", "Camera", "Proj", "EEV", "NPCShot"})
                kept += std::string("ColFlag") + flag + "=ECF_None\n";
            kept += "Name=\"" + name + "\"\nEnd Actor\n";
            spdlog::info("EditorLink: SAVEMAP keeps mover {} (a hidden {} without collision)", name, mesh);
        }
        return kept.empty() ? kept : "Begin Map\n" + kept + "End Map\n";
    }

    // PLUGIN SAVEMAP FILE=<map>: MAP SAVE that keeps the brushless movers
    int SaveMap(const std::wstring& command)
    {
        auto file = EditorCommandFile::Value(command, L"FILE");
        if (file.empty())
            return 0;
        wchar_t folder[MAX_PATH]{};
        GetTempPathW(MAX_PATH, folder);
        std::wstring copied = std::wstring(folder) + L"EnhancedSCCT_movers.t3d", keep = std::wstring(folder) + L"EnhancedSCCT_keep_movers.t3d";
        DeleteFileW(copied.c_str());
        EditorHost::Execute(L"SELECT NONE");
        EditorHost::Execute(L"ACTOR SELECT OFCLASS CLASS=Mover");
        EditorHost::Execute(L"PLUGIN COPYT3D FILE=\"" + copied + L"\"");
        std::ifstream in(copied, std::ios::binary);
        std::string movers((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        EditorHost::Execute(L"SELECT NONE");
        if (auto kept = KeptMovers(movers); !kept.empty())
        {
            std::ofstream(keep, std::ios::binary) << kept;
            EditorHost::Execute(L"PLUGIN PASTET3D FILE=\"" + keep + L"\"");
            EditorHost::Execute(L"SELECT NONE");
        }
        return EditorHost::Execute(L"MAP SAVE FILE=" + (file.find(L' ') != std::wstring::npos ? L"\"" + file + L"\"" : file));
    }

    void ApplyMove(const ee_sced_move& m)
    {
        auto it = g_byId.find(m.actor_id);
        Object actor = it == g_byId.end() ? nullptr : it->second;
        if (!actor || !g_actors.contains(actor))
        {
            Result(m.request_id, EE_SCED_FAILED, "no actor " + text(m.name));
            return;
        }
        if (m.flags & EE_SCED_MOVE_LOCATION)
            Store(actor, g_fields.location.offset, std::array<float, 3>{m.location[0], m.location[1], m.location[2]});
        if (m.flags & EE_SCED_MOVE_ROTATION)
            Store(actor, g_fields.rotation.offset, std::array<int32_t, 3>{m.rotation[0], m.rotation[1], m.rotation[2]});
        if ((m.flags & EE_SCED_MOVE_SCALE) && g_fields.drawScale3D)
        {
            float uniform = g_fields.drawScale ? Field<float>(actor, g_fields.drawScale.offset) : 1.f;
            if (uniform == 0)
                uniform = 1;
            Store(actor, g_fields.drawScale3D.offset, std::array<float, 3>{m.scale[0] / uniform, m.scale[1] / uniform, m.scale[2] / uniform});
        }
        // Reported back by the next scan, as any change in SCCTEd is
    }

    // Selects exactly these actors; the double invert makes SCCTEd note the selection (property windows follow)
    void ApplySelection(const std::vector<uint64_t>& ids)
    {
        std::set<uint64_t> wanted(ids.begin(), ids.end());
        for (auto& [actor, cached] : g_actors)
            if (scct::IsReadable(actor, g_fields.extent))
                g_fields.SetFlag(actor, g_fields.selected, wanted.contains(cached.id));
        EditorHost::Execute(L"ACTOR SELECT INVERT");
        EditorHost::Execute(L"ACTOR SELECT INVERT");
    }

    void Control(const Packet& packet)
    {
        auto h = headerOf(packet);
        if (!h.magic)
            return;
        switch (h.type)
        {
        case EE_SCED_ACK:
        {
            auto ack = read<ee_sced_ack>(packet);
            g_acked = ack.result == EE_SCED_ACCEPTED && ack.session_id == g_session;
            spdlog::info("EditorLink: the engine editor (pid {}) {} the link", ack.editor_pid, g_acked ? "accepted" : "refused");
            g_snapshotWanted = true;
            g_menuSent = false;
            for (auto& [window, w] : g_windows)
            {
                ee_sced_window m{};
                wchar_t titleW[128]{}, clsW[64]{};
                GetWindowTextW(window, titleW, 128);
                GetClassNameW(window, clsW, 64);
                m.hwnd = uint64_t(reinterpret_cast<uintptr_t>(window));
                m.window_id = w.id;
                m.kind = w.kind;
                m.flags = EE_SCED_WINDOW_VISIBLE;
                copyText(m.title, Utf8(titleW));
                copyText(m.window_class, Utf8(clsW));
                Post(m, EE_SCED_WINDOW);
            }
            break;
        }
        case EE_SCED_COMMAND:
        {
            auto c = read<ee_sced_command>(packet);
            auto line = text(c.text);
            if (_stricmp(line.c_str(), "QUIT") == 0)
            {
                Result(c.request_id, EE_SCED_DONE, "quitting");
                g_quit = true;
                break;
            }
            auto wide = Wide(line);
            int result = EditorCommandFile::PluginVerb(wide) == L"SAVEMAP" ? SaveMap(wide) : EditorHost::Execute(wide);
            std::string first, second;
            std::istringstream(line) >> first >> second;
            bool load = _stricmp(first.c_str(), "MAP") == 0 && _stricmp(second.c_str(), "LOAD") == 0;
            if (result && (load || EditorCommandFile::PluginVerb(wide) == L"SAVEMAP"))
                g_mapFile = Utf8(EditorCommandFile::Value(wide, L"FILE"));
            if (result && load)
                g_snapshotWanted = true;
            Result(c.request_id, result ? EE_SCED_DONE : EE_SCED_FAILED, std::format("{} -> {}", line, result));
            break;
        }
        case EE_SCED_MOVE:
            ApplyMove(read<ee_sced_move>(packet));
            break;
        case EE_SCED_SELECT:
        {
            auto s = read<ee_sced_selection>(packet);
            if (s.first == 0)
                g_pendingSelect.clear();
            g_pendingSelect.insert(g_pendingSelect.end(), s.actor_ids, s.actor_ids + (std::min<uint32_t>)(s.count, EE_SCED_SELECTION_IDS));
            if (g_pendingSelect.size() >= s.total)
                ApplySelection(g_pendingSelect);
            break;
        }
        case EE_SCED_SET_CAMERA:
        {
            auto c = read<ee_sced_camera>(packet);
            if (Object actor = CameraActor(); actor && g_fields.resolved)
            {
                Store(actor, g_fields.location.offset, std::array<float, 3>{c.location[0], c.location[1], c.location[2]});
                Store(actor, g_fields.rotation.offset, std::array<int32_t, 3>{c.rotation[0], c.rotation[1], c.rotation[2]});
                // The next camera scan reports the camera SCCTEd now has, so the editor sees it took the move
                g_cameraAt = 0;
            }
            break;
        }
        case EE_SCED_SNAPSHOT_REQUEST:
            g_snapshotWanted = true;
            break;
        case EE_SCED_EDITOR_GOODBYE:
            spdlog::info("EditorLink: the engine editor closed the link; closing the editor");
            g_quit = true;
            break;
        default:
            break;
        }
    }

    void Tick()
    {
        Packet packet;
        for (int i = 0; i < 512 && g_link.receive(packet); ++i)
            Control(packet);
        if (g_acked)
        {
            ScanWindows();
            ScanMenu();
            ScanLevel();
            ScanCamera();
        }
        Flush();
        g_tickPending = false;
        if (g_quit)
        {
            Post(ee_sced_snapshot_end{}, EE_SCED_GOODBYE);
            Flush();
            PostQuitMessage(0);
        }
    }

    bool ClickButton(HWND dialog, std::initializer_list<const wchar_t*> labels)
    {
        for (auto label : labels)
            if (HWND button = FindWindowExW(dialog, nullptr, L"Button", label))
            {
                PostMessageW(button, BM_CLICK, 0, 0);
                return true;
            }
        return false;
    }

    // SCCTEd's message boxes. The first start's extraction of dynamic-pc.umd is answered here (Yes, then OK) and the
    // editor exits with EE_SCED_EXIT_RESTART, for the engine editor starts it once more: after the extraction the
    // editor does not get ready in that session (tools/mapedit/run_editor.ps1). Any other box waits for the user; once
    // linked, the engine editor shows that it does.
    void ScanDialogs(std::map<HWND, std::wstring>& dialogs, bool report)
    {
        struct Search { DWORD pid; std::vector<HWND> found; } search{GetCurrentProcessId(), {}};
        EnumWindows([](HWND window, LPARAM data) -> BOOL {
            auto& s = *reinterpret_cast<Search*>(data);
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            if (pid == s.pid && IsWindowVisible(window) && IsMessageBox(window))
                s.found.push_back(window);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&search));
        static bool extracted = false;
        for (HWND window : search.found)
        {
            if (dialogs.contains(window))
                continue;
            auto text = DialogText(window);
            if (text.find(L"extract dynamic-pc.umd") != std::wstring::npos && ClickButton(window, {L"&Yes"}))
            {
                spdlog::info("EditorLink: first start: extracting dynamic-pc.umd (Yes)");
                continue;
            }
            if (text.find(L"Extraction complete") != std::wstring::npos && ClickButton(window, {L"OK", L"&OK"}))
            {
                spdlog::info("EditorLink: dynamic-pc.umd extracted; the engine editor starts the editor once more");
                extracted = true;
                continue;
            }
            dialogs[window] = text;
            spdlog::info("EditorLink: dialog waits: {}", Utf8(text));
            if (report)
            {
                ee_sced_dialog d{};
                d.hwnd = uint64_t(reinterpret_cast<uintptr_t>(window));
                d.open = 1;
                copyText(d.text, Utf8(text));
                Post(d, EE_SCED_DIALOG);
            }
        }
        for (auto it = dialogs.begin(); it != dialogs.end();)
        {
            if (std::ranges::find(search.found, it->first) != search.found.end())
            {
                ++it;
                continue;
            }
            if (report)
            {
                ee_sced_dialog d{};
                d.hwnd = uint64_t(reinterpret_cast<uintptr_t>(it->first));
                Post(d, EE_SCED_DIALOG);
            }
            it = dialogs.erase(it);
        }
        if (extracted && search.found.empty())
        {
            Sleep(2000);
            TerminateProcess(GetCurrentProcess(), EE_SCED_EXIT_RESTART);
        }
    }

    DWORD WINAPI LinkThread(LPVOID)
    {
        std::map<HWND, std::wstring> dialogs;
        while (!EditorHost::Ready() || !EditorHost::MainWindow())
        {
            ScanDialogs(dialogs, false);
            Sleep(250);
        }
        if (!g_link.create(g_channel))
        {
            spdlog::error("EditorLink: cannot create channel {} (invalid name, or another backend holds it)", Utf8(g_channel));
            return 0;
        }
        ee_sced_hello hello{};
        g_session = (uint64_t(GetCurrentProcessId()) << 32) | GetTickCount();
        hello.session_id = g_session;
        hello.backend_pid = GetCurrentProcessId();
        hello.max_minor = EE_SCED_MINOR;
        copyText(hello.build, "EnhancedSCCT SCCTEd link");
        Post(hello, EE_SCED_HELLO);
        Flush();
        spdlog::info("EditorLink: channel {} open, waiting for the engine editor", Utf8(g_channel));
        // Boxes that were open before the link are reported now
        dialogs.clear();
        ULONGLONG lastBeat = 0, lastDialogs = 0;
        while (!g_quit)
        {
            HWND frame = EditorHost::MainWindow();
            if (frame && !IsWindow(frame))
                frame = nullptr;
            if (frame && !g_tickPending.exchange(true))
                if (!PostMessageW(frame, EditorHost::LinkMessage, 0, 0))
                    g_tickPending = false;
            auto now = GetTickCount64();
            if (now - lastBeat >= EE_SIM_HEARTBEAT_MS)
            {
                Post(ee_sced_snapshot_end{}, EE_SCED_HEARTBEAT);
                lastBeat = now;
            }
            if (now - lastDialogs >= 250)
            {
                ScanDialogs(dialogs, true);
                lastDialogs = now;
            }
            Flush();
            Sleep(TickMs);
        }
        // The editor quits through its message loop; a quit that hangs (SCCTEd can stall on exit) ends here
        Sleep(10000);
        spdlog::warn("EditorLink: the editor did not quit within 10 s; ending the process");
        TerminateProcess(GetCurrentProcess(), 0);
        return 0;
    }
}

void StartEditorLink(const std::wstring& channel)
{
    if (channelBase(channel).empty())
    {
        spdlog::error("EditorLink: invalid channel name '{}'", Utf8(channel));
        return;
    }
    g_channel = channel;
    EditorHost::SetLinkTick(&Tick);
    auto thread = CreateThread(nullptr, 0, LinkThread, nullptr, 0, nullptr);
    if (!thread)
        spdlog::error("EditorLink: worker thread creation failed (error {})", GetLastError());
    else
        CloseHandle(thread);
    spdlog::info("EditorLink: linking with the engine editor on {}", Utf8(channel));
}

namespace
{
    // Engine.LevelInfo.sPatrol, checked against the loaded array's inner struct.
    struct Route
    {
        int id, circular;
        scct::ScctTArray info;
        int backward, waitAnim, walkAnim;
        float speed;
    };

    struct Stop
    {
        Object point, focus;
        int wait, anim;
    };

    int ExistingName(const std::string& value)
    {
        if (value == "-") return 0;
        for (int i = 1; i < scct::FNameNames.ArrayNum; ++i)
            if (auto text = scct::NameAnsi(i); text && !_stricmp(text, value.c_str()))
                return i;
        spdlog::error("Patrol: unknown name {}", value);
        return -1;
    }

    Object TaggedActor(const std::string& tag, std::span<Object> actors, const char* cls = "Engine.EInfoPoint")
    {
        auto field = ue::FindProperty(ue::FindClass("Engine.Actor"), "Tag", "NameProperty");
        auto type = ue::FindClass(cls);
        Object match = nullptr;
        int name = ExistingName(tag);
        if (!type || field.offset < 0 || name <= 0) return nullptr;
        for (auto actor : actors)
            if (actor && Field<int>(actor, field.offset) == name && ue::IsA(actor, type))
            {
                if (match) return nullptr;
                match = actor;
            }
        if (!match) spdlog::error("Patrol: no {} tagged {}", cls, tag);
        return match;
    }

    bool ReadStops(std::istream& input, std::span<Object> actors, std::vector<Stop>& stops)
    {
        std::string point, focus, anim;
        int wait;
        while (input >> point)
        {
            if (!(input >> wait >> focus >> anim) || wait < 0 || wait > 3600 || stops.size() >= 4096)
                return false;
            Stop stop{ TaggedActor(point, actors), focus == "-" ? nullptr : TaggedActor(focus, actors),
                       wait, ExistingName(anim) };
            if (!stop.point || (!stop.focus && focus != "-") || stop.anim < 0) return false;
            stops.push_back(stop);
        }
        return input.eof() && stops.size() >= 2;
    }

    template<class T>
    bool RoutineValue(ue::ObjectRef info, const char* name, const char* kind, T expected, bool verify)
    {
        auto field = ue::FindProperty(info.type, name, kind);
        auto view = info.Open();
        auto value = ue::Read<T>(view, field);
        if (!value) return false;
        if (!verify) std::memcpy(const_cast<std::byte*>(view.data()) + field.offset, &expected, sizeof(T));
        return !verify || *value == expected;
    }

    bool Routine(Object obj, const Stop& stop, bool verify)
    {
        if (!obj || !ue::IsA(obj, ue::FindClass("Engine.EPatrolInfo"))) return false;
        auto info = ue::Reference(obj);
        spdlog::info("Patrol: {} point={} wait={} focus={} anim={}", NameOf(obj), NameOf(stop.point),
                     stop.wait, stop.focus ? NameOf(stop.focus) : "-", stop.anim);
        return RoutineValue(info, "Point", "ObjectProperty", stop.point, true) &&
            RoutineValue(info, "SleepTime", "FloatProperty", float(stop.wait), verify) &&
            RoutineValue(info, "RandomStopPercentage", "FloatProperty", 1.f, verify) &&
            RoutineValue(info, "WaitFocus", "ObjectProperty", stop.focus, verify) &&
            RoutineValue(info, "Anim", "NameProperty", stop.anim, verify) &&
            RoutineValue(info, "AnimPercent", "IntProperty", stop.anim ? 100 : 0, verify) &&
            RoutineValue(info, "Cycle", "IntProperty", stop.anim ? 1 : 0, verify);
    }

    template<class T>
    bool Append(scct::ScctTArray& array, std::span<T> items)
    {
        using Resize = void*(__thiscall*)(void*, void*, size_t, const wchar_t*);
        auto heap = scct::GMalloc;
        if (!heap || items.empty()) return false;
        auto count = array.ArrayNum + items.size();
        auto data = (*reinterpret_cast<Resize**>(heap))[1](heap, array.Data, count * sizeof(T), L"FArray");
        if (!data) return false;
        std::memcpy(static_cast<T*>(data) + array.ArrayNum, items.data(), items.size_bytes());
        array = {data, int(count), int(count)};
        return true;
    }

    bool AddRoute(scct::ScctTArray& routes, int id, std::span<const Stop> stops)
    {
        // SCCTEd 1.0 Patrol Tool's MakePatrolInfo(EInfoPoint*), including point registration.
        auto dll = reinterpret_cast<Object>(GetModuleHandleW(L"SCCTEd.dll"));
        if (!dll || Field<uint32_t>(dll, 0x16f5a5) != 0x8b575653 ||
            Field<uint32_t>(dll, 0x16f64c) != 0xc35bc38b) return false;
        auto make = reinterpret_cast<Object(__cdecl*)(Object)>(dll + 0x16f5a0);
        std::vector<Object> entries;
        for (auto& stop : stops)
        {
            auto info = make(stop.point);
            if (!Routine(info, stop, false)) return false;
            entries.push_back(info);
        }
        Route route{id, 1};
        return Append(route.info, std::span(entries)) && Append(routes, std::span(&route, 1));
    }

    bool CheckRoute(const Route& route, std::span<const Stop> stops)
    {
        if (!(route.circular & 1) || route.info.ArrayNum != int(stops.size()) ||
            !scct::IsReadable(route.info.Data, stops.size() * sizeof(Object))) return false;
        for (size_t i = 0; i < stops.size(); ++i)
            if (!Routine(static_cast<Object*>(route.info.Data)[i], stops[i], true)) return false;
        return true;
    }

    scct::ScctTArray* LevelPatrols(Object levelInfo)
    {
        for (auto cls = ClassOf(levelInfo); cls; cls = Field<Object>(cls, FieldSuper))
            for (auto p = Field<Object>(cls, StructChildren); p; p = Field<Object>(p, FieldNext))
            {
                if (strcmp(NameOf(p), "Patrols") || strcmp(NameOf(ClassOf(p)), "ArrayProperty")) continue;
                auto inner = Field<Object>(p, 0x54);
                auto size = Field<uint16_t>(inner, 0x36);
                auto offset = Field<uint16_t>(p, PropertyOffset);
                spdlog::info("Patrol: inner={} size={} offset={}", NameOf(ClassOf(inner)), size, offset);
                if (size != sizeof(Route) || strcmp(NameOf(ClassOf(inner)), "StructProperty") ||
                    strcmp(NameOf(Field<Object>(inner, 0x54)), "sPatrol") ||
                    offset + sizeof(scct::ScctTArray) > Field<uint32_t>(cls, 0x4c)) return nullptr;
                return reinterpret_cast<scct::ScctTArray*>(levelInfo + offset);
            }
        return nullptr;
    }
}

bool EditorHost::Patrol(const std::wstring& file, bool verify)
{
    std::ifstream input{std::filesystem::path(file)};
    std::string name;
    auto actors = Field<scct::ScctTArray>(EditorLevel(), LevelActors);
    if (!(input >> name) || actors.ArrayNum < 1 || actors.ArrayNum > 200000 ||
        !scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object))) return false;
    std::span level(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum));
    auto routes = LevelPatrols(level.front());
    int id = ExistingName(name);
    std::vector<Stop> stops;
    if (!routes || id <= 0 || routes->ArrayNum < 0 || routes->ArrayNum > 65535 ||
        routes->ArrayNum > routes->ArrayMax || !ReadStops(input, level, stops)) return false;
    spdlog::info("Patrol: {} ({} points), {} routes before", name, stops.size(), routes->ArrayNum);
    if (routes->ArrayNum && !scct::IsReadable(routes->Data, routes->ArrayNum * sizeof(Route))) return false;
    for (int i = 0; i < routes->ArrayNum; ++i)
    {
        auto& route = static_cast<Route*>(routes->Data)[i];
        if (route.id == id) return verify && CheckRoute(route, stops);
    }
    return !verify && AddRoute(*routes, id, stops);
}

namespace
{
    struct Relation
    {
        const char* source;
        const char* property;
        const char* target;
        bool array = false;
    };

    constexpr Relation Relations[] = {
        {"EAIZone", "Members", "Pawn", true},
        {"EAIZone", "Portals", "EAIVolume", true},
        {"EAIZone", "AlarmTriggerDev", "EAlarmPanel", true},
        {"Pawn", "CurrentEAIZone", "EAIZone"},
        {"EAIVolume", "AssociatedEAIZone", "EAIZone"},
        {"ESwingingDoor", "FrontOpener", "EKeyPad"},
        {"EKeyPad", "LinkedDoor", "ESwingingDoor"},
    };

    bool BindLink(std::span<Object> actors, const Relation& relation, const std::string& from,
                  const std::string& to, bool verify)
    {
        auto source = TaggedActor(from, actors, relation.source);
        auto target = TaggedActor(to, actors, relation.target);
        if (!source || !target) return false;
        auto ref = ue::Reference(source);
        auto field = ue::FindProperty(ref.type, relation.property, relation.array ? "ArrayProperty" : "ObjectProperty");
        if (field.offset < 0) return false;
        spdlog::info("Gameplay: {}.{} -> {}", NameOf(source), relation.property, NameOf(target));
        if (!relation.array)
        {
            auto current = ue::Read<Object>(ref.Open(), field);
            if (!current || (*current && *current != target)) return false;
            if (!verify) std::memcpy(source + field.offset, &target, sizeof target);
            return !verify || *current == target;
        }
        auto current = ue::Read<scct::ScctTArray>(ref.Open(), field);
        if (!current || current->ArrayNum < 0 || current->ArrayNum > 4096 ||
            current->ArrayNum > current->ArrayMax) return false;
        if (current->ArrayNum && !scct::IsReadable(current->Data, current->ArrayNum * sizeof(Object))) return false;
        auto entries = std::span(static_cast<Object*>(current->Data), size_t(current->ArrayNum));
        // A refused ImportText may still have grown the array. The game dereferences every slot.
        auto hole = std::ranges::find(entries, nullptr);
        if (verify && hole != entries.end()) return false;
        if (std::ranges::find(entries, target) != entries.end()) return true;
        if (verify) return false;
        if (hole != entries.end())
        {
            *hole = target;
            return true;
        }
        if (!Append(*current, std::span(&target, 1))) return false;
        std::memcpy(source + field.offset, &*current, sizeof *current);
        return true;
    }
}

bool EditorHost::Bind(const std::wstring& file, bool verify)
{
    std::ifstream input{std::filesystem::path(file)};
    auto actors = Field<scct::ScctTArray>(EditorLevel(), LevelActors);
    if (!input || actors.ArrayNum < 1 || actors.ArrayNum > 200000 ||
        !scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object))) return false;
    std::span level(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum));
    std::string from, field, to;
    while (input >> from)
    {
        if (!(input >> field >> to)) return false;
        auto relation = std::ranges::find(Relations, field, &Relation::property);
        if (relation == std::end(Relations) || !BindLink(level, *relation, from, to, verify)) return false;
    }
    return input.eof();
}

bool EditorHost::StartAt(const std::wstring& file, bool verify)
{
    std::ifstream input{std::filesystem::path(file)};
    std::array<float, 3> position{};
    for (auto& axis : position)
        if (!(input >> axis) || !std::isfinite(axis) || std::abs(axis) > 524288) return false;
    auto actors = Field<scct::ScctTArray>(EditorLevel(), LevelActors);
    if (actors.ArrayNum < 1 || actors.ArrayNum > 200000 ||
        !scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object))) return false;
    Object start = nullptr;
    auto type = ue::FindClass("EchelonPlayerStart");
    for (auto actor : std::span(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum)))
        if (actor && ue::IsA(actor, type))
        {
            if (start) return false;
            start = actor;
        }
    if (!start) return false;
    spdlog::info("Gameplay: {} start {} {} {}", NameOf(start), position[0], position[1], position[2]);
    return RoutineValue(ue::Reference(start), "Location", "StructProperty", position, verify);
}

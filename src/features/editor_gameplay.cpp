#include "stdafx.h"
#include "editor_launch.hpp"
#include "scctedit/objects.hpp"
#include "scctedit/catalog.hpp"
#include <set>
#include "scctedit/properties.hpp"
#include "ue_reflect.hpp"
#include <fstream>

using namespace EditorObjects;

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
    bool PropertyValue(ue::ObjectRef info, const char* name, const char* kind, T expected, bool verify)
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
        return PropertyValue(info, "Point", "ObjectProperty", stop.point, true) &&
            PropertyValue(info, "SleepTime", "FloatProperty", float(stop.wait), verify) &&
            PropertyValue(info, "RandomStopPercentage", "FloatProperty", 1.f, verify) &&
            PropertyValue(info, "WaitFocus", "ObjectProperty", stop.focus, verify) &&
            PropertyValue(info, "Anim", "NameProperty", stop.anim, verify) &&
            PropertyValue(info, "AnimPercent", "IntProperty", stop.anim ? 100 : 0, verify) &&
            PropertyValue(info, "Cycle", "IntProperty", stop.anim ? 1 : 0, verify);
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
        auto make = reinterpret_cast<Object(__cdecl*)(Object)>(EditorHost::ScctEd(&ScctEdLocate::Addresses::patrolInfo));
        if (!make) return false;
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

    template<class T>
    scct::ScctTArray* LevelArray(Object levelInfo, const char* field, const char* structure)
    {
        for (auto cls = ClassOf(levelInfo); cls; cls = Field<Object>(cls, FieldSuper))
            for (auto p = Field<Object>(cls, StructChildren); p; p = Field<Object>(p, FieldNext))
            {
                if (strcmp(NameOf(p), field) || strcmp(NameOf(ClassOf(p)), "ArrayProperty")) continue;
                auto inner = Field<Object>(p, 0x54);
                auto size = Field<uint16_t>(inner, 0x36);
                auto offset = Field<uint16_t>(p, PropertyOffset);
                spdlog::info("Patrol: inner={} size={} offset={}", NameOf(ClassOf(inner)), size, offset);
                if (size != sizeof(T) || strcmp(NameOf(ClassOf(inner)), "StructProperty") ||
                    strcmp(NameOf(Field<Object>(inner, 0x54)), structure) ||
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
    auto actors = Field<scct::ScctTArray>(CurrentLevel(), LevelActors);
    if (!(input >> name) || actors.ArrayNum < 1 || actors.ArrayNum > 200000 ||
        !scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object))) return false;
    std::span level(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum));
    auto routes = LevelArray<Route>(level.front(), "Patrols", "sPatrol");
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
    bool ObjectivePattern(Object level, bool verify)
    {
        struct PatternInfo
        {
            int id;
            const ue::UClass* type;
            int noStop;
            Object instance;
        };
        auto patterns = LevelArray<PatternInfo>(level, "Patterns", "PatternInfo");
        PatternInfo objective{ExistingName("Objectives"), ue::FindClass("EchelonPattern.P_01_Lighthouse_Objectives")};
        spdlog::info("Gameplay: level={} patterns={} objective={} class={}", NameOf(level),
                     patterns ? patterns->ArrayNum : -1, objective.id, NameOf(objective.type));
        if (!patterns || objective.id <= 0 || !objective.type) return false;
        if (!verify) return patterns->ArrayNum == 0 && Append(*patterns, std::span(&objective, 1));
        auto first = Field<PatternInfo>(patterns->Data, 0);
        return patterns->ArrayNum == 1 && first.id == objective.id && first.type == objective.type;
    }

    bool NavigationMesh(std::span<Object> actors, const std::string& tag, bool verify)
    {
        auto actor = TaggedActor(tag, actors, "Engine.NavMeshActor");
        if (!actor) return false;
        auto ref = ue::Reference(actor);
        auto field = ue::FindProperty(ref.type, "NavMesh", "ObjectProperty");
        auto mesh = ue::Read<Object>(ref.Open(), field);
        if (!mesh) return false;
        if (!verify)
        {
            // SCCTEd 1.0 uses this factory for STATICMESH ADD NAV=TRUE.
            auto create = reinterpret_cast<int(__cdecl*)(Object, Object, const char*)>(
                EditorHost::ScctEd(&ScctEdLocate::Addresses::navMeshFactory));
            if (*mesh || !create) return false;
            if (!create(CurrentLevel(), actor, "Gameplay")) return false;
            mesh = ue::Read<Object>(ref.Open(), field);
        }
        if (!mesh || !*mesh || !ue::IsA(*mesh, ue::FindClass("Engine.ENavMesh"))) return false;
        spdlog::info("Gameplay: {}.NavMesh -> {}", NameOf(actor), NameOf(*mesh));
        return true;
    }

    bool GoalNavigation(std::span<Object> actors, const std::string& pawn, const std::string& nav, bool verify)
    {
        auto actor = TaggedActor(pawn, actors, "Engine.Pawn");
        auto target = TaggedActor(nav, actors, "Engine.NavMeshActor");
        if (!actor || !target) return false;
        auto ref = ue::Reference(actor);
        for (auto name : {"Default", "PostSearch", "PostAttack"})
        {
            auto goal = ue::FindProperty(ref.type, name, "StructProperty");
            auto field = ue::FindMember(goal, "Nav", "ObjectProperty");
            auto value = ue::Read<Object>(ref.Open(), field);
            if (!value || (*value && *value != target)) return false;
            if (verify && *value != target) return false;
            if (!verify) std::memcpy(actor + field.offset, &target, sizeof target);
        }
        spdlog::info("Gameplay: {} goals use {}", NameOf(actor), NameOf(target));
        return true;
    }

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
        {"EGameplayObject", "AIZone", "EAIZone"},
        {"Pawn", "CurrentEAIZone", "EAIZone"},
        {"EAIVolume", "AssociatedEAIZone", "EAIZone"},
        {"ESwingingDoor", "FrontOpener", "EKeyPad"},
        {"EKeyPad", "LinkedDoor", "ESwingingDoor"},
    };

    bool CheckAlertLayout(ue::ObjectRef zone, int members)
    {
        auto layout = ue::FindProperty(zone.type, "AlertLayout", "StructProperty");
        if (layout.offset < 0 || layout.arrayDim != 4) return false;
        layout.arrayDim = 1;
        auto behaviors = ue::FindMember(layout, "NewBehaviors", "ArrayProperty");
        if (behaviors.offset < 0) return false;
        for (int stage = 0; stage < 4; ++stage)
        {
            auto values = ue::Read<scct::ScctTArray>(zone.Open(), behaviors);
            if (!values || values->ArrayNum != members || values->ArrayMax < members || !values->Data)
            {
                spdlog::error("Gameplay: alert stage {} needs {} member behaviors", stage, members);
                return false;
            }
            behaviors.offset += layout.elementSize;
        }
        spdlog::info("Gameplay: verified four alert stages for {} members", members);
        return true;
    }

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
        if (verify && std::string_view(relation.property) == "Members" &&
            !CheckAlertLayout(ref, current->ArrayNum)) return false;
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
    auto actors = Field<scct::ScctTArray>(CurrentLevel(), LevelActors);
    if (!input || actors.ArrayNum < 1 || actors.ArrayNum > 200000 ||
        !scct::IsReadable(actors.Data, actors.ArrayNum * sizeof(Object))) return false;
    std::span level(static_cast<Object*>(actors.Data), size_t(actors.ArrayNum));
    std::string from, field, to;
    while (input >> from)
    {
        if (!(input >> field >> to)) return false;
        if (field == "NavMesh" && to == "Build")
        {
            if (!NavigationMesh(level, from, verify)) return false;
            continue;
        }
        if (field == "GoalNav")
        {
            if (!GoalNavigation(level, from, to, verify)) return false;
            continue;
        }
        if (from == "LevelInfo" && field == "Patterns" && to == "Objectives")
        {
            if (!ObjectivePattern(level.front(), verify)) return false;
            continue;
        }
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
    auto actors = Field<scct::ScctTArray>(CurrentLevel(), LevelActors);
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
    return PropertyValue(ue::Reference(start), "Location", "StructProperty", position, verify);
}

bool EditorHost::World(const std::wstring& file)
{
    std::ostringstream rows;
    if (file.empty() || !EditorCatalog::World(CurrentLevel(), rows))
    {
        spdlog::error("EditorCommands: PLUGIN WORLD needs FILE= and a loaded level with a model");
        return false;
    }
    // The zones' lighting as the level holds it, LevelInfo's too (the zone of places no ZoneInfo claims; Open Map's T3D
    // copy leaves the LevelInfo out): ZONEPROP <actor> <property>=<text>
    static const std::set<std::string> zoneKeys{"AmbientHue", "AmbientSaturation", "AmbientBrightness", "bDistanceFog",
        "DistanceFogColor", "DistanceFogStart", "DistanceFogEnd", "InteriorZone"};
    EditorCatalog::Array actors(CurrentLevel(), LevelActors, sizeof(Object));
    for (int i = 0; i < actors.values.ArrayNum; ++i)
    {
        auto actor = Raw<Object>(actors.At(i), 0);
        if (!actor || !EditorCatalog::Derives(ClassOf(actor), "ZoneInfo")) continue;
        EditorProperties::Visit(actor, [&](const EditorProperties::Item& item, uint32_t) {
            if (!zoneKeys.contains(item.name)) return false;
            std::string value;
            for (wchar_t c : item.Read()) value += c > 31 && c < 127 ? static_cast<char>(c) : '?';
            rows << "ZONEPROP " << NameOf(actor) << ' ' << item.name << '=' << value << '\n';
            return false;
        });
    }
    auto text = rows.str();
    std::ofstream out(std::filesystem::path(file), std::ios::binary);
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) return false;
    spdlog::info("EditorCommands: PLUGIN WORLD wrote {} bytes", text.size());
    return true;
}

#pragma once
#include "objects.hpp"
#include <sstream>
#include <iomanip>
#include <span>

namespace EditorCatalog
{
    using namespace EditorObjects;

    inline bool Derives(Object cls, std::string_view root)
    {
        for (int i = 0; cls && i < 64; ++i, cls = Field<Object>(cls, FieldSuper))
            if (NameOf(cls) == root) return true;
        return false;
    }

    inline std::span<Object> Loaded()
    {
        const auto& objects = scct::GObjObjects;
        if (objects.ArrayNum <= 0 || objects.ArrayNum > 4000000 ||
            !scct::IsReadable(objects.Data, size_t(objects.ArrayNum) * sizeof(Object))) return {};
        return {static_cast<Object*>(objects.Data), size_t(objects.ArrayNum)};
    }

    inline const char* Kind(Object cls)
    {
        if (Derives(cls, "StaticMesh")) return "Mesh";
        if (Derives(cls, "Material")) return "Material";
        if (Derives(cls, "Sound")) return "Sound";
        return nullptr;
    }

    // Same four class tests as SCCTEd's AddActor (Steam SCCTEd.dll + BD4C8).
    inline bool Placeable(Object cls)
    {
        auto flags = Field<uint32_t>(cls, 0x284);
        return (flags & 0x200) && !(flags & (1 | 8 | 0x20000));
    }

    template<class Path>
    std::string List(Path path)
    {
        std::ostringstream rows;
        std::map<Object, const char*> kinds;
        for (auto object : Loaded())
        {
            if (!object) continue;
            auto cls = ClassOf(object);
            if (std::string_view(NameOf(cls)) == "Class")
            {
                if (Derives(object, "Actor"))
                    rows << "Class " << NameOf(object) << ' ' << NameOf(Field<Object>(object, FieldSuper))
                         << ' ' << Placeable(object) << '\n';
                continue;
            }
            auto [it, fresh] = kinds.try_emplace(cls);
            if (fresh) it->second = Kind(cls);
            if (it->second) rows << it->second << ' ' << path(object) << " " << NameOf(cls) << " 1\n";
        }
        return rows.str();
    }

    template<class Path>
    bool Current(Object editor, const std::string& kind, const std::string& name, Path path)
    {
        if (!editor || (kind != "Material" && kind != "Mesh")) return false;
        auto leaf = name.substr(name.rfind('.') + 1);
        for (auto object : Loaded())
        {
            if (!object || leaf != NameOf(object)) continue;
            auto type = Kind(ClassOf(object));
            if (type && kind == type && name == path(object))
                return Store(editor, kind == "Mesh" ? 0x18C : 0x188, object);
        }
        return false;
    }

    // SCCTEd's BSP-to-polygon conversion (+E2100). Each convex node references a
    // slice of the vertex pool and shares a texture basis with its master surface.
    struct Array
    {
        scct::ScctTArray values;
        size_t stride;
        Array(Object model, size_t offset, size_t width) : values(Field<scct::ScctTArray>(model, offset)), stride(width)
        {
            if (values.ArrayNum < 0 || values.ArrayNum > 4000000 ||
                !scct::IsReadable(values.Data, size_t(values.ArrayNum) * width)) values.ArrayNum = 0;
        }
        Object At(int index) const
        {
            if (index < 0 || index >= values.ArrayNum) return nullptr;
            return static_cast<Object>(values.Data) + index * stride;
        }
    };

    // Builder is the reserved level actor at index one (MAP BRUSH GET, +19887A).
    // SCCTEd's FPoly holds at most 16 vertices between +30 and PolyFlags at +F0.
    template<class Path>
    bool Builder(Object level, size_t location, Path path, std::ostringstream& rows)
    {
        Array actors(level, LevelActors, sizeof(Object));
        auto builder = Field<Object>(actors.At(1), 0);
        if (!location || !Derives(ClassOf(builder), "Brush")) return false;
        auto model = Field<Object>(builder, 0x190);
        Array polys(Field<Object>(model, 0x54), 0x28, 0x1A0);
        if (!polys.values.ArrayNum || polys.values.ArrayNum > 65536) return false;
        rows << std::setprecision(9);
        for (int k = 0; k < 3; ++k) rows << Field<float>(builder, location + 4 * k) << ' ';
        rows << '\n';
        for (int i = 0; i < polys.values.ArrayNum; ++i)
        {
            auto poly = polys.At(i);
            int count = Raw<int>(poly, 0x100);
            if (count < 3 || count > 16) return false;
            auto texture = Raw<Object>(poly, 0xF8);
            rows << (texture ? path(texture) : "-") << ' ' << count;
            rows << ' ' << Raw<uint32_t>(poly, 0xF0);
            for (auto offset : {0, 0x18, 0x24})
                for (int k = 0; k < 3; ++k) rows << ' ' << Raw<float>(poly, offset + 4 * k);
            for (int j = 0; j < count * 3; ++j) rows << ' ' << Raw<float>(poly, 0x30 + 4 * j);
            rows << '\n';
        }
        return true;
    }

    inline float Texel(Object p, Object base, Object axis)
    {
        float value = 0;
        for (int i = 0; i < 12; i += 4)
            value += (Raw<float>(p, i) - Raw<float>(base, i)) * Raw<float>(axis, i);
        return value;
    }

    inline void Geometry(Object model, std::ostringstream& rows)
    {
        Array nodes(model, 0x58, 128), pool(model, 0x68, 8), points(model, 0x88, 12);
        Array vectors(model, 0x78, 12), surfaces(model, 0x98, 0x7C);
        rows << std::setprecision(9);
        for (int i = 0; i < nodes.values.ArrayNum; ++i)
        {
            auto node = nodes.At(i);
            int count = Raw<uint8_t>(node, 0x5E);
            int start = Raw<int>(node, 0x20), index = Raw<int>(node, 0x24);
            auto face = surfaces.At(index);
            if (!face || count < 3 || start < 0 || start > pool.values.ArrayNum - count) continue;
            auto origin = points.At(Raw<int>(face, 8));
            auto u = vectors.At(Raw<int>(face, 0x10)), v = vectors.At(Raw<int>(face, 0x14));
            if (!origin || !u || !v) continue;
            rows << "P " << index;
            for (int j = 0; j < count; ++j)
            {
                auto p = points.At(Raw<int>(pool.At(start + j), 0));
                if (!p) break;
                rows << ' ' << Raw<float>(p, 0) << ' ' << Raw<float>(p, 4) << ' ' << Raw<float>(p, 8)
                     << ' ' << Texel(p, origin, u) << ' ' << Texel(p, origin, v);
            }
            rows << '\n';
        }
    }

    // POLY SETTEXTURE (+D5FE1) and UpdateMaster (+E4C73) use these FBspSurf fields.
    inline bool Surfaces(Object level, int index, std::ostringstream& rows)
    {
        constexpr size_t stride = 0x7C;
        constexpr uint32_t selected = 0x02000000;
        auto model = Field<Object>(level, 0x80);
        if (std::string_view(NameOf(ClassOf(model))) != "Model") return false;
        auto surfaces = Field<scct::ScctTArray>(model, 0x98);
        if (surfaces.ArrayNum < 0 || surfaces.ArrayNum > 1000000 || index >= surfaces.ArrayNum ||
            (surfaces.ArrayNum && !scct::IsReadable(surfaces.Data, size_t(surfaces.ArrayNum) * stride))) return false;
        for (int i = 0; i < surfaces.ArrayNum; ++i)
        {
            auto face = static_cast<Object>(surfaces.Data) + i * stride;
            auto flags = Raw<uint32_t>(face, 4);
            if (index >= 0)
                Store(face, 4, i == index ? flags | selected : flags & ~selected);
            else
                rows << i << ' ' << (Raw<Object>(face, 0x20) ? NameOf(Raw<Object>(face, 0x20)) : "None") << ' ' << Raw<int>(face, 0x1C)
                     << ' ' << flags << ' ' << (Raw<Object>(face, 0) ? NameOf(Raw<Object>(face, 0)) : "None") << '\n';
        }
        if (index < 0) Geometry(model, rows);
        return true;
    }

    inline void Hex(std::ostringstream& rows, Object at, size_t size)
    {
        static constexpr char digits[] = "0123456789abcdef";
        for (size_t i = 0; i < size; ++i)
            rows << digits[at[i] >> 4] << digits[at[i] & 15];
    }

    // PLUGIN WORLD (the engine editor's Open Map): the compiled BSP as SURFACES gives it, then the raw records the
    // engine decodes offline for the zone a point lies in: every node (128 bytes), the model object itself and the
    // level's zone actors by address, so the model's zone table can be matched to them
    inline bool World(Object level, std::ostringstream& rows)
    {
        constexpr size_t nodeSize = 128, modelSize = 0x800;
        if (!Surfaces(level, -1, rows)) return false;
        auto model = Field<Object>(level, 0x80);
        // Each surface's material by its full path (SURFACES gives the bare name): Package.Group.Name
        Array surfaces(model, 0x98, 0x7C);
        for (int i = 0; i < surfaces.values.ArrayNum; ++i)
            if (auto material = Raw<Object>(surfaces.At(i), 0))
            {
                std::string path = NameOf(material);
                auto outer = Field<Object>(material, ObjectOuter);
                for (int depth = 0; outer && depth < 16; ++depth, outer = Field<Object>(outer, ObjectOuter))
                    path = std::string(NameOf(outer)) + '.' + path;
                rows << "T " << i << ' ' << path << '\n';
            }
        Array nodes(model, 0x58, nodeSize);
        rows << "NODES " << nodes.values.ArrayNum << ' ' << nodeSize << '\n';
        for (int i = 0; i < nodes.values.ArrayNum; ++i)
        {
            rows << "N " << i << ' ';
            Hex(rows, nodes.At(i), nodeSize);
            rows << '\n';
        }
        if (!scct::IsReadable(model, modelSize)) return false;
        rows << "MODEL " << std::hex << reinterpret_cast<uintptr_t>(model) << std::dec << ' ';
        Hex(rows, model, modelSize);
        rows << '\n';
        Array actors(level, LevelActors, sizeof(Object));
        for (int i = 0; i < actors.values.ArrayNum; ++i)
        {
            auto actor = Raw<Object>(actors.At(i), 0);
            if (actor && Derives(ClassOf(actor), "ZoneInfo"))
                rows << "ZONEACTOR " << std::hex << reinterpret_cast<uintptr_t>(actor) << std::dec << ' ' << NameOf(actor) << '\n';
        }
        return true;
    }
}

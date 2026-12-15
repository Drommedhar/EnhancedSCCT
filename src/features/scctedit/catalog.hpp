#pragma once
#include "objects.hpp"
#include <sstream>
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
                rows << i << ' ' << NameOf(Raw<Object>(face, 0x20)) << ' ' << Raw<int>(face, 0x1C)
                     << ' ' << flags << ' ' << NameOf(Raw<Object>(face, 0)) << '\n';
        }
        return true;
    }
}

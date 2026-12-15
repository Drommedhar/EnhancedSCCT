#pragma once
#include "objects.hpp"
#include <iomanip>
#include <cmath>

// Steam SCCT UProperty virtuals and SCCTEd's own Edit Properties transaction.
// All access is synchronous on the editor thread, including scratch value destruction.
namespace EditorProperties
{
    using namespace EditorObjects;

    template<class R, class... Args>
    R Invoke(Object self, size_t offset, Args... args)
    {
        auto method = Raw<R(__thiscall*)(Object, Args...)>(Raw<Object>(self, 0), offset);
        return method(self, args...);
    }

    struct Item
    {
        Object field, data;
        std::string name, type;
        uint16_t size;
        int index;
        bool editable;

        std::string Options() const
        {
            if (type != "ByteProperty") return {};
            auto names = Field<scct::ScctTArray>(Field<Object>(field, 0x54), 0x34);
            std::string result;
            if (names.ArrayNum > 256 || names.ArrayNum <= 0 ||
                !scct::IsReadable(names.Data, names.ArrayNum * sizeof(int))) return result;
            for (int i = 0; i < names.ArrayNum; ++i)
            {
                auto nameText = scct::NameAnsi(static_cast<int*>(names.Data)[i]);
                if (!nameText) return {};
                if (i) result += ' ';
                result += nameText;
            }
            return result;
        }

        std::wstring Read() const
        {
            static thread_local std::vector<wchar_t> text(1024 * 1024);
            text[0] = 0;
            Invoke<void>(field, 0x88, text.data(), data, data, 2);
            return text.data();
        }

        bool Write(Object actor, const std::wstring& value) const
        {
            auto editor = static_cast<Object>(EditorHost::EditorEngine());
            auto trans = Field<Object>(editor, 0x198);
            if (!editable || !trans || value.empty() || value.size() > 65535) return false;
            if (type == "FloatProperty")
            {
                wchar_t* tail = nullptr;
                auto number = std::wcstof(value.c_str(), &tail);
                if (!std::isfinite(number) || *tail) return false;
            }
            std::vector<uint8_t> scratch(size_t(size) * Field<uint16_t>(field, 0x34));
            // Preserve unspecified struct members and other flags in a packed boolean word.
            if (type == "BoolProperty") std::memcpy(scratch.data(), data, size);
            if (type == "StructProperty")
                Invoke<void>(field, 0x9c, scratch.data(), data - index * size, Object{});
            auto destination = scratch.data() + (type == "StructProperty" ? index * size : 0);
            auto end = Invoke<const wchar_t*>(field, 0x8c, value.c_str(), destination, 2);
            bool ok = end && end == value.c_str() + value.size();
            if (ok)
            {
                Invoke<void>(trans, 0x64, L"Edit Properties", 1);
                Invoke<void>(actor, 0x1c);
                std::swap_ranges(destination, destination + size, data);
                Invoke<void>(trans, 0x68);
            }
            Invoke<void>(field, 0xa0, scratch.data());
            return ok;
        }
    };

    template<class Visitor>
    void Visit(Object actor, Visitor visit)
    {
        auto cls = ClassOf(actor);
        auto extent = Field<uint32_t>(cls, 0x4c);
        if (extent > 0x100000 || !scct::IsReadable(actor, extent)) return;
        for (; cls; cls = Field<Object>(cls, FieldSuper))
        {
            for (auto p = Field<Object>(cls, StructChildren); p; p = Field<Object>(p, FieldNext))
            {
                std::string type = NameOf(ClassOf(p));
                static const std::set<std::string> types{"BoolProperty", "IntProperty", "ByteProperty", "FloatProperty",
                    "NameProperty", "StrProperty", "ObjectProperty", "ClassProperty", "ArrayProperty", "StructProperty"};
                if (!types.contains(type)) continue;
                auto offset = Field<uint16_t>(p, PropertyOffset);
                auto size = Field<uint16_t>(p, 0x36);
                auto dim = Field<uint16_t>(p, 0x34);
                auto flags = Field<uint32_t>(p, 0x38);
                if (!size || offset < 0x28 || offset + uint32_t(size) * dim > extent) continue;
                for (int i = 0; i < dim; ++i)
                {
                    std::string name = NameOf(p);
                    if (dim > 1) name += std::format("({})", i);
                    // Location, StaticMesh and DrawScale are script const but editor writable.
                    bool editable = !(flags & 0x1000) && ((flags & 1) || !(flags & 2));
                    if (visit(Item{p, actor + offset + i * size, name, type, size, i, editable}, flags)) return;
                }
            }
        }
    }
}

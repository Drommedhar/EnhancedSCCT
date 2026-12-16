#pragma once

// Finds the SCCTEd.dll functions and globals the mod calls in any SCCTEd build. SCCTEd.dll is prebuilt and only exports
// SCCTEd_Register and SCCTEd_Report, and its builds differ: the GitHub release (Enhanced-SCCT-v1.0.7z) moved every
// function of the earlier preview build. Each address is found by a byte pattern of code both builds share. When a
// pattern does not match once, a table of the known builds (PE timestamp and image size) supplies the RVA. An unknown
// build with a failed pattern reports what is missing and the mod leaves that feature off.
//
// Pure over an image view, so tools/sced_locate_test.cpp checks it against SCCTEd.dll files without loading them.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ScctEdLocate
{
    // A PE image laid out at its RVAs. `base` is what absolute addresses inside it are relative to: the module address
    // for the loaded DLL (relocated), the preferred ImageBase for a file mapped by hand (not relocated).
    struct Image
    {
        const uint8_t* data = nullptr;
        size_t size = 0;
        uintptr_t base = 0;
        uint32_t textBegin = 0;
        uint32_t textEnd = 0;
        uint32_t timestamp = 0;
        uint32_t imageSize = 0;

        bool Has(uint32_t rva, size_t bytes) const { return rva <= size && bytes <= size - rva; }
        bool InText(uint32_t rva) const { return rva >= textBegin && rva < textEnd; }

        uint32_t U32(uint32_t rva) const
        {
            uint32_t value = 0;
            if (Has(rva, sizeof value))
                std::memcpy(&value, data + rva, sizeof value);
            return value;
        }

        // An absolute address stored at `rva`, as an RVA; nullopt if it points outside the image
        std::optional<uint32_t> Absolute(uint32_t rva) const
        {
            uint64_t va = U32(rva);
            if (va < base || va - base >= size)
                return std::nullopt;
            return static_cast<uint32_t>(va - base);
        }

        // The target of the rel32 CALL or JMP whose opcode is at `rva`
        std::optional<uint32_t> Relative(uint32_t rva) const
        {
            if (!Has(rva, 5))
                return std::nullopt;
            int64_t target = int64_t(rva) + 5 + static_cast<int32_t>(U32(rva + 1));
            if (target < 0 || uint64_t(target) >= size)
                return std::nullopt;
            return static_cast<uint32_t>(target);
        }
    };

    // Reads the headers of an image laid out at its RVAs (a loaded module, or a file copied section by section)
    inline std::optional<Image> Parse(const uint8_t* data, size_t size, uintptr_t base)
    {
        auto u16 = [&](size_t at) { uint16_t v = 0; if (at + 2 <= size) std::memcpy(&v, data + at, 2); return v; };
        auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= size) std::memcpy(&v, data + at, 4); return v; };
        if (!data || size < 0x40 || u16(0) != 0x5A4D)
            return std::nullopt;
        size_t nt = u32(0x3C);
        if (nt > size - 0x18 || u32(nt) != 0x00004550)
            return std::nullopt;
        size_t file = nt + 4;
        uint16_t sections = u16(file + 2);
        uint16_t optionalSize = u16(file + 16);
        size_t optional = file + 20;
        if (u16(optional) != 0x10B)                              // PE32
            return std::nullopt;
        Image image{data, size, base};
        image.timestamp = u32(file + 4);
        image.imageSize = u32(optional + 56);
        size_t table = optional + optionalSize;
        for (uint16_t i = 0; i < sections; ++i)
        {
            size_t header = table + i * 40;
            if (header + 40 > size)
                return std::nullopt;
            uint32_t characteristics = u32(header + 36);
            if (std::memcmp(data + header, ".text", 5) == 0 || (characteristics & 0x20000000))
            {
                image.textBegin = u32(header + 12);
                image.textEnd = image.textBegin + u32(header + 8);
                break;
            }
        }
        if (!image.textEnd || image.textEnd > size || image.textBegin >= image.textEnd)
            return std::nullopt;
        return image;
    }

    // Every start of `pattern` ("8B 4D ? 89") in the image's code, at most `limit`
    inline std::vector<uint32_t> Find(const Image& image, std::string_view pattern, size_t limit = 2)
    {
        std::vector<int> bytes;
        for (size_t i = 0; i < pattern.size();)
        {
            if (pattern[i] == ' ') { ++i; continue; }
            if (pattern[i] == '?') { bytes.push_back(-1); ++i; continue; }
            bytes.push_back(std::stoi(std::string(pattern.substr(i, 2)), nullptr, 16));
            i += 2;
        }
        std::vector<uint32_t> found;
        if (bytes.empty() || image.textEnd - image.textBegin < bytes.size())
            return found;
        for (uint32_t at = image.textBegin; at + bytes.size() <= image.textEnd; ++at)
        {
            size_t k = 0;
            while (k < bytes.size() && (bytes[k] < 0 || image.data[at + k] == bytes[k]))
                ++k;
            if (k == bytes.size())
            {
                found.push_back(at);
                if (found.size() >= limit)
                    break;
            }
        }
        return found;
    }

    inline std::optional<uint32_t> Unique(const Image& image, std::string_view pattern)
    {
        auto found = Find(image, pattern);
        if (found.size() != 1)
            return std::nullopt;
        return found[0];
    }

    inline bool Starts(const Image& image, uint32_t rva, std::string_view pattern)
    {
        auto at = Find(Image{image.data, image.size, image.base, rva, std::min<uint32_t>(rva + 64, image.textEnd)},
                       pattern, 1);
        return !at.empty() && at[0] == rva;
    }

    // UEditorEngine::Exec's body: ParseCommand(&Str, TEXT(...)) with the command in EBP. Both builds have it within
    // the first 0x20 bytes.
    constexpr std::string_view ExecBody = "8D 44 24 08 56 8B 35 ? ? ? ? 57 68 ? ? ? ? 50 8B F9 89 6C 24 18 FF D6";

    inline bool LooksLikeExec(const Image& image, uint32_t rva)
    {
        if (!image.InText(rva))
            return false;
        auto found = Find(Image{image.data, image.size, image.base, rva, std::min<uint32_t>(rva + 0x40, image.textEnd)},
                          ExecBody, 1);
        return !found.empty() && found[0] - rva < 0x20;
    }

    struct Addresses
    {
        uint32_t editorGlobal = 0;      // UEditorEngine* GEditor
        uint32_t exec = 0;              // UEditorEngine::Exec, slot 0 of the FExec vtable at this+0x28
        uint32_t patrolInfo = 0;        // Patrol Tool's MakePatrolInfo(EInfoPoint*)
        uint32_t navMeshFactory = 0;    // STATICMESH ADD NAV=TRUE's nav mesh factory
        uint32_t csg = 0;               // the brush CSG entry BRUSH ADD and SUBTRACT call
        uint32_t objectImports = 0;    // FName constructor and UObject creation imports
        uint32_t errorOutput = 0;
        std::string build;              // the known build's name, or "unknown"
        std::vector<std::string> fromTable;
        std::vector<std::string> missing;
    };

    struct KnownBuild
    {
        const char* name;
        uint32_t timestamp;
        uint32_t imageSize;
        uint32_t editorGlobal, exec, patrolInfo, navMeshFactory, csg, objectImports, errorOutput;
    };

    // SCCTEd builds seen so far. The GitHub release is what users get from EnhancedLauncher.exe.
    constexpr std::array<KnownBuild, 2> KnownBuilds{{
        {"Enhanced SCCT v1.0 GitHub release (3,449,344 bytes)", 0x6B1CDBC0, 0x407000,
         0x28190C, 0x14A60, 0x170EC0, 0x133C00, 0xE3170, 0x262C2C, 0x263234},
        {"Enhanced SCCT v1.0 preview (3,437,056 bytes)", 0x6B135FFC, 0x404000,
         0x27F90C, 0x15C60, 0x16F5A0, 0x131A70, 0xE0EA0, 0x25FD4C, 0x260354},
    }};

    inline const KnownBuild* Known(const Image& image)
    {
        for (auto& build : KnownBuilds)
            if (build.timestamp == image.timestamp && build.imageSize == image.imageSize)
                return &build;
        return nullptr;
    }

    // The patterns alone, without the table
    inline Addresses Scan(const Image& image)
    {
        Addresses found;

        // The end of UEditorEngine's constructor: this->field_F4 = 1; GEditor = this; with the FExec vtable stored at
        // this+0x28 earlier in the same function
        if (auto store = Unique(image, "C7 86 F4 00 00 00 01 00 00 00 89 35 ? ? ? ? 5E C3"))
        {
            if (auto global = image.Absolute(*store + 12))
                found.editorGlobal = *global;
            uint32_t from = *store > 0x100 ? *store - 0x100 : 0;
            auto vtables = Find(Image{image.data, image.size, image.base, std::max(from, image.textBegin), *store},
                                "C7 46 28 ? ? ? ?");
            if (vtables.size() == 1)
                if (auto vtable = image.Absolute(vtables[0] + 3))
                    if (auto exec = image.Absolute(*vtable); exec && LooksLikeExec(image, *exec))
                        found.exec = *exec;
        }

        if (auto patrol = Unique(image, "A1 ? ? ? ? 53 56 57 8B 80 80 01 00 00 8B 7C 24 10 8B 70 18 E8 ? ? ? ? 8B D8 "
                                        "83 FE FF 75 08 FF 15 ? ? ? ? 8B F0 8B 0D ? ? ? ? 6A 00 FF 31 6A 00 6A 00 "
                                        "6A 00 56 53 FF 15"))
            found.patrolInfo = *patrol;

        // The STATICMESH ADD NAV=TRUE handler: factory(level, actor, "STATICMESH ADD NAV=TRUE")
        if (auto call = Unique(image, "8B 8F 80 01 00 00 85 C9 74 0F 68 ? ? ? ? 50 51 E8 ? ? ? ?"))
        {
            constexpr std::string_view text = "STATICMESH ADD NAV=TRUE";
            auto label = image.Absolute(*call + 11);
            auto target = image.Relative(*call + 17);
            if (label && image.Has(*label, text.size() + 1) &&
                std::memcmp(image.data + *label, text.data(), text.size() + 1) == 0 && target && image.InText(*target))
                found.navMeshFactory = *target;
        }

        // BRUSH ADD/SUBTRACT: csg(this, builder, level->Model, 0, operation, 0, 1)
        if (auto call = Unique(image, "6A 01 1B C0 8B CF 83 C0 02 50 8B 87 80 01 00 00 FF 74 24 ? FF B0 80 00 00 00 "
                                      "56 E8 ? ? ? ?"))
            if (auto target = image.Relative(*call + 27);
                target && Starts(image, *target, "55 8B EC 83 E4 F0 81 EC B8 02 00 00 56 57 8B 7D 08"))
                found.csg = *target;

        return found;
    }

    // The patterns, then the table for anything a pattern did not find
    inline Addresses Locate(const Image& image)
    {
        auto found = Scan(image);
        auto known = Known(image);
        if (known)
        {
            found.objectImports = known->objectImports;
            found.errorOutput = known->errorOutput;
        }
        found.build = known ? known->name : "unknown";
        auto fill = [&](uint32_t& value, uint32_t table, const char* name) {
            if (value)
                return;
            if (known && table)
            {
                value = table;
                found.fromTable.emplace_back(name);
            }
            else
                found.missing.emplace_back(name);
        };
        fill(found.editorGlobal, known ? known->editorGlobal : 0, "GEditor");
        fill(found.exec, known ? known->exec : 0, "UEditorEngine::Exec");
        fill(found.patrolInfo, known ? known->patrolInfo : 0, "MakePatrolInfo");
        fill(found.navMeshFactory, known ? known->navMeshFactory : 0, "nav mesh factory");
        fill(found.csg, known ? known->csg : 0, "brush CSG");
        return found;
    }
}

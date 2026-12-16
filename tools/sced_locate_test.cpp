// Tests src/features/sced_locate.hpp.
//   sced_locate_test.exe                      synthetic images only
//   sced_locate_test.exe <SCCTEd.dll> ...     also each SCCTEd.dll: every address found by pattern, equal to the table
// A DLL is read as a file and laid out section by section here; it is never loaded or run.
#include "../src/features/sced_locate.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    int failures = 0;

    void Check(bool ok, const std::string& what)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", what.c_str());
        if (!ok)
            ++failures;
    }

    void Put32(std::vector<uint8_t>& image, size_t at, uint32_t value) { std::memcpy(image.data() + at, &value, 4); }
    void Put16(std::vector<uint8_t>& image, size_t at, uint16_t value) { std::memcpy(image.data() + at, &value, 2); }

    void PutBytes(std::vector<uint8_t>& image, size_t at, std::string_view pattern, uint8_t wildcard = 0)
    {
        for (size_t i = 0; i < pattern.size();)
        {
            if (pattern[i] == ' ') { ++i; continue; }
            if (pattern[i] == '?') { image[at++] = wildcard; ++i; continue; }
            image[at++] = static_cast<uint8_t>(std::stoi(std::string(pattern.substr(i, 2)), nullptr, 16));
            i += 2;
        }
    }

    // A file's sections at their RVAs, as the loader would place them (without relocations or imports)
    std::vector<uint8_t> MapFile(const std::string& path, uintptr_t& preferredBase)
    {
        std::ifstream in(path, std::ios::binary);
        std::vector<uint8_t> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto u16 = [&](size_t at) { uint16_t v = 0; if (at + 2 <= file.size()) std::memcpy(&v, file.data() + at, 2); return v; };
        auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= file.size()) std::memcpy(&v, file.data() + at, 4); return v; };
        if (file.size() < 0x40 || u16(0) != 0x5A4D)
            return {};
        size_t nt = u32(0x3C), optional = nt + 24;
        preferredBase = u32(optional + 28);
        std::vector<uint8_t> image(u32(optional + 56));
        size_t headers = std::min<size_t>(u32(optional + 60), std::min(image.size(), file.size()));
        std::memcpy(image.data(), file.data(), headers);
        size_t table = optional + u16(nt + 4 + 16);
        for (uint16_t i = 0; i < u16(nt + 6); ++i)
        {
            size_t h = table + i * 40;
            uint32_t rva = u32(h + 12), raw = u32(h + 16), rawPointer = u32(h + 20);
            size_t n = std::min<size_t>(raw, std::min(file.size() - std::min<size_t>(rawPointer, file.size()),
                                                      image.size() - std::min<size_t>(rva, image.size())));
            std::memcpy(image.data() + rva, file.data() + rawPointer, n);
        }
        return image;
    }

    // A minimal PE32 with one .text section at 0x1000, its code holding the patterns the locator looks for
    struct Fake
    {
        static constexpr uintptr_t Base = 0x10000000;
        std::vector<uint8_t> bytes = std::vector<uint8_t>(0x8000, 0xCC);

        Fake(uint32_t timestamp, uint32_t imageSize)
        {
            Put16(bytes, 0, 0x5A4D);
            Put32(bytes, 0x3C, 0x80);
            Put32(bytes, 0x80, 0x00004550);
            Put16(bytes, 0x86, 1);                  // sections
            Put32(bytes, 0x88, timestamp);
            Put16(bytes, 0x94, 0xE0);               // optional header size
            Put16(bytes, 0x98, 0x10B);
            Put32(bytes, 0x98 + 56, imageSize);
            size_t section = 0x98 + 0xE0;
            std::memcpy(bytes.data() + section, ".text", 5);
            Put32(bytes, section + 8, 0x5000);      // virtual size
            Put32(bytes, section + 12, 0x1000);     // RVA
            Put32(bytes, section + 36, 0x60000020);
        }

        uint32_t Va(uint32_t rva) const { return static_cast<uint32_t>(Base + rva); }

        // Everything at fixed RVAs: constructor 0x1100, Exec 0x1400, patrol 0x1600, nav caller 0x1800, nav factory
        // 0x1A00, CSG caller 0x1C00, CSG 0x1E00; the vtable 0x6000, GEditor 0x6100 and the NAV text 0x6200
        void Fill()
        {
            PutBytes(bytes, 0x1100, "56 8B 74 24 08 8B CE");
            PutBytes(bytes, 0x1107, "C7 46 28");
            Put32(bytes, 0x110A, Va(0x6000));
            PutBytes(bytes, 0x1140, "C7 86 F4 00 00 00 01 00 00 00 89 35 ? ? ? ? 5E C3");
            Put32(bytes, 0x1140 + 12, Va(0x6100));
            Put32(bytes, 0x6000, Va(0x1400));
            PutBytes(bytes, 0x1400, "51 53 55 8B 6C 24 10");
            PutBytes(bytes, 0x1407, ScctEdLocate::ExecBody, 0x11);
            PutBytes(bytes, 0x1600, "A1 ? ? ? ? 53 56 57 8B 80 80 01 00 00 8B 7C 24 10 8B 70 18 E8 ? ? ? ? 8B D8 "
                                    "83 FE FF 75 08 FF 15 ? ? ? ? 8B F0 8B 0D ? ? ? ? 6A 00 FF 31 6A 00 6A 00 "
                                    "6A 00 56 53 FF 15", 0x22);
            PutBytes(bytes, 0x1800, "8B 8F 80 01 00 00 85 C9 74 0F 68 ? ? ? ? 50 51 E8 ? ? ? ?");
            Put32(bytes, 0x1800 + 11, Va(0x6200));
            Put32(bytes, 0x1800 + 18, 0x1A00 - (0x1800 + 17 + 5));
            std::memcpy(bytes.data() + 0x6200, "STATICMESH ADD NAV=TRUE", 24);
            PutBytes(bytes, 0x1C00, "6A 01 1B C0 8B CF 83 C0 02 50 8B 87 80 01 00 00 FF 74 24 24 FF B0 80 00 00 00 "
                                    "56 E8 ? ? ? ?");
            Put32(bytes, 0x1C00 + 28, 0x1E00 - (0x1C00 + 27 + 5));
            PutBytes(bytes, 0x1E00, "55 8B EC 83 E4 F0 81 EC B8 02 00 00 56 57 8B 7D 08 8B C1");
        }

        ScctEdLocate::Image View() const { return *ScctEdLocate::Parse(bytes.data(), bytes.size(), Base); }
    };

    void Synthetic()
    {
        using namespace ScctEdLocate;
        Fake fake(0x12345678, 0x8000);
        fake.Fill();
        auto view = fake.View();
        Check(view.textBegin == 0x1000 && view.textEnd == 0x6000 && view.timestamp == 0x12345678, "fake image headers");

        auto found = Locate(view);
        Check(found.editorGlobal == 0x6100, "fake GEditor from the constructor's store");
        Check(found.exec == 0x1400, "fake Exec from the FExec vtable the constructor stores at this+0x28");
        Check(found.patrolInfo == 0x1600, "fake MakePatrolInfo");
        Check(found.navMeshFactory == 0x1A00, "fake nav mesh factory through the NAV=TRUE call");
        Check(found.csg == 0x1E00, "fake brush CSG through the ADD/SUBTRACT call");
        Check(found.missing.empty() && found.fromTable.empty() && found.build == "unknown",
              "an unknown build whose patterns all match needs no table");

        // A second copy of a pattern makes it ambiguous: the address is reported missing, not guessed
        Fake twice(0x12345678, 0x8000);
        twice.Fill();
        PutBytes(twice.bytes, 0x2000, "A1 ? ? ? ? 53 56 57 8B 80 80 01 00 00 8B 7C 24 10 8B 70 18 E8 ? ? ? ? 8B D8 "
                                      "83 FE FF 75 08 FF 15 ? ? ? ? 8B F0 8B 0D ? ? ? ? 6A 00 FF 31 6A 00 6A 00 "
                                      "6A 00 56 53 FF 15");
        auto ambiguous = Locate(twice.View());
        Check(!ambiguous.patrolInfo && ambiguous.missing == std::vector<std::string>{"MakePatrolInfo"},
              "a pattern found twice in an unknown build is missing");

        // The NAV call pushing other text is not the factory
        Fake text(0x12345678, 0x8000);
        text.Fill();
        std::memcpy(text.bytes.data() + 0x6200, "STATICMESH ADD NAV=FALS", 24);
        Check(!Scan(text.View()).navMeshFactory, "the nav call is only taken with the NAV=TRUE text");

        // Exec must look like Exec: a vtable slot 0 that is something else is not taken
        Fake exec(0x12345678, 0x8000);
        exec.Fill();
        exec.bytes[0x1407] = 0x90;
        Check(!Scan(exec.View()).exec && Scan(exec.View()).editorGlobal == 0x6100, "a slot 0 without Exec's body is refused");

        // A known build: a pattern that fails takes the table's RVA and says so
        auto& github = KnownBuilds[0];
        Fake known(github.timestamp, github.imageSize);
        known.Fill();
        known.bytes[0x1E00] = 0x90;                    // the CSG's prologue no longer matches
        auto table = Locate(known.View());
        Check(table.objectImports == github.objectImports && table.errorOutput == github.errorOutput,
              "known editor exposes material creation imports");
        Check(table.csg == github.csg && table.fromTable == std::vector<std::string>{"brush CSG"} &&
              table.missing.empty() && table.build == github.name, "a known build falls back to its table entry");

        // An empty or broken image
        Check(!Parse(nullptr, 0, 0), "no image");
        std::vector<uint8_t> junk(0x400, 0x41);
        Check(!Parse(junk.data(), junk.size(), 0), "no MZ header");
        Fake cut(0x12345678, 0x8000);
        Check(!Parse(cut.bytes.data(), 0x100, Fake::Base), "headers cut short");
        Fake empty(0x12345678, 0x8000);
        auto none = Locate(empty.View());
        Check(!none.objectImports && !none.errorOutput, "no material creation imports for unrecognized builds");
        Check(none.missing.size() == 5 && !none.editorGlobal && !none.exec, "an unknown build with no pattern reports all five");
    }

    void Real(const std::string& path)
    {
        uintptr_t base = 0;
        auto image = MapFile(path, base);
        auto view = ScctEdLocate::Parse(image.data(), image.size(), base);
        Check(view.has_value(), path + ": PE32 image");
        if (!view)
            return;
        auto known = ScctEdLocate::Known(*view);
        Check(known != nullptr, path + ": a known build");
        auto scanned = ScctEdLocate::Scan(*view);
        std::printf("  %s: GEditor %X Exec %X patrol %X nav %X csg %X\n", path.c_str(), scanned.editorGlobal,
                    scanned.exec, scanned.patrolInfo, scanned.navMeshFactory, scanned.csg);
        if (!known)
            return;
        Check(scanned.editorGlobal == known->editorGlobal, path + ": GEditor by pattern equals the table");
        Check(scanned.exec == known->exec, path + ": Exec by pattern equals the table");
        Check(scanned.patrolInfo == known->patrolInfo, path + ": MakePatrolInfo by pattern equals the table");
        Check(scanned.navMeshFactory == known->navMeshFactory, path + ": nav factory by pattern equals the table");
        Check(scanned.csg == known->csg, path + ": CSG by pattern equals the table");
    }
}

int main(int argc, char** argv)
{
    Synthetic();
    for (int i = 1; i < argc; ++i)
        Real(argv[i]);
    std::printf(failures ? "SCED LOCATE TEST FAILED (%d)\n" : "SCED LOCATE TEST PASSED\n", failures);
    return failures ? 1 : 0;
}

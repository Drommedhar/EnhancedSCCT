#include "stdafx.h"
#include "scct_globals.hpp"

namespace
{
    struct Found
    {
        const char* name;
        uintptr_t   address;       // 0 = not found
        uintptr_t   steamAddress;
    };

    // Function-local, because it is filled during static initialization.
    std::vector<Found>& FoundList()
    {
        static std::vector<Found> list;
        return list;
    }

    // The one match of `pattern` plus `offset`, or 0.
    uintptr_t Match(const char* pattern, ptrdiff_t offset)
    {
        auto match = hook::pattern(pattern);
        return match.size() == 1 ? reinterpret_cast<uintptr_t>(match.get_first(offset)) : 0;
    }

    bool InExeImage(uintptr_t address)
    {
        auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
        auto start = reinterpret_cast<uintptr_t>(base);
        return address >= start && address < start + nt->OptionalHeader.SizeOfImage;
    }
}

uintptr_t scct::ResolveData(const char* name, const char* pattern, ptrdiff_t offset, uintptr_t steamAddress)
{
    // What a global's reference is bound to when it is not found; VerifyExe then refuses to run.
    alignas(16) static uint8_t standIn[64]{};

    auto at = Match(pattern, offset);
    auto address = at ? *reinterpret_cast<const uintptr_t*>(at) : 0;
    if (!InExeImage(address))
        address = 0;

    FoundList().push_back({ name, address, steamAddress });
    return address ? address : reinterpret_cast<uintptr_t>(standIn);
}

uintptr_t scct::ResolveCode(const char* name, const char* pattern, ptrdiff_t offset, uintptr_t steamAddress)
{
    auto address = Match(pattern, offset);
    FoundList().push_back({ name, address, steamAddress });
    return address;
}

bool scct::VerifyExe()
{
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);

    auto imageBase = reinterpret_cast<uintptr_t>(base);
    auto imageEnd = imageBase + nt->OptionalHeader.SizeOfImage;

    spdlog::info("Exe: base {:08X}, end {:08X}, DllCharacteristics {:04X}, link stamp {:08X}",
        imageBase, imageEnd, nt->OptionalHeader.DllCharacteristics, nt->FileHeader.TimeDateStamp);

    std::string found;
    bool missing = false;
    for (auto& global : FoundList())
    {
        found += std::format(" {} {:08X}", global.name, global.address);
        missing |= !global.address;
    }
    spdlog::info("Exe: engine globals:{}", found);

    if (missing)
    {
        spdlog::error("Exe: an engine global was not found (00000000 above) - nothing will be hooked or patched.");
        return false;
    }

    if (HasSteamLayout())
        spdlog::info("Exe: every engine global is where the Steam build has it");
    else
        spdlog::info("Exe: engine globals are not where the Steam build has them; SCCTEd.dll and SCCTUcc.dll, "
                     "linked against those addresses, will not be loaded");

    return true;
}

bool scct::HasSteamLayout()
{
    const auto& list = FoundList();
    return std::all_of(list.begin(), list.end(), [](const Found& global) { return global.address == global.steamAddress; });
}

bool scct::IsReadable(const void* ptr, size_t size)
{
    if (!ptr || !size)
        return false;

    auto at = static_cast<const uint8_t*>(ptr);
    auto end = at + size;

    while (at < end)
    {
        MEMORY_BASIC_INFORMATION info{};
        if (!VirtualQuery(at, &info, sizeof(info)))
            return false;

        constexpr DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                   PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;

        if (info.State != MEM_COMMIT || !(info.Protect & readable) || (info.Protect & PAGE_GUARD))
            return false;

        at = static_cast<const uint8_t*>(info.BaseAddress) + info.RegionSize;
    }

    return true;
}

bool scct::IsExeCode(uintptr_t address)
{
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto section = IMAGE_FIRST_SECTION(nt);

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
    {
        auto start = reinterpret_cast<uintptr_t>(base) + section->VirtualAddress;
        if ((section->Characteristics & IMAGE_SCN_MEM_EXECUTE) && address >= start && address < start + section->Misc.VirtualSize)
            return true;
    }

    return false;
}

const char* scct::NameAnsi(int32_t index)
{
    auto& names = FNameNames;

    if (index < 0 || index >= names.ArrayNum)
        return nullptr;

    auto entries = static_cast<void**>(names.Data);
    if (!IsReadable(entries + index, sizeof(void*)))
        return nullptr;

    auto entry = static_cast<const char*>(entries[index]);
    if (!IsReadable(entry, FNameEntry_AnsiName + 1))
        return nullptr;

    return entry + FNameEntry_AnsiName;
}

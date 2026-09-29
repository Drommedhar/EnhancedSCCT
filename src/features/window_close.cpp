#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

constexpr bool CloseWindowOnly = true;

// SCCT made WM_CLOSE and SC_CLOSE on any WWindow quit the game outside the editor, so closing the log or
// a property window quit. Both branches are removed and UE2's close path remains. The game window still
// quits from WM_DESTROY.

namespace
{
    bool WriteCode(uintptr_t at, const uint8_t* bytes, size_t count)
    {
        auto target = reinterpret_cast<void*>(at);

        DWORD previous = 0;
        if (!VirtualProtect(target, count, PAGE_EXECUTE_READWRITE, &previous))
            return false;

        for (size_t i = 0; i < count; ++i)
            reinterpret_cast<uint8_t*>(at)[i] = bytes[i];

        VirtualProtect(target, count, previous, &previous);
        FlushInstructionCache(GetCurrentProcess(), target, count);
        return true;
    }
}

FEATURE(PreInit, WindowClose)
{
    if (!CloseWindowOnly)
        return;

    auto close      = hook::pattern("83 F8 10 75 5D A1 ? ? ? ? 85 C0 74 2A 8B 16 8B CE FF 92 D8 00 00 00"); // 1090E1E9
    auto sysCommand = hook::pattern("3D 12 01 00 00 0F 85 ? ? ? ? A1 ? ? ? ? 85 C0 75 2A 81 FB 60 F0 00 00 75 22"); // 1090E8C9
    if (close.size() != 1 || sysCommand.size() != 1)
    {
        spdlog::error("WindowClose: pattern not found, not installed");
        return;
    }

    // The GIsEditor read is checked with each test, since that operand is what the branch is on.
    if (*close.get_first<int*>(6) != &scct::GIsEditor || *sysCommand.get_first<int*>(12) != &scct::GIsEditor)
    {
        spdlog::error("WindowClose: tests do not read GIsEditor, not installed");
        return;
    }

    static constexpr uint8_t NopTest[] = { 0x90, 0x90 };
    static constexpr uint8_t AlwaysTake[] = { 0xEB, 0x2A };

    auto closeTest      = reinterpret_cast<uintptr_t>(close.get_first(12));
    auto sysCommandTest = reinterpret_cast<uintptr_t>(sysCommand.get_first(18));

    if (!WriteCode(closeTest, NopTest, sizeof(NopTest)) ||
        !WriteCode(sysCommandTest, AlwaysTake, sizeof(AlwaysTake)))
    {
        spdlog::error("WindowClose: could not write {:08X}/{:08X}, not installed", closeTest, sysCommandTest);
        return;
    }

    spdlog::info("WindowClose: closing a log or property window no longer exits the game");
}

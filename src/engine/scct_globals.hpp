#pragma once
#include "scct_addrs.h"

namespace scct
{
    // False: an engine global was not found, so nothing may be hooked or patched
    bool VerifyExe();

    // True if every engine global is at its Steam address, which SCCTEd.dll and SCCTUcc.dll are linked against
    bool HasSteamLayout();

    // True if [ptr, ptr+size) is committed and readable
    bool IsReadable(const void* ptr, size_t size);

    // True if the address is in one of the exe's executable sections
    bool IsExeCode(uintptr_t address);

    // First dword of an object, or 0 if the object is null or unreadable
    inline uintptr_t VTableOf(const void* object)
    {
        return IsReadable(object, sizeof(uintptr_t)) ? *static_cast<const uintptr_t*>(object) : 0;
    }

    constexpr size_t FNameEntry_AnsiName = 0x0C;

    // Name of FName index `index`, or nullptr if the table or the entry is not readable
    const char* NameAnsi(int32_t index);
}

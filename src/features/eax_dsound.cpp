#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"

#include <objbase.h>

// eax.dll makes the DirectSound device through COM, which always loads system32's dsound, so a
// dsound.dll beside the exe would never be used. Its CoCreateInstance import is sent to the loaded
// dsound.dll's own class factory instead.

static Config::Value bLocalDirectSound("General", "LocalDirectSound", true);

namespace
{
    constexpr GUID ClsidDirectSound  = { 0x47d4d946, 0x62e8, 0x11cf, { 0x93, 0xbc, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00 } };
    constexpr GUID ClsidDirectSound8 = { 0x3901cc3f, 0x84b5, 0x4fa4, { 0xba, 0x35, 0xaa, 0x81, 0x72, 0xb8, 0xa0, 0x9b } };

    using CoCreateInstanceFn = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    CoCreateInstanceFn s_coCreateInstance = nullptr;

    HRESULT WINAPI CoCreateInstance_Hook(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID* out)
    {
        if (clsid == ClsidDirectSound || clsid == ClsidDirectSound8)
        {
            HMODULE dsound = GetModuleHandleW(L"dsound.dll");

            // Ultimate ASI Loader can also be dsound.dll, and forwards DllGetClassObject to system32
            auto getClassObject = dsound && !GetProcAddress(dsound, "IsUltimateASILoader")
                ? reinterpret_cast<LPFNGETCLASSOBJECT>(GetProcAddress(dsound, "DllGetClassObject"))
                : nullptr;

            IClassFactory* factory = nullptr;
            if (getClassObject && SUCCEEDED(getClassObject(clsid, IID_IClassFactory, reinterpret_cast<LPVOID*>(&factory))))
            {
                HRESULT hr = factory->CreateInstance(outer, iid, out);
                factory->Release();
                return hr;
            }
        }

        return s_coCreateInstance(clsid, outer, context, iid, out);
    }
}

FEATURE(PreInit, LocalDirectSound)
{
    if (!bLocalDirectSound)
        return;

    HMODULE eax = GetModuleHandleW(L"eax.dll");
    if (!eax)
    {
        spdlog::error("LocalDirectSound: eax.dll is not loaded, not installed");
        return;
    }

    // Chained rather than replaced, in case Ultimate ASI Loader or another mod already hooks the import
    s_coCreateInstance = reinterpret_cast<CoCreateInstanceFn>(Memory::ReadIAT(eax, "OLE32.DLL", "CoCreateInstance"));
    if (!s_coCreateInstance || !Memory::WriteIAT(eax, "OLE32.DLL", "CoCreateInstance", reinterpret_cast<void*>(&CoCreateInstance_Hook)))
    {
        spdlog::error("LocalDirectSound: CoCreateInstance import not found in eax.dll, not installed");
        return;
    }

    wchar_t path[MAX_PATH]{};
    if (HMODULE dsound = GetModuleHandleW(L"dsound.dll"))
        GetModuleFileNameW(dsound, path, MAX_PATH);

    spdlog::info("LocalDirectSound: EAX DirectSound creation redirected, dsound.dll is {}", std::filesystem::path(path).string());
}

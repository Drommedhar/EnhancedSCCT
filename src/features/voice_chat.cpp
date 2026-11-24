#include "stdafx.h"
#include "common.hpp"
#include "feature.hpp"
#include "dvoice_abi.h"
#include "voice_chat.hpp"

// Windows no longer supports DirectPlay Voice, and DirectPlay8 only as an optional feature, so voice chat
// read as unavailable. The exe creates every voice object through its one CoCreateInstance import, which
// is pointed here. The voice classes and the DirectPlay8 Peer and Address are served here, and anything
// else goes on to what the import held before.

namespace
{
    struct ExeGuid { const GUID& ours; const char* name; };

    // The classes and interfaces the exe asks for, each of which it holds as a constant
    const ExeGuid ExeGuids[] = {
        { dvoice::CLSID_DirectPlayVoiceTest,   "DirectPlayVoiceTest"    },
        { dvoice::IID_IDirectPlayVoiceTest,    "IDirectPlayVoiceTest"   },
        { dvoice::CLSID_DirectPlayVoiceServer, "DirectPlayVoiceServer"  },
        { dvoice::IID_IDirectPlayVoiceServer,  "IDirectPlayVoiceServer" },
        { dvoice::CLSID_DirectPlayVoiceClient, "DirectPlayVoiceClient"  },
        { dvoice::IID_IDirectPlayVoiceClient,  "IDirectPlayVoiceClient" },
        { dvoice::CLSID_DirectPlay8Peer,       "DirectPlay8Peer"        },
        { dvoice::IID_IDirectPlay8Peer,        "IDirectPlay8Peer"       },
        { dvoice::CLSID_DirectPlay8Address,    "DirectPlay8Address"     },
        { dvoice::IID_IDirectPlay8Address,     "IDirectPlay8Address"    },
    };

    using CreateFn = HRESULT(*)(REFIID, void**);

    struct Served { const GUID& clsid; CreateFn create; };

    const Served ServedClasses[] = {
        { dvoice::CLSID_DirectPlayVoiceTest,   VoiceChat_CreateTest   },
        { dvoice::CLSID_DirectPlayVoiceServer, VoiceChat_CreateServer },
        { dvoice::CLSID_DirectPlayVoiceClient, VoiceChat_CreateClient },
        { dvoice::CLSID_DirectPlay8Peer,       VoiceChat_CreatePeer   },
        { dvoice::CLSID_DirectPlay8Address,    VoiceChat_CreateAddress },
    };

    using CoCreateInstanceFn = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    CoCreateInstanceFn s_coCreateInstance = nullptr;

    // The exe's read-only data holds this GUID
    bool ExeHolds(const GUID& guid)
    {
        auto base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
        auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        auto section = IMAGE_FIRST_SECTION(nt);
        auto bytes = reinterpret_cast<const uint8_t*>(&guid);

        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section)
        {
            constexpr DWORD ReadOnlyData = IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ;
            if ((section->Characteristics & (ReadOnlyData | IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE)) != ReadOnlyData)
                continue;

            auto begin = base + section->VirtualAddress;
            auto end = begin + section->Misc.VirtualSize;
            if (std::search(begin, end, std::boyer_moore_horspool_searcher(bytes, bytes + sizeof(GUID))) != end)
                return true;
        }

        return false;
    }

    std::string ModuleNameAt(const void* address)
    {
        HMODULE module = nullptr;
        wchar_t path[MAX_PATH];
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                static_cast<LPCWSTR>(address), &module) ||
            !GetModuleFileNameW(module, path, MAX_PATH))
            return "no module";

        return std::filesystem::path(path).filename().string();
    }

    HRESULT WINAPI CoCreateInstance_Hook(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID* out)
    {
        for (const Served& served : ServedClasses)
        {
            if (clsid != served.clsid)
                continue;

            const HRESULT hr = outer ? CLASS_E_NOAGGREGATION : served.create(iid, out);
            spdlog::info("VoiceChat: served {} as {}: {:08X}",
                VoiceChat_GuidName(clsid), VoiceChat_GuidName(iid), static_cast<uint32_t>(hr));
            return hr;
        }

        const HRESULT hr = s_coCreateInstance(clsid, outer, context, iid, out);
        spdlog::info("VoiceChat: forwarded {} as {}: {:08X}",
            VoiceChat_GuidName(clsid), VoiceChat_GuidName(iid), static_cast<uint32_t>(hr));
        return hr;
    }

    using GetterFn = void*(*)();
    using MethodFn = void(__thiscall*)(void*);

    SafetyHookInline g_sessionLeave;
    GetterFn s_voiceSingleton = nullptr;
    GetterFn s_voiceManager = nullptr;
    MethodFn s_voiceDisconnect = nullptr;
    MethodFn s_voiceEnd = nullptr;

    // The engine stops voice only from its own session end, only while Voice Chat is ticked, and disconnects the
    // client only once its connect result was dispatched. A lockstep stall, a desync or a lost connection ends
    // the network session without that, and voice went on recording and sending from the menus.
    int SessionLeave_Hook(uint32_t rejoin)
    {
        void* voice = s_voiceSingleton();
        void* manager = s_voiceManager();
        if (voice && manager)
        {
            s_voiceDisconnect(manager);
            s_voiceEnd(voice);
        }
        return g_sessionLeave.ccall<int>(rejoin);
    }

    void InstallSessionLeaveHook()
    {
        auto leave = hook::pattern("53 8A 5C 24 08 84 DB 56 75 1C E8");
        auto end = hook::pattern("56 8B F1 E8 ? ? ? ? 8A 88 AA 00 00 00 84 C9 74 0C E8 ? ? ? ? 8B C8 E8");
        auto slot = hook::pattern("E8 ? ? ? ? 8B C8 E8 ? ? ? ? B8 01 00 00 00 C3");
        if (leave.size() != 1 || end.size() != 1 || slot.size() != 1)
        {
            spdlog::error("VoiceChat: pattern not found (leave {}, end {}, slot {}), voice may outlive a dropped session",
                leave.size(), end.size(), slot.size());
            return;
        }

        auto callTarget = [](uint8_t* call) { return call + 5 + *reinterpret_cast<int32_t*>(call + 1); };
        auto endAt = end.get_first<uint8_t>();
        s_voiceSingleton = reinterpret_cast<GetterFn>(callTarget(slot.get_first<uint8_t>()));
        s_voiceManager = reinterpret_cast<GetterFn>(callTarget(endAt + 3));
        s_voiceDisconnect = reinterpret_cast<MethodFn>(callTarget(endAt + 0x19));
        s_voiceEnd = reinterpret_cast<MethodFn>(endAt);

        g_sessionLeave = safetyhook::create_inline(leave.get_first(), reinterpret_cast<void*>(SessionLeave_Hook));
        spdlog::info("VoiceChat: session leave hook at {:08X} {}", reinterpret_cast<uintptr_t>(leave.get_first()),
            g_sessionLeave ? "installed" : "FAILED");
    }
}

std::string VoiceChat_GuidName(const GUID& guid)
{
    for (const ExeGuid& known : ExeGuids)
        if (known.ours == guid)
            return known.name;

    return std::format("{{{:08X}-{:04X}-{:04X}-{:02X}{:02X}-{:02X}{:02X}{:02X}{:02X}{:02X}{:02X}}}",
        guid.Data1, guid.Data2, guid.Data3, guid.Data4[0], guid.Data4[1], guid.Data4[2],
        guid.Data4[3], guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
}

FEATURE(PreInit, VoiceChat)
{
    for (const ExeGuid& known : ExeGuids)
    {
        if (!ExeHolds(known.ours))
        {
            spdlog::error("VoiceChat: the exe holds no {} {}, not installed", known.name, VoiceChat_GuidName(known.ours));
            return;
        }
    }

    // The import holds ole32's export or Ultimate ASI Loader's hook, which is chained rather than replaced.
    // Anything else in the slot is unknown, so nothing is installed.
    auto slot = Memory::FindIAT(GetModuleHandleW(nullptr), "ole32.dll", "CoCreateInstance");
    if (!slot)
    {
        spdlog::error("VoiceChat: the exe has no CoCreateInstance import, not installed");
        return;
    }

    void* bound = *slot;
    auto importAt = reinterpret_cast<uintptr_t>(slot);   // bound by the loader to ole32's export
    HMODULE ole32 = GetModuleHandleW(L"ole32.dll");
    void* exported = ole32 ? reinterpret_cast<void*>(GetProcAddress(ole32, "CoCreateInstance")) : nullptr;

    HMODULE owner = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        static_cast<LPCWSTR>(bound), &owner);
    const bool asiLoader = owner && GetProcAddress(owner, "IsUltimateASILoader");

    if (!exported || (bound != exported && !asiLoader))
    {
        spdlog::error("VoiceChat: CoCreateInstance import at {:08X} holds {:08X} ({}), ole32 exports {:08X}, not installed",
            importAt, reinterpret_cast<uintptr_t>(bound), ModuleNameAt(bound),
            reinterpret_cast<uintptr_t>(exported));
        return;
    }

    DWORD previous = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &previous))
    {
        spdlog::error("VoiceChat: could not write {:08X}, not installed", importAt);
        return;
    }

    s_coCreateInstance = reinterpret_cast<CoCreateInstanceFn>(bound);
    *slot = reinterpret_cast<void*>(&CoCreateInstance_Hook);
    VirtualProtect(slot, sizeof(void*), previous, &previous);

    spdlog::info("VoiceChat: CoCreateInstance import at {:08X} routed here, other classes go on to {:08X} ({}; ole32 exports {:08X})",
        importAt, reinterpret_cast<uintptr_t>(bound), ModuleNameAt(bound), reinterpret_cast<uintptr_t>(exported));

    VoiceChat_InstallPushToTalk();
    VoiceChat_InstallPromotionHook();
    InstallSessionLeaveHook();
}

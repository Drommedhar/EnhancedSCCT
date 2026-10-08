#include "stdafx.h"
#include "feature.hpp"

#include <unordered_set>

// A map can carry its own DARE sound data in Sounds\<bank>\, with MAPS.SM0, <lang>\MAPS.LM0 and stream files. While
// loaded, its bank and sound files are read from there before the stock Sounds folder. The stock fix bank stays
// resident, and maps without these files use the stock path unchanged. Only files are probed, never folders, since
// file redirectors such as the ASI loader's overload folder do not redirect directories.

constexpr bool bMapSoundFolders = true;

namespace
{
    constexpr uint32_t ContainerVersion = 0x00120012;
    constexpr uint32_t MaxDescriptors   = 1024;

    // The fallback language for maps missing from the stock containers when no folder exists for the current language
    constexpr const char* FallbackLanguage = "int";

    // One row of a MAPS.SM0 / MAPS.LM0 header
    struct MapDescriptor
    {
        int32_t  type;   // 0 a map bank, otherwise the fix bank
        int32_t  id;
        uint32_t base;   // file offset of the bank
        uint32_t size;
        char     name[36];
    };
    static_assert(sizeof(MapDescriptor) == 0x34);

    struct FolderMap
    {
        std::string   bank;
        std::string   dir;           // the sound root plus the bank name and a separator
        std::string   language;      // the current DARE language plus a separator, empty if there is none
        bool          fallback = false;   // a map the stock containers don't have also looks in FallbackLanguage
        bool          hasSm = false;
        bool          hasLm = false;
        std::string   lmPath;
        MapDescriptor sm{};
        MapDescriptor lm{};
    };

    SafetyHookInline g_loadMap{};
    SafetyHookInline g_findDescriptor{};
    SafetyHookInline g_resolveFileName{};

    const char* g_masterDir = nullptr;   // DARE's sound root
    const char* g_language  = nullptr;   // DARE's language folder, e.g. "int" or "org"
    const char* g_fixName   = nullptr;   // "Fix"

    std::mutex                      g_lock;
    std::unique_ptr<FolderMap>      g_current;    // the loaded map, if it has a folder
    std::unique_ptr<FolderMap>      g_incoming;   // the map being loaded, if it has a folder
    DWORD                           g_loadingThread = 0;
    std::unordered_set<std::string> g_logged;

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    bool IsFile(const std::string& path)
    {
        DWORD attributes = GetFileAttributesA(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
    }

    bool ReadDescriptor(const std::string& path, const std::string& bank, MapDescriptor& out)
    {
        HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            spdlog::error("MapSoundFolders: cannot open {}", path);
            return false;
        }

        uint32_t header[3]{};   // version, descriptor offset, descriptor count
        std::vector<MapDescriptor> rows;
        DWORD read = 0;

        bool ok = ReadFile(file, header, sizeof(header), &read, nullptr) && read == sizeof(header);
        if (ok && header[0] == ContainerVersion && header[2] <= MaxDescriptors)
        {
            rows.resize(header[2]);
            const DWORD bytes = static_cast<DWORD>(rows.size() * sizeof(MapDescriptor));
            ok = SetFilePointer(file, static_cast<LONG>(header[1]), nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
                 ReadFile(file, rows.data(), bytes, &read, nullptr) && read == bytes;
        }
        else
        {
            ok = false;
        }
        CloseHandle(file);

        if (!ok)
        {
            spdlog::error("MapSoundFolders: {} is not a maps file (version {:08X}, {} banks)", path, header[0], header[2]);
            return false;
        }

        for (MapDescriptor& row : rows)
        {
            row.name[sizeof(row.name) - 1] = '\0';
            if (row.type == 0 && _stricmp(row.name, bank.c_str()) == 0)
            {
                out = row;
                return true;
            }
        }

        spdlog::error("MapSoundFolders: {} has no map bank named {}", path, bank);
        return false;
    }

    std::unique_ptr<FolderMap> Prepare(const char* bank)
    {
        // Also caches both stock header lists, so nothing inside the load reads a stock header through the redirect
        const bool stockBank = g_findDescriptor.ccall<MapDescriptor*>(bank, 0) != nullptr;
        g_findDescriptor.ccall<MapDescriptor*>(bank, 1);

        auto map = std::make_unique<FolderMap>();
        map->bank     = bank;
        map->dir      = std::string(g_masterDir) + bank + "\\";
        map->language = g_language[0] ? std::string(g_language) + "\\" : std::string();
        map->fallback = !stockBank;   // a stock map falls back to its stock localized bank and voices

        if (IsFile(map->dir + "MAPS.SM0"))
            map->hasSm = ReadDescriptor(map->dir + "MAPS.SM0", map->bank, map->sm);

        for (const std::string& language : { map->language, map->fallback ? std::string(FallbackLanguage) + "\\" : std::string() })
        {
            if (!language.empty() && IsFile(map->dir + language + "MAPS.LM0"))
            {
                map->lmPath = map->dir + language + "MAPS.LM0";
                map->hasLm  = ReadDescriptor(map->lmPath, map->bank, map->lm);
                break;
            }
        }

        if (map->hasSm || map->hasLm)
            spdlog::info("MapSoundFolders: {} bank from {} (SM {}, LM {})", map->bank, map->dir,
                map->hasSm ? "folder" : "stock", map->hasLm ? map->lmPath : "stock");

        return map;
    }

    int __cdecl LoadMap_Hook(const char* name, int buffer, int size, int locBuffer, int locSize)
    {
        if (!name || _stricmp(name, g_fixName) == 0)
            return g_loadMap.ccall<int>(name, buffer, size, locBuffer, locSize);

        auto incoming = Prepare(name);
        {
            std::lock_guard lock(g_lock);
            g_incoming      = std::move(incoming);
            g_loadingThread = GetCurrentThreadId();
            g_logged.clear();
        }

        // The previous map is unloaded inside this call and still looks up its descriptors, so g_current stays until after
        int result = g_loadMap.ccall<int>(name, buffer, size, locBuffer, locSize);

        std::lock_guard lock(g_lock);
        g_current       = std::move(g_incoming);
        g_loadingThread = 0;
        return result;
    }

    MapDescriptor* __cdecl FindDescriptor_Hook(const char* name, int localized)
    {
        if (name)
        {
            std::lock_guard lock(g_lock);
            for (FolderMap* map : { g_incoming.get(), g_current.get() })
            {
                if (!map || _stricmp(map->bank.c_str(), name) != 0)
                    continue;

                if (localized ? map->hasLm : map->hasSm)
                    return localized ? &map->lm : &map->sm;
                break;
            }
        }

        return g_findDescriptor.ccall<MapDescriptor*>(name, localized);
    }

    bool FindInFolder(const char* name, std::string& path)
    {
        std::string dir, language, lmPath;
        bool loading = false, fallback = false, hasSm = false, hasLm = false;
        {
            std::lock_guard lock(g_lock);
            FolderMap* map = g_incoming && g_loadingThread == GetCurrentThreadId() ? g_incoming.get() : g_current.get();
            if (!map)
                return false;

            dir      = map->dir;
            language = map->language;
            fallback = map->fallback;
            lmPath   = map->lmPath;
            hasSm    = map->hasSm;
            hasLm   = map->hasLm;
            loading = map == g_incoming.get();
        }

        // Only redirect the maps file for the map being loaded. Fix and the stock header lists must read the stock files.
        if (_stricmp(name, "MAPS.SM0") == 0)
        {
            if (!loading || !hasSm)
                return false;
            path = dir + "MAPS.SM0";
        }
        else if (_stricmp(name, "MAPS.LM0") == 0)
        {
            if (!loading || !hasLm)
                return false;
            path = lmPath;
        }
        else
        {
            std::string candidates[] = {
                language.empty() ? std::string() : dir + language + name,
                fallback ? dir + FallbackLanguage + "\\" + name : std::string(),
                dir + name,
            };

            auto found = std::find_if(std::begin(candidates), std::end(candidates),
                [](const std::string& candidate) { return !candidate.empty() && IsFile(candidate); });
            if (found == std::end(candidates))
                return false;
            path = *found;
        }

        std::lock_guard lock(g_lock);
        if (g_logged.insert(path).second)
            spdlog::info("MapSoundFolders: {} from {}", name, path);
        return true;
    }

    void __stdcall ResolveFileName_Hook(const char* name, char* out, int outSize)
    {
        std::string path;
        if (name && out && outSize > 0 && FindInFolder(name, path))
        {
            std::memset(out, 0, outSize);
            std::memcpy(out, path.c_str(), std::min<size_t>(path.size(), outSize - 1));
            return;
        }

        g_resolveFileName.stdcall<void>(name, out, outSize);
    }
}

FEATURE(PreInit, MapSoundFolders)
{
    if (!bMapSoundFolders)
        return;

    auto loadMap = hook::pattern("A1 ? ? ? ? 55 57 33 ED 33 FF 3B C5 75 11 68 ? ? ? ? 6A 08 E8 ? ? ? ? 5F 33 C0 5D C3 53 8B 5C 24 10");
    auto findDescriptor = hook::pattern("51 8B 44 24 0C 56 57 33 FF 50 89 7C 24 0C E8 ? ? ? ? 8B F0 83 C4 04 3B F7 74 45 39 7E 04 53 8B 1E 7E 34 55 8B 6C 24 18");
    auto resolveFileName = hook::pattern("81 EC 04 05 00 00 A1 ? ? ? ? 53 55 8B AC 24 18 05 00 00 56 57 55 89 84 24 14 05 00 00 8B 84 24 20 05 00 00 6A 00 50 E8 ? ? ? ? 8B B4 24 18 05 00 00 56 E8 ? ? ? ? 83 C4 04 83 F8 03 0F 87");
    if (loadMap.size() != 1 || findDescriptor.size() != 1 || resolveFileName.size() != 1)
    {
        spdlog::error("MapSoundFolders: pattern not found ({}, {}, {}), not installed",
            loadMap.size(), findDescriptor.size(), resolveFileName.size());
        return;
    }

    const auto loadMapAt = reinterpret_cast<uintptr_t>(loadMap.get_first(0));
    const auto resolveAt = reinterpret_cast<uintptr_t>(resolveFileName.get_first(0));

    // Verify the PUSH instructions for "Fix" in the map loader and <master directory> and <language> in the resolver.
    if (!BytesAre(loadMapAt + 0x25, { 0x68 }) || !BytesAre(resolveAt + 0xA5, { 0x68 }) || !BytesAre(resolveAt + 0x11F, { 0x68 }))
    {
        spdlog::error("MapSoundFolders: unexpected code at the matched functions, not installed");
        return;
    }

    g_fixName   = *reinterpret_cast<const char**>(loadMapAt + 0x26);
    g_masterDir = *reinterpret_cast<const char**>(resolveAt + 0xA6);
    g_language  = *reinterpret_cast<const char**>(resolveAt + 0x120);

    g_loadMap         = safetyhook::create_inline(loadMap.get_first(0), LoadMap_Hook);
    g_findDescriptor  = safetyhook::create_inline(findDescriptor.get_first(0), FindDescriptor_Hook);
    g_resolveFileName = safetyhook::create_inline(resolveFileName.get_first(0), ResolveFileName_Hook);

    spdlog::info("MapSoundFolders: LoadMap {:08X} {}, FindDescriptor {:08X} {}, ResolveFileName {:08X} {}",
        loadMapAt, g_loadMap ? "installed" : "FAILED",
        reinterpret_cast<uintptr_t>(findDescriptor.get_first(0)), g_findDescriptor ? "installed" : "FAILED",
        resolveAt, g_resolveFileName ? "installed" : "FAILED");
}

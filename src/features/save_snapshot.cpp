#include "stdafx.h"
#include "feature.hpp"
#include "save_snapshot.hpp"
#include "game_ui.hpp"
#include <d3d9.h>
#include <climits>
#include <cmath>
#include <cwctype>

// Load Game shows a picture of the game where each save was made, as on Xbox, instead of the mission picture.
// The last unpaused scene, without HUD or menus, is kept downscaled on the GPU, and a save writes it beside the save
// file as a DXT1 DDS.
// Saves without one keep the mission picture.

constexpr bool bSaveSnapshot = true;

namespace
{
    constexpr UINT  Size         = 256;
    constexpr float CropOfHeight = 256.0f / 480.0f;   // the Xbox crop: 256x256 from the middle of 640x480

    constexpr ptrdiff_t SceneNode_Viewport = 0x04;
    constexpr ptrdiff_t Viewport_Actor    = 0x30;
    constexpr ptrdiff_t Viewport_RenDev   = 0x60;
    constexpr ptrdiff_t Viewport_SizeX    = 0x8C;
    constexpr ptrdiff_t Viewport_SizeY    = 0x90;
    constexpr ptrdiff_t Actor_Level       = 0x78;
    constexpr ptrdiff_t Level_Pauser      = 0x48C;
    constexpr ptrdiff_t RenDev_Direct3D   = 0x4D3C;

    constexpr ptrdiff_t Handler_Menus     = 0x14;
    constexpr ptrdiff_t Handler_Package   = 0x34;
    constexpr ptrdiff_t Load_List         = 0x40;
    constexpr ptrdiff_t Load_Picture      = 0x44;     // I_Maps
    constexpr ptrdiff_t List_Selected     = 0xA8;     // int16
    constexpr ptrdiff_t Menus_Loader      = 0x04;
    constexpr ptrdiff_t Menus_Profile     = 0x12C;
    constexpr ptrdiff_t Menus_ProfileName = 0x130;    // FString; the co-op pages swap in their own while they run
    constexpr ptrdiff_t Profile_Saves     = 0xAC;
    constexpr ptrdiff_t Profile_SaveCount = 0xB0;
    constexpr ptrdiff_t Picture_Material  = 0x2C;
    constexpr ptrdiff_t Material_Id       = 0x04;
    constexpr size_t    RecordSize        = 0x10;

    // Offsets into the mission picture setter's pattern
    constexpr ptrdiff_t Picture_FreeCall     = 0x20;
    constexpr ptrdiff_t Picture_LoadCall     = 0x94;
    constexpr ptrdiff_t Picture_NameIdCall   = 0xA8;
    constexpr ptrdiff_t Picture_FindCall     = 0xB5;
    constexpr ptrdiff_t Picture_FStringDtor  = 0xC4;
    constexpr ptrdiff_t SavePath_Call        = 0x0B;
    constexpr ptrdiff_t SceneDrawn_Hook      = 0x09;   // past the clear of the capture request

    constexpr const wchar_t* Prefix = L"SaveImage_";

    struct GameFString
    {
        wchar_t* data;
        int32_t  count;
        int32_t  max;
    };

    using SavePath_t     = GameFString*(__cdecl*)(GameFString* path, const GameFString* profileName, const void* record);
    using FStringDtor_t  = void(__thiscall*)(GameFString* self);
    using FreeMaterial_t = bool(__thiscall*)(void* loader, void* package, const uint32_t* id);
    using LoadTexture_t  = bool(__thiscall*)(void* loader, void* package, const char* name, const char* file, const char* path);
    using NameId_t       = uint32_t*(__cdecl*)(uint32_t* id, const char* name);
    using FindMaterial_t = uint8_t*(__thiscall*)(void* package, uint32_t id);

    SavePath_t     g_savePath = nullptr;
    FStringDtor_t  g_fstringDtor = nullptr;
    FreeMaterial_t g_freeMaterial = nullptr;
    LoadTexture_t  g_loadTexture = nullptr;
    NameId_t       g_nameId = nullptr;
    FindMaterial_t g_findMaterial = nullptr;

    SafetyHookMid    g_sceneDrawn{};
    SafetyHookInline g_releaseTargets{};
    SafetyHookInline g_save{};
    SafetyHookInline g_info{};

    IDirect3DSurface9* g_shot = nullptr;
    void* g_shotLevel = nullptr;
    void* g_drawnLevel = nullptr;
    bool  g_reported = false;

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Camera render, after the scene and before the HUD and menus are drawn over it, where the Xbox takes its
    // picture (ESI = scene node). Render-to-texture views pass here too; only a frame the viewport's size is taken.
    void SceneDrawn(SafetyHookContext& ctx)
    {
        auto viewport = Field<uint8_t*>(reinterpret_cast<uint8_t*>(ctx.esi), SceneNode_Viewport);
        auto actor = viewport ? Field<uint8_t*>(viewport, Viewport_Actor) : nullptr;
        auto level = actor ? Field<uint8_t*>(actor, Actor_Level) : nullptr;
        auto renDev = viewport ? Field<uint8_t*>(viewport, Viewport_RenDev) : nullptr;
        auto device = renDev ? Field<IDirect3DDevice9*>(renDev, RenDev_Direct3D) : nullptr;
        IDirect3DSurface9* frame = nullptr;
        if (!level || !device || FAILED(device->GetRenderTarget(0, &frame)) || !frame)
            return;

        D3DSURFACE_DESC desc{};
        frame->GetDesc(&desc);
        if (desc.Width == Field<UINT>(viewport, Viewport_SizeX) && desc.Height == Field<UINT>(viewport, Viewport_SizeY))
        {
            g_drawnLevel = level;
            if (Field<void*>(level, Level_Pauser)) GameUI::PausedCamera(device, frame);
            if (!Field<void*>(level, Level_Pauser) &&
                (g_shot || SUCCEEDED(device->CreateRenderTarget(Size, Size, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_shot, nullptr))))
            {
                const LONG side = std::min<LONG>(std::lround(desc.Height * CropOfHeight), desc.Width);
                const LONG left = (static_cast<LONG>(desc.Width) - side) / 2;
                const LONG top = (static_cast<LONG>(desc.Height) - side) / 2;
                const RECT crop{ left, top, left + side, top + side };
                const bool grabbed = SUCCEEDED(device->StretchRect(frame, &crop, g_shot, nullptr, D3DTEXF_LINEAR));
                g_shotLevel = grabbed ? level : nullptr;

                if (!std::exchange(g_reported, true))
                    spdlog::info("SaveSnapshot: frame {}x{} format {} multisample {}, grab {}", desc.Width, desc.Height,
                                 static_cast<int>(desc.Format), static_cast<int>(desc.MultiSampleType), grabbed ? "ok" : "FAILED");
            }
        }
        frame->Release();
    }

    // The device is reset or released after its render targets, ours goes with them
    void __fastcall ReleaseTargets_Hook(void* renDev, void*)
    {
        GameUI::ReleaseTargets();
        if (g_shot)
            g_shot->Release();
        g_shot = nullptr;
        g_shotLevel = nullptr;
        g_releaseTargets.thiscall(renDev);
    }

    // --- Files

    std::string Narrow(const std::wstring& text)
    {
        std::string result(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()), nullptr, nullptr);
        return result;
    }

    std::wstring SavePath(const GameFString* profileName, const void* record)
    {
        GameFString path{};
        g_savePath(&path, profileName, record);
        std::wstring result = path.count > 1 ? path.data : L"";
        g_fstringDtor(&path);
        return result;
    }

    // Snapshots are named per save and per write: the texture importer reuses any texture of the same name, so the
    // hash takes the folder too, or a profile switch would show another profile's same-named save
    std::wstring SnapshotPrefix(const std::wstring& savePath)
    {
        const size_t slash = savePath.find_last_of(L'\\');
        uint32_t hash = 2166136261u;
        for (wchar_t ch : savePath)
            hash = (hash ^ towlower(ch)) * 16777619u;
        return std::format(L"{}{}{:08X}_", savePath.substr(0, slash + 1), Prefix, hash);
    }

    std::vector<std::wstring> Snapshots(const std::wstring& prefix)
    {
        std::vector<std::wstring> found;
        const std::wstring folder = prefix.substr(0, prefix.find_last_of(L'\\') + 1);
        WIN32_FIND_DATAW data{};
        const HANDLE find = FindFirstFileW((prefix + L"*.dds").c_str(), &data);
        for (bool more = find != INVALID_HANDLE_VALUE; more; more = FindNextFileW(find, &data))
            found.push_back(folder + data.cFileName);
        if (find != INVALID_HANDLE_VALUE)
            FindClose(find);
        return found;
    }

    void Unpack565(uint16_t color, int rgb[3])
    {
        const int r = (color >> 11) & 31, g = (color >> 5) & 63, b = color & 31;
        rgb[0] = (r << 3) | (r >> 2);
        rgb[1] = (g << 2) | (g >> 4);
        rgb[2] = (b << 3) | (b >> 2);
    }

    void EncodeBlock(const uint8_t* pixels, int pitch, uint8_t* out)
    {
        int rgb[16][3];
        int lo[3] = { 255, 255, 255 }, hi[3] = { 0, 0, 0 };
        for (int i = 0; i < 16; ++i)
        {
            const uint8_t* p = pixels + (i / 4) * pitch + (i % 4) * 4;   // B, G, R, X
            for (int c = 0; c < 3; ++c)
            {
                rgb[i][c] = p[2 - c];
                lo[c] = std::min(lo[c], rgb[i][c]);
                hi[c] = std::max(hi[c], rgb[i][c]);
            }
        }
        for (int c = 0; c < 3; ++c)
        {
            const int inset = (hi[c] - lo[c]) >> 4;
            lo[c] += inset;
            hi[c] -= inset;
        }

        const auto pack = [](const int v[3]) { return static_cast<uint16_t>(((v[0] >> 3) << 11) | ((v[1] >> 2) << 5) | (v[2] >> 3)); };
        const uint16_t c0 = pack(hi), c1 = pack(lo);
        uint32_t indices = 0;
        if (c0 != c1)
        {
            int palette[4][3];
            Unpack565(c0, palette[0]);
            Unpack565(c1, palette[1]);
            for (int c = 0; c < 3; ++c)
            {
                palette[2][c] = (2 * palette[0][c] + palette[1][c]) / 3;
                palette[3][c] = (palette[0][c] + 2 * palette[1][c]) / 3;
            }
            for (int i = 0; i < 16; ++i)
            {
                int best = 0, bestDistance = INT_MAX;
                for (int k = 0; k < 4; ++k)
                {
                    int distance = 0;
                    for (int c = 0; c < 3; ++c)
                        distance += (rgb[i][c] - palette[k][c]) * (rgb[i][c] - palette[k][c]);
                    if (distance < bestDistance)
                    {
                        bestDistance = distance;
                        best = k;
                    }
                }
                indices |= static_cast<uint32_t>(best) << (2 * i);
            }
        }
        memcpy(out, &c0, 2);
        memcpy(out + 2, &c1, 2);
        memcpy(out + 4, &indices, 4);
    }

    bool WriteDds(const std::wstring& path, const uint8_t* pixels, int pitch)
    {
        uint32_t header[32]{};
        header[0]  = 0x20534444;            // "DDS "
        header[1]  = 124;
        header[2]  = 0x81007;               // caps, height, width, pixel format, linear size: as the stock menu textures
        header[3]  = Size;
        header[4]  = Size;
        header[5]  = Size * Size / 2;
        header[19] = 32;
        header[20] = 0x4;                   // four CC
        header[21] = 0x31545844;            // "DXT1"
        header[27] = 0x1000;                // texture

        std::vector<uint8_t> blocks(Size * Size / 2);
        uint8_t* out = blocks.data();
        for (UINT y = 0; y < Size; y += 4)
            for (UINT x = 0; x < Size; x += 4, out += 8)
                EncodeBlock(pixels + y * pitch + x * 4, pitch, out);

        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(header), sizeof(header));
        file.write(reinterpret_cast<const char*>(blocks.data()), blocks.size());
        return file.good();
    }

    bool WriteSnapshot(const std::wstring& path)
    {
        auto shot = g_shot;
        if (!shot || !g_shotLevel || g_shotLevel != g_drawnLevel)
            return false;

        IDirect3DDevice9* device = nullptr;
        if (FAILED(shot->GetDevice(&device)))
            return false;

        bool written = false;
        IDirect3DSurface9* copy = nullptr;
        if (SUCCEEDED(device->CreateOffscreenPlainSurface(Size, Size, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr)))
        {
            D3DLOCKED_RECT locked{};
            if (SUCCEEDED(device->GetRenderTargetData(shot, copy)) && SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY)))
            {
                written = WriteDds(path, static_cast<const uint8_t*>(locked.pBits), locked.Pitch);
                copy->UnlockRect();
            }
            copy->Release();
        }
        device->Release();
        return written;
    }

    // Profile save (profile name, profile, record): the engine has written the save file when it returns
    int __fastcall Save_Hook(void* profiles, void*, const GameFString* profileName, void* profile, const void* record)
    {
        const int saved = g_save.thiscall<int>(profiles, profileName, profile, record);
        if (saved)
        {
            const std::wstring savePath = SavePath(profileName, record);
            if (!savePath.empty())
                SaveSnapshot_Write(savePath);
        }
        return saved;
    }

    // --- Load Game

    std::string Ansi(const std::wstring& text)
    {
        BOOL lossy = FALSE;
        const int size = WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, nullptr, 0, nullptr, &lossy);
        if (size <= 0 || lossy)
            return {};
        std::string result(size - 1, '\0');
        WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, result.data(), size, nullptr, nullptr);
        return result;
    }

    std::string SaveDate(const std::wstring& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        FILETIME local{};
        SYSTEMTIME time{};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) ||
            !FileTimeToLocalFileTime(&data.ftLastWriteTime, &local) || !FileTimeToSystemTime(&local, &time)) return {};
        return std::format("{:04}-{:02}-{:02}  {:02}:{:02}", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute);
    }

    void PublishSaveNames(uint8_t* profile, uint8_t* list, GameFString* profileName)
    {
        if (!GameUI::Enabled()) return;
        auto records = Field<uint8_t*>(profile, Profile_Saves);
        int count = Field<int32_t>(profile, Profile_SaveCount);
        std::vector<GameUI::SaveRow> names;
        if (records && count > 0 && count <= 4096)
        {
            for (int i = 0; i < count; ++i)
            {
                auto& name = Field<GameFString>(records + i * RecordSize, 0);
                if (!name.data || name.count <= 0 || name.count > name.max || name.count > 4096) break;
                int length = name.count - int(name.data[name.count - 1] == 0);
                std::string text(length * 4, 0);
                text.resize(WideCharToMultiByte(CP_UTF8, 0, name.data, length, text.data(), int(text.size()), nullptr, nullptr));
                names.push_back({std::move(text), SaveDate(SavePath(profileName, records + i * RecordSize))});
            }
        }
        GameUI::UpdateSaveList(list, std::move(names));
    }

    void ShowSnapshot(uint8_t* handler)
    {
        auto menus = Field<uint8_t*>(handler, Handler_Menus);
        auto profile = menus ? Field<uint8_t*>(menus, Menus_Profile) : nullptr;
        auto list = Field<uint8_t*>(handler, Load_List);
        auto picture = Field<uint8_t*>(handler, Load_Picture);
        auto package = Field<void*>(handler, Handler_Package);
        if (profile && list) PublishSaveNames(profile, list, &Field<GameFString>(menus, Menus_ProfileName));
        if (!profile || !list || !picture || !package)
            return;

        const int index = Field<int16_t>(list, List_Selected);
        if (index < 0 || index >= Field<int32_t>(profile, Profile_SaveCount))
            return;

        auto record = Field<uint8_t*>(profile, Profile_Saves) + index * RecordSize;
        const std::wstring savePath = SavePath(&Field<GameFString>(menus, Menus_ProfileName), record);
        const auto snapshots = savePath.empty() ? std::vector<std::wstring>{} : Snapshots(SnapshotPrefix(savePath));
        if (snapshots.empty())
            return;

        // Given a folder, the loader ignores the file and opens the folder string itself; the importer names the
        // texture after it, minus an upper-case .DDS
        const std::wstring& path = snapshots.front();
        const size_t slash = path.find_last_of(L'\\');
        const std::string name = Ansi(path.substr(slash + 1, path.size() - slash - 1 - 4));
        const std::string full = Ansi(path.substr(0, path.size() - 4)) + ".DDS";
        auto loader = Field<void*>(menus, Menus_Loader);
        if (name.empty() || full.size() <= 4 || !g_loadTexture(loader, package, name.c_str(), name.c_str(), full.c_str()))
        {
            spdlog::warn("SaveSnapshot: could not load {}", Narrow(path));
            return;
        }

        uint32_t id = 0;
        g_nameId(&id, name.c_str());
        auto material = g_findMaterial(package, id);
        if (!material)
            return;

        auto old = Field<uint8_t*>(picture, Picture_Material);
        if (old && old != material)
        {
            const uint32_t oldId = Field<uint32_t>(old, Material_Id);
            g_freeMaterial(loader, package, &oldId);
        }
        Field<uint8_t*>(picture, Picture_Material) = material;
    }

    // Fills the info panel, mission picture included, from the selected save
    void __fastcall Info_Hook(uint8_t* handler, void*)
    {
        g_info.thiscall(handler);
        ShowSnapshot(handler);
    }
}

void SaveSnapshot_Write(const std::wstring& savePath)
{
    const std::wstring prefix = SnapshotPrefix(savePath);
    for (const auto& old : Snapshots(prefix))
        DeleteFileW(old.c_str());

    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    const uint64_t ms = ((static_cast<uint64_t>(now.dwHighDateTime) << 32) | now.dwLowDateTime) / 10000;
    const std::wstring path = std::format(L"{}{:08X}.dds", prefix, static_cast<uint32_t>(ms));
    const bool written = WriteSnapshot(path);
    spdlog::info("SaveSnapshot: {} {}", written ? "wrote" : "no frame for", Narrow(written ? path : savePath));
}

FEATURE(PreInit, SaveSnapshot)
{
    if (!bSaveSnapshot)
        return;

    auto sceneDrawn     = hook::pattern("8B 0D ? ? ? ? 89 59 08 8B 4E 04 8B 51 18 8B 42 28 39 98 A8 00 00 00 74 08 39 98 A4 00 00 00 74 3D");
    auto releaseTargets = hook::pattern("53 55 56 57 8B F1 E8 ? ? ? ? 8B 86 3C 4D 00 00 8B 08 33 ED 55 50 FF 91 70 01 00 00");
    auto save           = hook::pattern("83 EC 1C 57 8B F9 8B 0F 8B 01 FF 90 D8 00 00 00 85 C0 75 09 A1 ? ? ? ? 85 C0 75 09 33 C0 5F 83 C4 1C C2 0C 00");
    auto savePath       = hook::pattern("8B 44 24 34 50 8D 4C 24 1C 55 51 E8 ? ? ? ? 8B 48 04 83 C4 0C 85 C9 74 04 8B 00 EB 05 B8");
    auto info           = hook::pattern("83 EC 0C 57 8B F9 8B 47 14 8B 88 2C 01 00 00 85 C9 0F 84 ? ? ? ? 8B 57 40 0F BF 82 A8 00 00 00 85 C0");
    auto picture        = hook::pattern("8B 46 44 8B 48 2C 85 C9 74 1B 8B 51 04 8B 4E 34 8D 44 24 24 89 54 24 24 8B 56 14 50 51 8B 4A 04 E8 ? ? ? ? 8B 46 44 C7 40 2C 00 00 00 00 8B 44 24 18 85 C0 0F 84 ? ? ? ? 48 85 C0 0F 8E ? ? ? ? 68 ? ? ? ? 8D 4C 24 0C E8 ? ? ? ? 8B 7C 24 14 57 8D 4C 24 0C E8 ? ? ? ? 8B 44 24 0C 85 C0 8B 44 24 08 75 05 B8 ? ? ? ? 8B 4E 14 53 8B 59 04 6A 00 50 E8 ? ? ? ? 83 C4 04 50 57 E8 ? ? ? ? 8B 56 34 83 C4 04 50 52 8B CB E8 ? ? ? ? 57 E8 ? ? ? ? 8B 7E 34 50 8D 44 24 30 50 E8 ? ? ? ? 8B 08 83 C4 0C 51 8B CF E8 ? ? ? ? 8B 56 44 8D 4C 24 0C 89 42 2C E8");

    const std::pair<const char*, hook::pattern*> patterns[] = {
        { "scene drawn", &sceneDrawn }, { "release targets", &releaseTargets }, { "save", &save }, { "save path", &savePath },
        { "info", &info }, { "picture", &picture },
    };
    bool found = true;
    for (const auto& [name, pattern] : patterns)
    {
        if (pattern->size() != 1)
        {
            spdlog::error("SaveSnapshot: {} pattern not found", name);
            found = false;
        }
    }
    if (!found)
    {
        spdlog::error("SaveSnapshot: not installed");
        return;
    }

    const auto at = [&](ptrdiff_t offset) { return injector::GetBranchDestination(picture.get_first(offset)).as_int(); };
    g_freeMaterial = reinterpret_cast<FreeMaterial_t>(at(Picture_FreeCall));
    g_loadTexture  = reinterpret_cast<LoadTexture_t>(at(Picture_LoadCall));
    g_nameId       = reinterpret_cast<NameId_t>(at(Picture_NameIdCall));
    g_findMaterial = reinterpret_cast<FindMaterial_t>(at(Picture_FindCall));
    g_fstringDtor  = reinterpret_cast<FStringDtor_t>(at(Picture_FStringDtor));
    g_savePath     = reinterpret_cast<SavePath_t>(injector::GetBranchDestination(savePath.get_first(SavePath_Call)).as_int());

    g_sceneDrawn     = safetyhook::create_mid(sceneDrawn.get_first(SceneDrawn_Hook), SceneDrawn);
    g_releaseTargets = safetyhook::create_inline(releaseTargets.get_first(0), ReleaseTargets_Hook);
    g_save           = safetyhook::create_inline(save.get_first(0), Save_Hook);
    g_info           = safetyhook::create_inline(info.get_first(0), Info_Hook);
    if (!g_sceneDrawn || !g_releaseTargets || !g_save || !g_info)
    {
        spdlog::error("SaveSnapshot: hooks scene {} release {} save {} info {}, not installed",
                      !!g_sceneDrawn, !!g_releaseTargets, !!g_save, !!g_info);
        g_sceneDrawn = {};
        g_releaseTargets = {};
        g_save = {};
        g_info = {};
        return;
    }

    spdlog::info("SaveSnapshot: installed");
}

#include "stdafx.h"
#include "common.hpp"
#include "pt_volume_fog.hpp"
#include "scct_globals.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <vector>

// plugins\EnhancedSCCT_Fog.ini, a section per map over [Default]:
//   Enabled       1 / 0
//   Density       extinction per 1000 units; left out: the game's fog there, half of the light through where the game's
//                 fog is half way to its colour
//   DensityScale  times that density (1)
//   HeightFalloff the height above BaseHeight over which the density falls to 1/e; 0 or left out: even through the level
//   BaseHeight    world Z (0)
//   Anisotropy    how much the fog scatters forward, -1..1 (0.3)
//   Colour        R G B, 0..255, the game's gamma: the light reaching the fog from everywhere; left out: the game's fog colour
//   Ambient       times that light (1)
//   Lights        times the scene's lights' light in the fog (1)
//   LightMax      the most light one light gives a point of the fog (linear, as scattered to the camera), its colour kept:
//                 no bright ball of fog around a lamp; 0: no limit
//   LightFalloff  the distance past which a light's light in the fog falls off as real light does (1 / d^2), so a lamp's
//                 glow gathers around it; 0: the game's own falloff, nearly flat over the light's radius (100)
//   Range         the farthest view depth the fog's cells reach (20000)
//   NoiseAmount   how much the density varies about its mean, 0..1 (0: even); patches that drift with the wind
//   NoiseSize     the patches' size, world units
//   NoiseSpeed    how fast they drift, units a second
//   Hide          material names, comma separated: the game's own fog sheets, light beams and mist sprites, skipped

namespace
{
    struct Level
    {
        bool enabled = true;
        std::optional<float> density;
        float densityScale = 1.0f;
        float heightFalloff = 0.0f;
        float baseHeight = 0.0f;
        float anisotropy = 0.3f;
        std::optional<pt::Float3> colour;   // linear
        float ambient = 1.0f;
        float lights = 1.0f;
        float lightMax = 0.0f;
        float lightFalloff = 100.0f;
        float range = 20000.0f;
        float noiseAmount = 0.0f;
        float noiseSize = 600.0f;
        float noiseSpeed = 40.0f;
        std::vector<std::string> hide;
    };

    std::string map;
    Level level;
    // When the fog was last on (Resolve): the game's fake fog is hidden only while it is
    ULONGLONG fogOnTick = 0;
    // Materials by object, hidden or not (cleared when the level's values are read)
    std::unordered_map<const void*, bool> hiddenMaterials;
    bool hiding = false;   // inside a draw of a hidden material
    // The file as last read: it is read again when it changes, so a level's values can be tuned while it runs
    std::filesystem::file_time_type loadedTime{};
    uint32_t framesSinceCheck = 0;

    std::filesystem::path File()
    {
        return sAsiPath / "EnhancedSCCT_Fog.ini";
    }

    std::filesystem::file_time_type WriteTime()
    {
        std::error_code ec;
        const auto t = std::filesystem::last_write_time(File(), ec);
        return ec ? std::filesystem::file_time_type{} : t;
    }

    std::optional<std::string> ReadKey(const std::filesystem::path& file, const char* key)
    {
        char text[2048];
        for (const char* section : { map.c_str(), "Default" })
        {
            if (!*section)
                continue;
            constexpr const char* Missing = "\x01";
            GetPrivateProfileStringA(section, key, Missing, text, DWORD(std::size(text)), file.string().c_str());
            if (std::strcmp(text, Missing) != 0)
                return std::string(text);
        }
        return std::nullopt;
    }

    std::optional<float> ReadFloat(const std::filesystem::path& file, const char* key)
    {
        const auto text = ReadKey(file, key);
        if (!text)
            return std::nullopt;
        char* end = nullptr;
        const float value = std::strtof(text->c_str(), &end);
        if (end == text->c_str() || !std::isfinite(value))
        {
            spdlog::warn("PtVolumeFog: [{}] {} = {} is not a number", map, key, *text);
            return std::nullopt;
        }
        return value;
    }

    float GammaToLinear(float c)
    {
        c = std::clamp(c, 0.0f, 1.0f);
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    Level Load()
    {
        Level l;
        const auto file = File();
        loadedTime = WriteTime();
        if (!std::filesystem::exists(file))
        {
            spdlog::info("PtVolumeFog: {} not found, the game's fog sets the volumetric fog", file.string());
            return l;
        }
        if (auto v = ReadFloat(file, "Enabled"))
            l.enabled = *v != 0.0f;
        if (auto v = ReadFloat(file, "Density"))
            l.density = std::max(*v, 0.0f) / 1000.0f;
        if (auto v = ReadFloat(file, "DensityScale"))
            l.densityScale = std::max(*v, 0.0f);
        if (auto v = ReadFloat(file, "HeightFalloff"))
            l.heightFalloff = *v > 0.0f ? 1.0f / *v : 0.0f;
        if (auto v = ReadFloat(file, "BaseHeight"))
            l.baseHeight = *v;
        if (auto v = ReadFloat(file, "Anisotropy"))
            l.anisotropy = std::clamp(*v, -0.95f, 0.95f);
        if (auto text = ReadKey(file, "Colour"))
        {
            std::istringstream in(*text);
            float r, g, b;
            if (in >> r >> g >> b)
                l.colour = pt::Float3{ GammaToLinear(r / 255.0f), GammaToLinear(g / 255.0f), GammaToLinear(b / 255.0f) };
            else
                spdlog::warn("PtVolumeFog: [{}] Colour = {} is not R G B", map, *text);
        }
        if (auto v = ReadFloat(file, "Ambient"))
            l.ambient = std::max(*v, 0.0f);
        if (auto v = ReadFloat(file, "Lights"))
            l.lights = std::max(*v, 0.0f);
        if (auto v = ReadFloat(file, "LightMax"))
            l.lightMax = std::max(*v, 0.0f);
        if (auto v = ReadFloat(file, "LightFalloff"))
            l.lightFalloff = std::max(*v, 0.0f);
        if (auto v = ReadFloat(file, "Range"))
            l.range = std::clamp(*v, 500.0f, 200000.0f);
        if (auto v = ReadFloat(file, "NoiseAmount"))
            l.noiseAmount = std::clamp(*v, 0.0f, 1.0f);
        if (auto v = ReadFloat(file, "NoiseSize"))
            l.noiseSize = std::clamp(*v, 10.0f, 100000.0f);
        if (auto v = ReadFloat(file, "NoiseSpeed"))
            l.noiseSpeed = std::clamp(*v, 0.0f, 10000.0f);
        if (auto text = ReadKey(file, "Hide"))
        {
            std::istringstream in(*text);
            std::string name;
            while (std::getline(in, name, ','))
            {
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                if (!name.empty())
                    l.hide.push_back(name);
            }
        }
        return l;
    }
}

namespace
{
    void LogLevel()
    {
        spdlog::info("PtVolumeFog: map {}: {}, density {}, height falloff {:.6f}/unit above {}, anisotropy {}, lights x{}, range {}, "
        "light at most {}, falling off past {} units, noise {} of {} units drifting {} units/s, {} hidden materials", map.empty() ? "?" : map, level.enabled ? "on" : "off",
        level.density ? std::format("{:.6f}/unit", *level.density) : std::string("from the game's fog"), level.heightFalloff,
        level.baseHeight, level.anisotropy, level.lights, level.range, level.lightMax, level.lightFalloff, level.noiseAmount, level.noiseSize, level.noiseSpeed,
        level.hide.size());
    }
}

void pt::VolumeFog::SetMap(std::string name)
{
    map = std::move(name);
    level = Load();
    hiddenMaterials.clear();
    LogLevel();
}

const std::string& pt::VolumeFog::Map()
{
    return map;
}

pt::VolumeFog::Values pt::VolumeFog::Resolve(const Raster::Fog& gameFog, const Environment& env, const Float3& cameraPos)
{
    if (++framesSinceCheck >= 30)
    {
        framesSinceCheck = 0;
        if (WriteTime() != loadedTime)
        {
            level = Load();
            hiddenMaterials.clear();
            LogLevel();
        }
    }
    Values v;
    if (!level.enabled)
        return v;

    // The game's fog: as much light comes through as the game's fog leaves of a surface, where it is half way to its
    // colour, or where it stops thickening (its coordinate at 1) if it never gets there
    float density = 0.0f;
    Float3 colour{};
    if (gameFog.valid && gameFog.scale > 1e-6f)
    {
        const float n = std::sqrt(gameFog.plane[0] * gameFog.plane[0] + gameFog.plane[1] * gameFog.plane[1] + gameFog.plane[2] * gameFog.plane[2]);
        const float u0 = gameFog.plane[0] * cameraPos.x + gameFog.plane[1] * cameraPos.y + gameFog.plane[2] * cameraPos.z + gameFog.plane[3];
        const float u = std::min((0.5f - gameFog.bias) / gameFog.scale, 1.0f);
        const float f = std::clamp(u * gameFog.scale + gameFog.bias, 0.0f, 0.95f);
        if (n > 1e-9f && f > 0.0f)
            density = -std::log(1.0f - f) / std::max((u - u0) / n, 100.0f);
        colour = { GammaToLinear(gameFog.colour[0]), GammaToLinear(gameFog.colour[1]), GammaToLinear(gameFog.colour[2]) };
    }
    else if (env.fogDensity > 0.0f && env.fogEnd > env.fogStart)
    {
        density = -std::log(1.0f - std::min(env.fogDensity, 0.95f)) / std::max(env.fogEnd, 100.0f);
        colour = env.fogColor;
    }
    if (level.density)
        density = *level.density;
    density *= level.densityScale;
    if (level.colour)
        colour = *level.colour;

    v.on = density > 0.0f;
    v.density = density;
    v.heightFalloff = level.heightFalloff;
    v.baseHeight = level.baseHeight;
    v.anisotropy = level.anisotropy;
    v.light = { colour.x * level.ambient, colour.y * level.ambient, colour.z * level.ambient };
    v.lightScale = level.lights;
    v.lightMax = level.lightMax;
    v.lightFalloff = level.lightFalloff;
    v.farDepth = level.range;
    v.noiseAmount = level.noiseAmount;
    v.noiseSize = level.noiseSize;
    v.noiseSpeed = level.noiseSpeed;
    if (v.on)
        fogOnTick = GetTickCount64();
    return v;
}

namespace
{
    // The render interface's per-material-class draws: thiscall (material, geometry), ret 8
    constexpr int HideSlots[] = { 26, 32, 34 };
    SafetyHookInline hideHooks[std::size(HideSlots)];

    bool HiddenMaterial(const void* material)
    {
        if (!material || level.hide.empty())
            return false;
        auto [it, added] = hiddenMaterials.try_emplace(material, false);
        if (added && scct::IsReadable(material, 0x24))
        {
            const char* name = scct::NameAnsi(*reinterpret_cast<const int32_t*>(static_cast<const uint8_t*>(material) + 0x20));
            if (name && scct::IsReadable(name, 1))
            {
                it->second = pt::VolumeFog::Hides(name);
                if (it->second)
                    spdlog::info("PtVolumeFog: hiding {} ({}) while the fog is on", name, map);
            }
        }
        return it->second;
    }

    template <int I>
    uint32_t __fastcall DrawHidable(void* ri, void*, void* material, void* geometry)
    {
        const bool hide = GetTickCount64() - fogOnTick < 500 && HiddenMaterial(material);
        const bool before = std::exchange(hiding, hide);
        const auto result = hideHooks[I].thiscall<uint32_t>(ri, material, geometry);
        hiding = before;
        return result;
    }
    using DrawFn = uint32_t(__fastcall*)(void*, void*, void*, void*);
    constexpr DrawFn hideDetours[] = { &DrawHidable<0>, &DrawHidable<1>, &DrawHidable<2> };
}

void pt::VolumeFog::InstallHide(const uintptr_t* vtable)
{
    int installed = 0;
    for (size_t i = 0; i < std::size(HideSlots); ++i)
    {
        hideHooks[i] = safetyhook::create_inline(reinterpret_cast<void*>(vtable[HideSlots[i]]), reinterpret_cast<void*>(hideDetours[i]));
        if (hideHooks[i])
            ++installed;
        else
            spdlog::warn("PtVolumeFog: render interface slot {} not hooked: its fake fog stays", HideSlots[i]);
    }
    spdlog::info("PtVolumeFog: {} of {} material draws hooked for hiding fake fog", installed, std::size(HideSlots));
}

bool pt::VolumeFog::HidingDraw()
{
    return hiding;
}

bool pt::VolumeFog::Hides(std::string_view material)
{
    if (material.empty() || !level.enabled)
        return false;
    for (const auto& name : level.hide)
        if (name.size() == material.size() &&
            std::equal(name.begin(), name.end(), material.begin(), [](char a, char b) { return std::tolower(a) == std::tolower(b); }))
            return true;
    return false;
}

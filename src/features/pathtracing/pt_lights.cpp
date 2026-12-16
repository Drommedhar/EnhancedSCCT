#include "stdafx.h"
#include "script_call.hpp"
#include "pt_scene.hpp"
#include "pt_material.hpp"
#include "pt_loose_assets.hpp"
#include "pt_level_settings.hpp"
#include "config.hpp"
#include "common.hpp"
#include "feature.hpp"
#include "pathtracing.hpp"
#include "scct_globals.hpp"
#include "ue_reflect.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <numbers>
#include <random>
#include <unordered_map>
#include <unordered_set>

namespace
{
    using namespace pt;
    using ue::FindClass;
    using ue::FindProperty;
    using ue::Property;
    using ue::Read;
    using Clock = std::chrono::steady_clock;

    Config::Float lightScale("PathTracing", "PlacedLightBrightness", 1.0f);
    Config::Float lightDistance("PathTracing", "PlacedLightRange", 8000.0f);
    // Test: logs the nearest lights (name, set, effect, colour, radius, place) every five seconds
    Config::Value lightLog("PathTracingDev", "LogLights", 0);
    constexpr auto RefreshInterval = std::chrono::milliseconds(500);
    constexpr size_t MaxLights = 512;

    struct ColorFields
    {
        Property hue, saturation, brightness;
    };

    struct BgraColor
    {
        uint8_t b, g, r, a;
    };

    // A read of the game's memory that may fault (an actor freed while the level's list still names it): false then.
    // No page query (scct::IsReadable asks Windows about the page, about a microsecond each): a walk over the level's
    // actors makes thousands of these
    bool GuardedCopy(void* to, const void* from, size_t size) noexcept
    {
        __try
        {
            std::memcpy(to, from, size);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    template<class T>
    std::optional<T> RawRead(const void* object, ptrdiff_t offset)
    {
        T value;
        if (!object || offset < 0 || !GuardedCopy(&value, static_cast<const uint8_t*>(object) + offset, sizeof(T)))
            return std::nullopt;
        return value;
    }

    // The level's own actors (ULevel::Actors: the map's and every one spawned since, the list the game itself ticks),
    // each live one with its class, in place of a walk over every object of the game. False: the list is not read.
    // A walk over all objects took 27 ms at the bank, and so did this list while every actor was opened through the
    // reflection's checked reads (3365 actors, about ten page queries each): the lights, the particle systems and the
    // flashlights each asked for one twice a second, and a glowing mesh coming into view for up to two a frame.
    constexpr ptrdiff_t Level_Actors = 0x28;   // ULevel.Actors: its data, then its count (elite_difficulty.cpp)
    template<class Visit>
    bool WalkLevelActors(const void* level, Visit visit)
    {
        struct ActorArray
        {
            const void* const* data;
            int32_t            count;
        };
        // UObject's head (ue_reflect.cpp Header)
        struct Head
        {
            uintptr_t         vtable;
            int32_t           index;
            uint32_t          internal[4];
            const void*       outer;
            uint32_t          flags;
            int32_t           name;
            const ue::UClass* type;
        };
        constexpr uint32_t DeadFlags = 0x00800002;   // RF_Destroyed | RF_Unreachable
        ActorArray actors{};
        const auto* base = static_cast<const uint8_t*>(level);
        if (base && scct::IsReadable(base + Level_Actors, sizeof(actors)))
            std::memcpy(&actors, base + Level_Actors, sizeof(actors));
        if (!actors.data || actors.count <= 0 || actors.count > (1 << 20) ||
            !scct::IsReadable(actors.data, size_t(actors.count) * sizeof(void*)))
            return false;
        for (int32_t i = 0; i < actors.count; ++i)
        {
            const void* actor = actors.data[i];
            Head head;
            if (actor && GuardedCopy(&head, actor, sizeof(head)) && head.vtable && head.type && head.index >= 0 &&
                !(head.flags & DeadFlags))
                visit(actor, head.type);
        }
        return true;
    }

    // Those of some classes, each opened and checked as the reflection does it. wanted: asked of an actor of such a class
    // before it is opened (a raw read of what the caller looks for), so that a search among all actors opens few
    void ForEachLevelActor(const void* level, std::span<const ue::UClass* const> types, const std::function<void(ue::ObjectRef)>& visit,
        const std::function<bool(const void*)>& wanted = {})
    {
        std::unordered_map<const ue::UClass*, bool> accepted;
        const bool listed = WalkLevelActors(level, [&](const void* actor, const ue::UClass* type) {
            const auto [it, fresh] = accepted.try_emplace(type, false);
            if (fresh)
                it->second = std::any_of(types.begin(), types.end(), [&](const ue::UClass* t) { return ue::IsA(actor, t); });
            if (!it->second || (wanted && !wanted(actor)))
                return;
            if (const auto ref = ue::Reference(actor); !ref.Open().empty())
                visit(ref);
        });
        if (!listed)
        {
            static bool told = false;
            if (!std::exchange(told, true))
                spdlog::warn("PathTracing: the level's actor list is not read: its actors are looked for among all the game's objects");
            ue::ForEachObjectOfClass(types, visit);
        }
    }

    void ForEachLevelActor(const void* level, const ue::UClass* type, const std::function<void(ue::ObjectRef)>& visit,
        const std::function<bool(const void*)>& wanted = {})
    {
        ForEachLevelActor(level, std::span(&type, 1), visit, wanted);
    }

    struct Fields
    {
        const ue::UClass* game = FindClass("Engine.GameEngine");
        const ue::UClass* level = FindClass("Engine.Level");
        const ue::UClass* actor = FindClass("Engine.Actor");
        const ue::UClass* light = FindClass("Engine.Light");
        const ue::UClass* zone = FindClass("Engine.ZoneInfo");
        const ue::UClass* info = FindClass("Engine.LevelInfo");

        Property current = FindProperty(game, "GLevel", "ObjectProperty");
        Property xLevel = FindProperty(actor, "XLevel", "ObjectProperty");
        Property location = FindProperty(actor, "Location", "StructProperty");
        Property rotation = FindProperty(actor, "Rotation", "StructProperty");
        Property base = FindProperty(actor, "Base", "ObjectProperty");
        Property regionZone = ue::FindMember(FindProperty(actor, "Region", "StructProperty"), "Zone", "ObjectProperty");
        Property regionZoneNumber = ue::FindMember(FindProperty(actor, "Region", "StructProperty"), "ZoneNumber", "ByteProperty");
        Property deleting = FindProperty(actor, "bDeleteMe", "BoolProperty");
        Property pending = FindProperty(actor, "bPendingDelete", "BoolProperty");

        ColorFields color{ FindProperty(light, "LightHue", "ByteProperty"),
            FindProperty(light, "LightSaturation", "ByteProperty"), FindProperty(light, "LightBrightness", "ByteProperty") };
        ColorFields ambient{ FindProperty(zone, "AmbientHue", "ByteProperty"),
            FindProperty(zone, "AmbientSaturation", "ByteProperty"), FindProperty(zone, "AmbientBrightness", "ByteProperty") };
        ColorFields specularColor{ FindProperty(light, "LightSpecularHue", "ByteProperty"),
            FindProperty(light, "LightSpecularSaturation", "ByteProperty"), FindProperty(light, "LightSpecularBrightness", "ByteProperty") };

        Property type = FindProperty(light, "LightType", "ByteProperty");
        Property effect = FindProperty(light, "LightEffect", "ByteProperty");
        Property lightRadius = FindProperty(light, "LightRadius", "ByteProperty");
        Property flicker = FindProperty(light, "FlickerMinIntensity", "ByteProperty");
        Property cone = FindProperty(light, "LightCone", "ByteProperty");
        Property diffuse = FindProperty(light, "DiffuseRadius", "FloatProperty");
        Property specularRange = FindProperty(light, "SpecularRadius", "FloatProperty");
        Property independentSpecular = FindProperty(light, "bIndependentSpecularColor", "BoolProperty");
        Property diffuseIntensity = FindProperty(light, "SM3_LightIntensity", "ByteProperty");
        Property specularIntensity = FindProperty(light, "SM3_LightSpecularIntensity", "ByteProperty");
        Property lightSet = FindProperty(light, "LightSet", "ByteProperty");
        Property specular = FindProperty(light, "bEnableSpecular", "BoolProperty");
        Property shadows = FindProperty(light, "bCastShadows", "BoolProperty");

        // ZoneInfo environment / fog properties
        Property interiorZone = FindProperty(zone, "InteriorZone", "BoolProperty");
        Property bDistanceFog = FindProperty(zone, "bDistanceFog", "BoolProperty");
        Property distanceFogColor = FindProperty(zone, "DistanceFogColor", "StructProperty");
        Property distanceFogStart = FindProperty(zone, "DistanceFogStart", "FloatProperty");
        Property distanceFogEnd = FindProperty(zone, "DistanceFogEnd", "FloatProperty");
        Property distanceFogDensity = FindProperty(zone, "DistanceFogDensity", "ByteProperty");

        bool Ready() const
        {
            return level && info && current.offset >= 0 && xLevel.offset >= 0 && location.elementSize == sizeof(Float3) &&
                type.offset >= 0 && effect.offset >= 0 && color.brightness.offset >= 0 && pending.mask && deleting.mask &&
                rotation.elementSize == 12 && diffuse.offset >= 0 && lightSet.offset >= 0 &&
                color.hue.offset >= 0 && color.saturation.offset >= 0 && shadows.mask && cone.offset >= 0;
        }

        bool InLevel(ue::View view, const void* activeLevel) const
        {
            return Read<const void*>(view, xLevel) == activeLevel &&
                ue::ReadBool(view, deleting) == false && ue::ReadBool(view, pending) == false;
        }
    };

    struct Emitter
    {
        ue::ObjectRef actor;
        bool echelon;
    };

    struct Rotator { int pitch, yaw, roll; };

    // Rows are the rotated X, Y and Z axes (FRotationMatrix)
    struct Axes { Float3 x, y, z; };

    // A light based on the lamp actor that carries it, as the light was when the lamp last stood still
    struct Mount
    {
        Float3 lightAt{};   // the light's own Location: the game never updates it when the lamp moves
        Float3 baseAt{};    // the lamp when the light was bound
        Axes   baseAxes{};
        Float3 local{};     // light position in the lamp's frame
        Float3 localDir{};  // light direction in the lamp's frame
        bool   oriented = false;
    };

    struct Scene
    {
        ue::ObjectRef level, info;
        Property deadLight;
        std::vector<Emitter> emitters;
        std::vector<ue::ObjectRef> cameras;
        Clock::time_point nextScan;
        bool loggedSummary = false;
        std::unordered_map<const void*, Mount> mounts;
        std::shared_ptr<const MeshZones> meshZones;
        std::string meshZonesSkip;   // the level's TraceSkip they were made with
        // The actors that place remembered meshes (ActorOf), and where a search found none, when to look again
        std::unordered_map<const void*, Float4x4> placers;   // with its pose this frame
        std::unordered_map<uint64_t, Clock::time_point> searchedAt;
        uint32_t searchesThisFrame = 0;
        std::unordered_set<uint64_t> unplacedTold;
        uint32_t glowPlacersLogged = 0;
        // Glowing meshes whose search was past a frame's few (a survey of the level draws all its lamps in one frame):
        // looked for together as the next frame begins (SearchOwed), so a lamp out of view follows its fixture too
        std::deque<Float4x4> owed;
        std::unordered_set<uint64_t> owedKeys;
        // The level's moving actors: what turns, swings, slides or is thrown, and what hangs on those (ScanMovers); their
        // poses and the placers', read once a frame and kept by where they stand (PoseCell), for ActorOf to match every
        // static mesh drawn against
        std::vector<const void*> movers;
        Clock::time_point nextMoverScan;
        uint32_t moverScans = 0;
        uint32_t moverPlacersLogged = 0;
        std::vector<std::pair<const void*, Float4x4>> moverPoses;
        std::unordered_multimap<uint64_t, uint32_t> moverCells;

        void Scan(const Fields& f, ue::ObjectRef active, Clock::time_point now)
        {
            if (active != level)
            {
                loggedSummary = false;
                mounts.clear();
                placers.clear();
                searchedAt.clear();
                owed.clear();
                owedKeys.clear();
                unplacedTold.clear();
                glowPlacersLogged = 0;
                movers.clear();
                moverPoses.clear();
                moverCells.clear();
                nextMoverScan = {};
                moverScans = 0;
                moverPlacersLogged = 0;
            }
            level = active;
            nextScan = now + RefreshInterval;
            info = {};
            emitters.clear();
            cameras.clear();
            if (!level.address)
                return;
            auto echelon = FindClass("Echelon.ELight");
            auto camera = FindClass("Echelon.EPlayerCam");
            deadLight = FindProperty(echelon, "bDeadLight", "BoolProperty");
            const ue::UClass* types[] = { f.light, f.info, camera, FindClass("Engine.PlayerController") };
            ForEachLevelActor(level.address, types, [&](ue::ObjectRef ref) {
                if (!f.InLevel(ref.Open(), level.address))
                    return;
                if (ue::IsA(ref.address, f.light))
                    emitters.push_back({ ref, ue::IsA(ref.address, echelon) });
                else if (ue::IsA(ref.address, f.info))
                    info = ref;
                else
                    cameras.push_back(ref);
            });
        }
    };

    float DistanceSquared(Float3 a, Float3 b)
    {
        const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        return x * x + y * y + z * z;
    }

    std::optional<Float3> LightColor(ue::View view, const ColorFields& fields, float scale)
    {
        const auto hue = Read<uint8_t>(view, fields.hue);
        const auto sat = Read<uint8_t>(view, fields.saturation);
        const auto brightness = Read<uint8_t>(view, fields.brightness);
        if (!hue || !sat || !brightness)
            return {};
        return pt::AuthoredColor(*hue, *sat, *brightness, scale);
    }

    std::optional<Float3> AmbientColorLinear(ue::View view, const ColorFields& fields, float scale)
    {
        const auto hue = Read<uint8_t>(view, fields.hue);
        const auto sat = Read<uint8_t>(view, fields.saturation);
        const auto brightness = Read<uint8_t>(view, fields.brightness);
        if (!hue || !sat || !brightness)
            return {};
        if (*brightness == 0)
            return Float3{ 0.0f, 0.0f, 0.0f };
        // Zone ambient is authored in sRGB/gamma space (e.g. 5/255 in dark caves -> ~0.0015 linear, NOT 0.0196 linear).
        const Float3 unitChroma = pt::AuthoredColor(*hue, *sat, 255, 1.0f);
        const float linIntensity = SrgbChannelToLinear(*brightness / 255.0f) * scale;
        return Float3{ unitChroma.x * linIntensity, unitChroma.y * linIntensity, unitChroma.z * linIntensity };
    }

    Environment CollectEnvironment(const Scene& scene, const Fields& f, Float3 eye, float scale)
    {
        Environment env{};
        ue::View activeZoneView{};
        float bestDistSq = 250.0f * 250.0f;

        for (const auto& camera : scene.cameras)
        {
            auto view = camera.Open();
            auto position = Read<Float3>(view, f.location);
            if (!position || !f.InLevel(view, scene.level.address))
                continue;
            const float d2 = DistanceSquared(*position, eye);
            if (d2 >= bestDistSq)
                continue;
            auto zone = Read<const void*>(view, f.regionZone).value_or(nullptr);
            if (!ue::IsA(zone, f.zone))
                continue;
            auto zoneView = ue::Reference(zone).Open();
            if (f.InLevel(zoneView, scene.level.address))
            {
                bestDistSq = d2;
                activeZoneView = zoneView;
                env.zone = zone;
            }
        }
        if (activeZoneView.empty())
        {
            auto infoView = scene.info.Open();
            if (f.InLevel(infoView, scene.level.address))
            {
                activeZoneView = infoView;
                env.zone = scene.info.address;
            }
        }

        if (!activeZoneView.empty())
        {
            // Properly gamma-decoded linear zone ambient so pitch-black stealth rooms stay truly dark when lights are out
            env.ambient = AmbientColorLinear(activeZoneView, f.ambient, scale * 0.85f).value_or(Float3{ 0.0012f, 0.0015f, 0.0020f });
            env.interiorZone = ue::ReadBool(activeZoneView, f.interiorZone).value_or(false);

            if (ue::ReadBool(activeZoneView, f.bDistanceFog).value_or(false))
            {
                const auto fogCol = Read<BgraColor>(activeZoneView, f.distanceFogColor);
                const float start = Read<float>(activeZoneView, f.distanceFogStart).value_or(3000.0f);
                const float end = Read<float>(activeZoneView, f.distanceFogEnd).value_or(8000.0f);
                const uint8_t density = Read<uint8_t>(activeZoneView, f.distanceFogDensity).value_or(0);
                if (fogCol && end > start && density > 0)
                {
                    env.fogColor = {
                        SrgbChannelToLinear(fogCol->r / 255.0f),
                        SrgbChannelToLinear(fogCol->g / 255.0f),
                        SrgbChannelToLinear(fogCol->b / 255.0f),
                    };
                    env.fogStart = start;
                    env.fogEnd = end;
                    env.fogDensity = density / 255.0f;
                }
            }
        }

        // Physical night sky dome (only sampled by rays that actually miss all geometry and escape to the open sky)
        if (env.interiorZone)
        {
            env.skyZenith  = { env.ambient.x * 0.50f, env.ambient.y * 0.50f, env.ambient.z * 0.50f };
            env.skyHorizon = { env.ambient.x * 0.75f, env.ambient.y * 0.75f, env.ambient.z * 0.75f };
        }
        else
        {
            // Night sky: the zone's distance-fog colour is what SCCT fades distant geometry and its sky dome into,
            // so it is the sky colour. Without fog, fall back to the zone ambient. No invented colour bias.
            const float fogLuma = env.fogColor.x * 0.2126f + env.fogColor.y * 0.7152f + env.fogColor.z * 0.0722f;
            const Float3 src = fogLuma > 0.002f ? env.fogColor : env.ambient;
            auto limit = [](Float3 c, float maxChannel)
            {
                const float m = std::max({ c.x, c.y, c.z, 1e-6f });
                const float k = m > maxChannel ? maxChannel / m : 1.0f;
                return Float3{ c.x * k, c.y * k, c.z * k };
            };
            env.skyZenith  = limit({ src.x * 0.35f + env.ambient.x * 0.5f, src.y * 0.35f + env.ambient.y * 0.5f,
                                     src.z * 0.35f + env.ambient.z * 0.5f }, 0.02f);
            env.skyHorizon = limit({ src.x * 0.60f + env.ambient.x * 0.5f, src.y * 0.60f + env.ambient.y * 0.5f,
                                     src.z * 0.60f + env.ambient.z * 0.5f }, 0.03f);
        }

        return env;
    }

    enum Effect : uint8_t { Omni = 0, Spotlight = 1, PerPixelOmni = 2, PerPixelSpot = 3, ShadowSpot = 4 };

    // LT_Flicker modulates EPP lights by 1 - k + k * appFrand() (10AC04A8).
    float Flicker(ue::View view, const Fields& f, uint8_t effect)
    {
        if (effect != PerPixelOmni && effect != PerPixelSpot)
            return 1.0f;
        auto intensity = Read<uint8_t>(view, f.flicker);
        if (!intensity)
            return 1.0f;
        static std::minstd_rand random;
        const float k = *intensity * 0.00392f;
        return 1.0f - k + k * std::generate_canonical<float, 24>(random);
    }

    Axes AxesOf(const Rotator& r)
    {
        constexpr float unit = std::numbers::pi_v<float> / 32768.0f;
        const float p = uint16_t(r.pitch) * unit, y = uint16_t(r.yaw) * unit, w = uint16_t(r.roll) * unit;
        const float sp = std::sin(p), cp = std::cos(p), sy = std::sin(y), cy = std::cos(y), sr = std::sin(w), cr = std::cos(w);
        return { { cp * cy, cp * sy, sp },
                 { sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp },
                 { -(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp } };
    }

    float Dot(const Float3& a, const Float3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    Float3 ToLocal(const Axes& a, const Float3& v) { return { Dot(v, a.x), Dot(v, a.y), Dot(v, a.z) }; }

    Float3 ToWorld(const Axes& a, const Float3& v)
    {
        return { v.x * a.x.x + v.y * a.y.x + v.z * a.z.x, v.x * a.x.y + v.y * a.y.y + v.z * a.z.y,
                 v.x * a.x.z + v.y * a.y.z + v.z * a.z.z };
    }

    bool Orient(Light& light, ue::View view, const Fields& f)
    {
        auto rot = Read<Rotator>(view, f.rotation);
        if (!rot)
            return false;
        light.direction = AxesOf(*rot).x;
        if (light.kind == LightKind::Spot)
        {
            auto cone = Read<uint8_t>(view, f.cone);
            if (!cone || !*cone)
            {
                // Spotlight with zero cone acts as an omni point emitter
                light.kind = LightKind::Point;
                return true;
            }
            // RenderLightInfo.Theta = 0, Phi = LightCone * pi / 256 (10AC06F0). Phi is the full angle.
            const float halfAngle = *cone * (std::numbers::pi_v<float> / 512.0f);
            light.cosOuter = std::cos(halfAngle);
            light.cosInner = std::cos(halfAngle * 0.55f);
        }
        return true;
    }

    struct Candidate
    {
        float distanceSquared;
        Light light;
    };

    float LocalRadius(ue::View view, Property field)
    {
        const float radius = Read<float>(view, field).value_or(0.0f);
        return std::isfinite(radius) && radius > 0.0f ? radius : 0.0f;
    }

    // The colour SCCT's SM3 world shaders light with, as they receive it (verified against the PS constants c6..c13 the
    // game sets per draw): an HSV colour with the hue byte as 0..360 degrees and saturation inverted (255 is white),
    // times brightness / 255, times intensity * 2 / 255, times 8 for omni lights and 4 for spots. It is in the shaders'
    // gamma-space units (the shaders light in gamma space).
    Float3 GameColor(uint8_t hue, uint8_t saturation, uint8_t brightness, uint8_t intensity, float factor)
    {
        const float h = hue * (6.0f / 256.0f);
        const float s = 1.0f - saturation / 255.0f;
        const int sector = static_cast<int>(h) % 6;
        const float f = h - std::floor(h);
        const float p = 1.0f - s, q = 1.0f - s * f, t = 1.0f - s * (1.0f - f);
        const Float3 rgb[6]{ { 1, t, p }, { q, 1, p }, { p, 1, t }, { p, q, 1 }, { t, p, 1 }, { 1, p, q } };
        const float scale = brightness / 255.0f * (intensity * 2.0f / 255.0f) * factor;
        return { rgb[sector].x * scale, rgb[sector].y * scale, rgb[sector].z * scale };
    }

    bool SetEmission(Light& light, ue::View view, const Fields& f, float scale, float modulation, uint8_t effect)
    {
        // Lightmap lights (Omni, Spotlight) are baked into the lightmaps and vertex colours the game lights with as
        // ambient; only the per-pixel lights are applied by the shaders
        if (effect == Omni || effect == Spotlight)
            return false;
        const float factor = (effect == PerPixelOmni ? 8.0f : 4.0f) * scale;
        const auto byte = [&](Property p, uint8_t fallback) { return Read<uint8_t>(view, p).value_or(fallback); };
        const uint8_t diffuseIntensity = byte(f.diffuseIntensity, 128), specularIntensity = byte(f.specularIntensity, 128);
        const bool independent = ue::ReadBool(view, f.independentSpecular).value_or(false);
        const ColorFields& specularFields = independent ? f.specularColor : f.color;
        light.color = GameColor(byte(f.color.hue, 0), byte(f.color.saturation, 255), byte(f.color.brightness, 0),
            diffuseIntensity, factor * modulation);
        light.specularColor = GameColor(byte(specularFields.hue, 0), byte(specularFields.saturation, 255),
            byte(specularFields.brightness, 0), specularIntensity, factor * (independent ? 1.0f : modulation));
        if (!light.enableSpecular)
            light.specularColor = {};
        const auto lit = [](Float3 c) { return c.x > 0.0005f || c.y > 0.0005f || c.z > 0.0005f; };
        return light.radius > 0.0f && (lit(light.color) || lit(light.specularColor));
    }

    // SCCT leaves a Light actor where it was placed when the lamp it is based on swings or falls (a lamp hit by a
    // thrown object). The light is bound to its Base while both are at rest and from then on moves and turns with it.
    void FollowBase(Light& light, const Emitter& emitter, ue::View view, Scene& scene, const Fields& f)
    {
        constexpr float MaxOffset = 512.0f;   // a light further from its Base was placed elsewhere on purpose
        const void* base = Read<const void*>(view, f.base).value_or(nullptr);
        if (!base || base == scene.level.address || !ue::IsA(base, f.actor))
            return;
        const auto baseView = ue::Reference(base).Open();
        const auto at = Read<Float3>(baseView, f.location);
        const auto rot = Read<Rotator>(baseView, f.rotation);
        if (!at || !rot)
            return;
        const Float3 offset{ light.position.x - at->x, light.position.y - at->y, light.position.z - at->z };
        const Axes axes = AxesOf(*rot);
        auto& mount = scene.mounts[emitter.actor.address];
        if (mount.lightAt.x != light.position.x || mount.lightAt.y != light.position.y || mount.lightAt.z != light.position.z)
        {
            // First sight, or the game moved the light itself: bind anew
            mount.lightAt = light.position;
            mount.baseAt = *at;
            mount.baseAxes = axes;
            mount.local = ToLocal(axes, offset);
            mount.oriented = light.kind != LightKind::Point;
            mount.localDir = mount.oriented ? ToLocal(axes, light.direction) : Float3{};
        }
        if (Dot(mount.local, mount.local) > MaxOffset * MaxOffset)
            return;
        const Float3 moved = ToWorld(axes, mount.local);
        light.position = { at->x + moved.x, at->y + moved.y, at->z + moved.z };
        if (mount.oriented)
            light.direction = ToWorld(axes, mount.localDir);
        light.followsActor = true;
        // Back to where the game has the light: into the lamp's frame now, out of it as it was when bound
        auto& m = light.toPlaced.m;
        const float* now[3]{ &axes.x.x, &axes.y.x, &axes.z.x };
        const float* then[3]{ &mount.baseAxes.x.x, &mount.baseAxes.y.x, &mount.baseAxes.z.x };
        m[0][3] = m[1][3] = m[2][3] = 0.0f;
        m[3][3] = 1.0f;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                m[i][j] = now[0][i] * then[0][j] + now[1][i] * then[1][j] + now[2][i] * then[2][j];
        const float* bindAt = &mount.baseAt.x;
        for (int j = 0; j < 3; ++j)
            m[3][j] = bindAt[j] - (at->x * m[0][j] + at->y * m[1][j] + at->z * m[2][j]);
    }

    std::optional<Candidate> Sample(const Emitter& emitter, Scene& scene, const Fields& f, Float3 eye,
                                    float distanceLimit, float scale)
    {
        const auto view = emitter.actor.Open();
        if (!f.InLevel(view, scene.level.address) || (emitter.echelon && ue::ReadBool(view, scene.deadLight) != false))
            return {};
        const auto type = Read<uint8_t>(view, f.type);
        const auto effect = Read<uint8_t>(view, f.effect);
        const auto position = Read<Float3>(view, f.location);
        const auto shadows = ue::ReadBool(view, f.shadows);
        const auto lightSet = Read<uint8_t>(view, f.lightSet);

        // Engine.Light.ELightSet: 0=All, 1=Characters, 2=NonCharacters, 3=Particles, 4=Selective.
        // Skip Particles (3, e.g. 20000-unit dust lights). Keep Selective (4) as world lights since SCCT uses
        // LS_Selective for many primary room bulbs and swinging lamps (e.g. ELight70/42/90/93/95 in 01_lighthouse).
        if (!lightSet || *lightSet == 3 || *lightSet > 4)
            return {};
        constexpr uint32_t receiverMasks[]{ AllReceivers, CharacterReceiver, WorldReceiver, 0u, WorldReceiver };
        // Accept all active Unreal LightTypes (>= 1: Steady, Pulse, Blink, Flicker, Strobe, etc.)
        if (!type || *type == 0 || !effect || *effect > ShadowSpot || !position)
            return {};

        Light light;
        light.actor = emitter.actor.address;
        light.position = *position;
        light.receiverMask = receiverMasks[*lightSet];
        // In path tracing, all world-affecting local lights cast real soft ray-traced shadows;
        // character-only rim/fill lights respect their authored bCastShadows flag.
        light.castShadows = (*lightSet == 1) ? shadows.value_or(false) : true;
        light.enableSpecular = ue::ReadBool(view, f.specular).value_or(true);

        const bool isSpot = (*effect == Spotlight || *effect == PerPixelSpot || *effect == ShadowSpot);
        if (isSpot)
            light.kind = LightKind::Spot;

        const float squared = DistanceSquared(*position, eye);
        // The shaders' range is DiffuseRadius: omni lights fade out by it, spots run their falloff texture over it
        light.radius = LocalRadius(view, f.diffuse);
        if (light.radius <= 0.0f)
            light.radius = Read<uint8_t>(view, f.lightRadius).value_or(0) * 25.0f;
        // Skip oversized outdoor/special LS_Selective lights (>2000 units) so they never wash out adjacent interiors
        if (*lightSet == 4 && light.radius > 2000.0f)
            return {};
        light.specularRadius = light.enableSpecular ? light.radius : 0.0f;

        // Small emitters keep the shadows of lamp shades, bars and beams crisp
        light.sourceRadius = isSpot ? std::clamp(light.radius * 0.0035f, 1.5f, 4.0f) : std::clamp(light.radius * 0.007f, 2.0f, 6.0f);

        const float extent = std::max(light.radius, light.specularRadius);
        if (!std::isfinite(squared) || extent <= 0.0f || std::sqrt(squared) - extent > distanceLimit)
            return {};
        if (light.kind != LightKind::Point && !Orient(light, view, f))
            return {};
        FollowBase(light, emitter, view, scene, f);
        const float modulation = *type == 2 ? Flicker(view, f, *effect) : 1.0f;
        if (!SetEmission(light, view, f, scale, modulation, *effect))
            return {};
        return Candidate{ squared, light };
    }

    std::vector<Light> Nearest(Scene& scene, const Fields& f, Float3 eye, float distanceLimit, float scale)
    {
        static std::vector<Candidate> candidates;
        candidates.clear();
        for (const auto& emitter : scene.emitters)
        {
            auto candidate = Sample(emitter, scene, f, eye, distanceLimit, scale);
            if (candidate)
                candidates.push_back(*candidate);
        }
        const size_t count = std::min(MaxLights, candidates.size());
        std::partial_sort(candidates.begin(), candidates.begin() + count, candidates.end(),
            [](const Candidate& a, const Candidate& b) { return a.distanceSquared < b.distanceSquared; });
        std::vector<Light> lights;
        lights.reserve(count);
        for (size_t i = 0; i < count; ++i)
            lights.push_back(candidates[i].light);

        // PathTracingDev.LogLights: the nearest lights to the camera, every few seconds
        static ULONGLONG nextLog = 0;
        if (lightLog && GetTickCount64() >= nextLog)
        {
            nextLog = GetTickCount64() + 5000;
            std::string line;
            for (size_t i = 0; i < std::min<size_t>(count, 16); ++i)
            {
                const auto& c = candidates[i].light;
                const auto view = ue::Reference(c.actor).Open();
                const char* name = scct::NameAnsi(ue::Reference(c.actor).name);
                const auto byte = [&](Property p) { return int(Read<uint8_t>(view, p).value_or(255)); };
                line += std::format(" [{} d{:.0f} set{} fx{} type{} hsb {}/{}/{} r{:.0f} rgb {:.2f} {:.2f} {:.2f} spec {:.2f} {:.2f} {:.2f} at {:.0f} {:.0f} {:.0f} mask{} shadows{}]",
                    name ? name : "?", std::sqrt(candidates[i].distanceSquared), byte(f.lightSet), byte(f.effect), byte(f.type),
                    byte(f.color.hue), byte(f.color.saturation), byte(f.color.brightness), c.radius, c.color.x, c.color.y,
                    c.color.z, c.specularColor.x, c.specularColor.y, c.specularColor.z, c.position.x, c.position.y, c.position.z,
                    c.receiverMask, c.castShadows ? 1 : 0);
            }
            spdlog::info("PathTracing: nearest lights:{}", line);
        }
        return lights;
    }

    // Each static mesh actor of the level by where it stands, to its zone
    std::shared_ptr<const MeshZones> MapMeshZones(const Scene& scene, const Fields& f)
    {
        auto zones = std::make_shared<MeshZones>();
        const auto* meshActor = FindClass("Engine.StaticMeshActor");
        if (!meshActor || !scene.level.address)
            return zones;
        const Property staticMesh = FindProperty(meshActor, "StaticMesh", "ObjectProperty");
        std::vector<std::string> standInNames;
        // The level's own stand-ins besides the MOCKUP rule (docs/PathTracing_Fog_Zones_Plan.md topic 4, Q11): TraceSkip =
        // <mesh>, <mesh>, ... in its section, mesh names whole, case ignored
        std::unordered_set<std::string> skip;
        {
            const std::string list = pt::LevelSettings::Key("TraceSkip").value_or("");
            size_t at = 0;
            while (at <= list.size())
            {
                size_t end = list.find_first_of(",;", at);
                if (end == std::string::npos)
                    end = list.size();
                std::string n = list.substr(at, end - at);
                const size_t b = n.find_first_not_of(" \t"), e = n.find_last_not_of(" \t");
                if (b != std::string::npos)
                {
                    n = n.substr(b, e - b + 1);
                    for (auto& c : n)
                        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    skip.insert(std::move(n));
                }
                at = end + 1;
            }
        }
        std::unordered_set<std::string> skipFound;
        // Loose meshes (pt_loose_assets.cpp): each place's mesh by name, its replacement loaded from the start
        const bool looseMeshes = Loose::MeshesOn();
        std::unordered_set<std::string> meshNames;
        ForEachLevelActor(scene.level.address, meshActor, [&](ue::ObjectRef ref) {
            const auto view = ref.Open();
            const auto position = Read<Float3>(view, f.location);
            if (!position || !f.InLevel(view, scene.level.address))
                return;
            // A stand-in: its mesh is named ...MOCKUP...
            if (const void* mesh = Read<const void*>(view, staticMesh).value_or(nullptr))
            {
                if (looseMeshes)
                {
                    std::string path = Loose::ObjectPath(mesh);
                    const auto [it, added] = zones->meshNames.try_emplace(MeshZones::Key(*position), path);
                    if (!added && it->second != path)
                        it->second.clear();
                    if (!path.empty())
                        meshNames.insert(std::move(path));
                }
                const char* name = scct::NameAnsi(ue::Reference(mesh).name);
                if (name && scct::IsReadable(name, 1))
                {
                    std::string upper(name);
                    for (auto& c : upper)
                        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                    const bool listed = skip.contains(upper);
                    if (listed)
                        skipFound.insert(upper);
                    if ((listed || upper.find("MOCKUP") != std::string::npos) && zones->standIns.insert(MeshZones::Key(*position)).second)
                        standInNames.emplace_back(std::format("{} at {:.0f} {:.0f} {:.0f} ({})", name, position->x, position->y,
                            position->z, listed ? "TraceSkip" : "MOCKUP in its name"));
                }
            }
            const auto zone = Read<const void*>(view, f.regionZone).value_or(nullptr);
            if (!ue::IsA(zone, f.zone))
                return;
            const auto [it, added] = zones->at.try_emplace(MeshZones::Key(*position), zone);
            if (!added && it->second != zone)
                it->second = nullptr;
        });
        if (looseMeshes)
            Loose::PrefetchMeshes(std::vector<std::string>(meshNames.begin(), meshNames.end()));
        size_t known = 0;
        for (const auto& [key, zone] : zones->at)
            known += zone != nullptr;
        spdlog::info("PathTracing: zones of {} static mesh places ({} shared by several zones)", known, zones->at.size() - known);
        if (!standInNames.empty())
        {
            std::string list;
            for (const auto& n : standInNames)
                list += (list.empty() ? "" : ", ") + n;
            spdlog::info("PathTracing: {} stand-in meshes, traced only while the game draws them (never with PathTracing.WholeLevel): {}",
                standInNames.size(), list);
        }
        for (const auto& n : skip)
            if (!skipFound.contains(n))
                spdlog::warn("PathTracing: TraceSkip names {}, which no static mesh of the level uses", n);
        return zones;
    }

    ue::ObjectRef CurrentLevel(const Fields& f)
    {
        if (!scct::IsReadable(&scct::GEngine, sizeof(void*)))
            return {};
        auto engine = scct::GEngine;
        if (!ue::IsA(engine, f.game))
            return {};
        auto level = Read<const void*>(ue::Reference(engine).Open(), f.current).value_or(nullptr);
        return ue::IsA(level, f.level) ? ue::Reference(level) : ue::ObjectRef{};
    }
}

FEATURE(PostInit, PathTracingLightReflection)
{
    if (PathTracing_Setting() && scct::IsReadable(&scct::GIsEditor, sizeof(int)) && !scct::GIsEditor)
        ue::Validate();
}

namespace
{
    Scene scene;
    std::optional<Fields> fields;

    // An actor's pose: rows its axes, then its Location
    std::optional<Float4x4> PoseOf(ue::View view, const Fields& f)
    {
        const auto at = Read<Float3>(view, f.location);
        const auto rot = Read<Rotator>(view, f.rotation);
        if (!at || !rot)
            return std::nullopt;
        const Axes a = AxesOf(*rot);
        Float4x4 pose{};
        const Float3 rows[4]{ a.x, a.y, a.z, *at };
        for (int i = 0; i < 4; ++i)
        {
            pose.m[i][0] = rows[i].x;
            pose.m[i][1] = rows[i].y;
            pose.m[i][2] = rows[i].z;
            pose.m[i][3] = i == 3 ? 1.0f : 0.0f;
        }
        return pose;
    }

    // EPhysics values that move an actor by itself: Rotating 4 (fans, the lighthouse's lamp), MovingBrush 5 (lifts, doors),
    // Trailer 6, Linear 8, Havok 10 (swinging, knocked, thrown). A ragdoll (11) is skinned: traced as the game draws it.
    bool MovingPhysics(uint8_t physics)
    {
        return physics == 4 || physics == 5 || physics == 6 || physics == 8 || physics == 10;
    }

    // ActorOf matches a mesh to an actor standing within a unit of its origin: each pose is kept in every cell that unit
    // reaches, so one cell holds all a mesh's candidates
    constexpr float PoseCellSize = 32.0f;

    uint64_t PoseCell(int64_t x, int64_t y, int64_t z)
    {
        return (static_cast<uint64_t>(x) & 0x1FFFFF) << 42 | (static_cast<uint64_t>(y) & 0x1FFFFF) << 21 |
            (static_cast<uint64_t>(z) & 0x1FFFFF);
    }

    uint64_t PoseCellOf(Float3 at)
    {
        return PoseCell(static_cast<int64_t>(std::floor(at.x / PoseCellSize)), static_cast<int64_t>(std::floor(at.y / PoseCellSize)),
            static_cast<int64_t>(std::floor(at.z / PoseCellSize)));
    }

    // The level's moving actors and the actors that hang on them (Base, and on those), at its start and once MoverRescan
    // later (what its scripts spawn as it begins). A scan reads every actor: 24 ms at the lighthouse.
    constexpr auto MoverRescan = std::chrono::seconds(15);

    void ScanMovers(const Fields& f, Clock::time_point now)
    {
        if (now < scene.nextMoverScan || !scene.level.address || scene.moverScans >= 2)
            return;
        scene.nextMoverScan = now + MoverRescan;
        ++scene.moverScans;
        static const Property physics = FindProperty(f.actor, "Physics", "ByteProperty");
        if (physics.offset < 0 || f.base.offset < 0)
            return;
        const auto start = Clock::now();
        std::unordered_set<const void*> moving;
        std::vector<std::pair<const void*, const void*>> hanging;   // an actor and what it hangs on
        // Read raw (WalkLevelActors): every actor of the level is asked
        const auto flag = [](const void* actor, const Property& field) {
            const auto word = RawRead<uint32_t>(actor, field.offset);
            return !word || (*word & field.mask) != 0;
        };
        const bool listed = WalkLevelActors(scene.level.address, [&](const void* actor, const ue::UClass*) {
            if (RawRead<const void*>(actor, f.xLevel.offset) != scene.level.address || flag(actor, f.deleting) || flag(actor, f.pending))
                return;
            if (MovingPhysics(RawRead<uint8_t>(actor, physics.offset).value_or(0)))
                moving.insert(actor);
            else if (const void* base = RawRead<const void*>(actor, f.base.offset).value_or(nullptr))
                hanging.emplace_back(actor, base);
        });
        if (!listed)
            ue::ForEachObjectOfClass(f.actor, [&](ue::ObjectRef ref) {
                const auto view = ref.Open();
                if (!f.InLevel(view, scene.level.address))
                    return;
                if (MovingPhysics(Read<uint8_t>(view, physics).value_or(0)))
                    moving.insert(ref.address);
                else if (const void* base = Read<const void*>(view, f.base).value_or(nullptr))
                    hanging.emplace_back(ref.address, base);
            });
        const size_t own = moving.size();
        for (bool grew = true; grew; )
        {
            grew = false;
            for (auto& [actor, base] : hanging)
                if (actor && moving.contains(base))
                {
                    moving.insert(actor);
                    actor = nullptr;
                    grew = true;
                }
        }
        const bool changed = moving.size() != scene.movers.size();
        scene.movers.assign(moving.begin(), moving.end());
        if (changed)
            spdlog::info("PathTracing: {} moving actors in the level ({} moving by themselves, {} hanging on them), found in {:.1f} ms: "
                "the meshes they place move with them out of view", moving.size(), own, moving.size() - own,
                std::chrono::duration<float, std::milli>(Clock::now() - start).count());
    }

    // Where the game has the actors that place remembered meshes, for the frame; and those and the movers by place, for
    // ActorOf
    void ReportPlacers()
    {
        std::vector<ActorPose> poses;
        scene.moverPoses.clear();
        scene.moverCells.clear();
        if (fields)
        {
            for (auto it = scene.placers.begin(); it != scene.placers.end(); )
            {
                const auto view = ue::Reference(it->first).Open();
                const auto pose = fields->InLevel(view, scene.level.address) ? PoseOf(view, *fields) : std::nullopt;
                if (!pose)
                {
                    it = scene.placers.erase(it);
                    continue;
                }
                it->second = *pose;
                poses.push_back({ it->first, *pose });
                scene.moverPoses.emplace_back(it->first, *pose);
                ++it;
            }
            for (const void* actor : scene.movers)
            {
                if (scene.placers.contains(actor))
                    continue;
                const auto view = ue::Reference(actor).Open();
                if (const auto pose = fields->InLevel(view, scene.level.address) ? PoseOf(view, *fields) : std::nullopt)
                    scene.moverPoses.emplace_back(actor, *pose);
            }
            for (uint32_t i = 0; i < scene.moverPoses.size(); ++i)
            {
                const auto& m = scene.moverPoses[i].second.m;
                int64_t lo[3], hi[3];
                for (int a = 0; a < 3; ++a)
                {
                    lo[a] = static_cast<int64_t>(std::floor((m[3][a] - 1.0f) / PoseCellSize));
                    hi[a] = static_cast<int64_t>(std::floor((m[3][a] + 1.0f) / PoseCellSize));
                }
                for (int64_t x = lo[0]; x <= hi[0]; ++x)
                    for (int64_t y = lo[1]; y <= hi[1]; ++y)
                        for (int64_t z = lo[2]; z <= hi[2]; ++z)
                            scene.moverCells.emplace(PoseCell(x, y, z), i);
            }
        }
        Capture::SetActorPoses(std::move(poses));
    }
}

std::vector<pt::Lights::SkyZone> pt::Lights::SkyZones()
{
    std::vector<SkyZone> zones;
    static const ue::UClass* skyClass = FindClass("Engine.SkyZoneInfo");
    if (!fields || !skyClass || !scene.level.address)
        return zones;
    const Fields& f = *fields;
    ForEachLevelActor(scene.level.address, skyClass, [&](ue::ObjectRef ref) {
        const auto view = ref.Open();
        const auto position = Read<Float3>(view, f.location);
        if (!position || !f.InLevel(view, scene.level.address))
            return;
        // The zone it stands in, whose ZoneInfo it is
        const void* zone = Read<const void*>(view, f.regionZone).value_or(nullptr);
        zones.push_back({ ue::IsA(zone, f.zone) ? zone : ref.address, *position });
    });
    return zones;
}

std::vector<pt::Lights::ZoneActor> pt::Lights::ZoneActors()
{
    std::vector<ZoneActor> actors;
    static const ue::UClass* levelInfoClass = FindClass("Engine.LevelInfo");
    if (!fields || !fields->zone || !scene.level.address)
        return actors;
    const Fields& f = *fields;
    ForEachLevelActor(scene.level.address, f.zone, [&](ue::ObjectRef ref) {
        // The LevelInfo stands for every zone that has no ZoneInfo of its own: it is no zone's own
        if (ue::IsA(ref.address, levelInfoClass))
            return;
        const auto view = ref.Open();
        if (!f.InLevel(view, scene.level.address))
            return;
        const auto number = Read<uint8_t>(view, f.regionZoneNumber);
        if (!number)
            return;
        actors.push_back({ ref.address, *number, ue::ReadBool(view, f.interiorZone).value_or(false),
            Read<Float3>(view, f.location).value_or(Float3{}) });
    });
    return actors;
}

const void* pt::Lights::LevelInfo()
{
    return scene.level.address ? scene.info.address : nullptr;
}

namespace
{
    // Rare: it stays lit while it is remembered, whatever becomes of its lamp
    void ToldUnplaced(uint64_t key, const Float3& at)
    {
        if (scene.unplacedTold.size() < 24 && scene.unplacedTold.insert(key).second)
            spdlog::info("PathTracing: no actor places the glowing mesh at {:.0f} {:.0f} {:.0f}: it cannot follow a lamp going off",
                at.x, at.y, at.z);
    }

    void ToldGlowPlacer(const void* actor, const Float3& at)
    {
        if (scene.glowPlacersLogged++ >= 16)
            return;
        const char* name = scct::NameAnsi(ue::Reference(actor).name);
        spdlog::info("PathTracing: {} places a glowing mesh at {:.0f} {:.0f} {:.0f}: it moves with it while the game does not draw it, "
            "and is lit as the game has its lamp{}", name && scct::IsReadable(name, 1) ? name : "an actor", at.x, at.y, at.z,
            scene.glowPlacersLogged == 16 ? " (and so on: the others are not listed)" : "");
    }

    // The searches owed to glowing meshes (ActorOf: a survey of the level draws all its lamps in one frame), all in one
    // reading of the level's actors
    void SearchOwed()
    {
        if (scene.owed.empty() || !fields || !scene.level.address)
            return;
        const Fields& f = *fields;
        struct Owed
        {
            Float3 at;
            Float3 axes[3];
            bool   found = false;
        };
        std::vector<Owed> owed;
        std::unordered_multimap<uint64_t, uint32_t> cells;
        for (const Float4x4& m : scene.owed)
        {
            Owed o;
            o.at = { m.m[3][0], m.m[3][1], m.m[3][2] };
            bool valid = true;
            for (int i = 0; i < 3; ++i)
            {
                const Float3 row{ m.m[i][0], m.m[i][1], m.m[i][2] };
                const float length = std::sqrt(Dot(row, row));
                valid = valid && std::isfinite(length) && length >= 1e-6f;
                o.axes[i] = valid ? Float3{ row.x / length, row.y / length, row.z / length } : Float3{};
            }
            if (!valid)
                continue;
            int64_t lo[3], hi[3];
            const float c[3]{ o.at.x, o.at.y, o.at.z };
            for (int a = 0; a < 3; ++a)
            {
                lo[a] = static_cast<int64_t>(std::floor((c[a] - 1.0f) / PoseCellSize));
                hi[a] = static_cast<int64_t>(std::floor((c[a] + 1.0f) / PoseCellSize));
            }
            for (int64_t x = lo[0]; x <= hi[0]; ++x)
                for (int64_t y = lo[1]; y <= hi[1]; ++y)
                    for (int64_t z = lo[2]; z <= hi[2]; ++z)
                        cells.emplace(PoseCell(x, y, z), static_cast<uint32_t>(owed.size()));
            owed.push_back(o);
        }
        scene.owed.clear();
        scene.owedKeys.clear();
        const auto start = Clock::now();
        uint32_t placed = 0;
        ForEachLevelActor(scene.level.address, f.actor, [&](ue::ObjectRef ref) {
            const auto view = ref.Open();
            if (!f.InLevel(view, scene.level.address))
                return;
            const auto actorPose = PoseOf(view, f);
            if (!actorPose)
                return;
            const auto& p = actorPose->m;
            const Float3 where{ p[3][0], p[3][1], p[3][2] };
            const auto [first, last] = cells.equal_range(PoseCellOf(where));
            for (auto it = first; it != last; ++it)
            {
                Owed& o = owed[it->second];
                if (o.found || DistanceSquared(o.at, where) > 1.0f)
                    continue;
                bool same = true;
                for (int i = 0; i < 3 && same; ++i)
                    same = Dot(o.axes[i], { p[i][0], p[i][1], p[i][2] }) >= 0.999f;
                if (!same)
                    continue;
                o.found = true;
                ++placed;
                if (scene.placers.try_emplace(ref.address, *actorPose).second)
                    ToldGlowPlacer(ref.address, o.at);
            }
        }, [&](const void* actor) {
            const auto where = RawRead<Float3>(actor, f.location.offset);
            return where && std::isfinite(where->x + where->y + where->z) && cells.contains(PoseCellOf(*where));
        });
        const auto now = Clock::now();
        for (const Owed& o : owed)
            if (!o.found)
            {
                const uint64_t key = MeshZones::Key(o.at);
                scene.searchedAt[key] = now + std::chrono::seconds(2);
                ToldUnplaced(key, o.at);
            }
        spdlog::info("PathTracing: the actors of {} glowing meshes looked for in {:.1f} ms: {} found (each lamp is lit as the game "
            "has it: on, off, shot out, flickering)", owed.size(), std::chrono::duration<float, std::milli>(now - start).count(), placed);
    }
}

const void* pt::Lights::ActorOf(const Float4x4& m, bool search, Float4x4& pose)
{
    if (!fields || !scene.level.address)
        return nullptr;
    const Fields& f = *fields;
    const Float3 at{ m.m[3][0], m.m[3][1], m.m[3][2] };
    // Geometry in world space (the level's own, effects) is placed by no actor; many actors stand at the origin
    if (Dot(at, at) < 1.0f)
        return nullptr;
    Float3 axes[3];
    for (int i = 0; i < 3; ++i)
    {
        const Float3 row{ m.m[i][0], m.m[i][1], m.m[i][2] };
        const float length = std::sqrt(Dot(row, row));
        if (!std::isfinite(length) || length < 1e-6f)
            return nullptr;
        axes[i] = { row.x / length, row.y / length, row.z / length };
    }
    const auto same = [&](const Float4x4& actorPose)
    {
        const auto& p = actorPose.m;
        if (DistanceSquared(at, { p[3][0], p[3][1], p[3][2] }) > 1.0f)
            return false;
        for (int i = 0; i < 3; ++i)
            if (Dot(axes[i], { p[i][0], p[i][1], p[i][2] }) < 0.999f)
                return false;
        return true;
    };
    // The actors already found and the level's moving actors, where they stood as the frame began (ReportPlacers)
    const auto [first, last] = scene.moverCells.equal_range(PoseCellOf(at));
    for (auto it = first; it != last; ++it)
    {
        const auto& [actor, actorPose] = scene.moverPoses[it->second];
        if (!same(actorPose))
            continue;
        pose = actorPose;
        if (scene.placers.try_emplace(actor, actorPose).second && scene.moverPlacersLogged++ < 24)
        {
            const char* name = scct::NameAnsi(ue::Reference(actor).name);
            spdlog::info("PathTracing: {} moves and places a mesh at {:.0f} {:.0f} {:.0f}: it moves with it while the game does not draw it",
                name && scct::IsReadable(name, 1) ? name : "an actor", at.x, at.y, at.z);
        }
        return actor;
    }
    const auto places = [&](const void* actor) -> bool
    {
        const auto view = ue::Reference(actor).Open();
        if (!f.InLevel(view, scene.level.address))
            return false;
        const auto actorPose = PoseOf(view, f);
        if (!actorPose || !same(*actorPose))
            return false;
        pose = *actorPose;
        return true;
    };
    if (!search)
        return nullptr;
    // ... or where they stand now: one attached to another (a guard's lamp) is moved while the frame draws, and missed
    // there it was searched for among all actors twice a frame (the penthouse's guards took the capture to 24 ms). Only
    // for a glowing mesh: asked of every draw, reading the actors took the capture to 8 ms.
    for (auto& [actor, actorPose] : scene.placers)
        if (places(actor))
        {
            actorPose = pose;
            return actor;
        }
    // Each place is looked for once a while, and only a few searches a frame
    const auto now = Clock::now();
    const uint64_t key = MeshZones::Key(at);
    if (auto it = scene.searchedAt.find(key); it != scene.searchedAt.end() && now < it->second)
        return nullptr;
    if (scene.searchesThisFrame >= 2)
    {
        if (scene.owed.size() < 4096 && scene.owedKeys.insert(key).second)
            scene.owed.push_back(m);
        return nullptr;
    }
    ++scene.searchesThisFrame;
    const void* found = nullptr;
    ForEachLevelActor(scene.level.address, f.actor, [&](ue::ObjectRef ref) {
        if (!found && places(ref.address))
            found = ref.address;
    }, [&](const void* actor) {
        const auto where = RawRead<Float3>(actor, f.location.offset);
        return !found && where && std::isfinite(where->x + where->y + where->z) && DistanceSquared(at, *where) <= 1.0f;
    });
    if (!found)
    {
        scene.searchedAt[key] = now + std::chrono::seconds(2);
        ToldUnplaced(key, at);
        return nullptr;
    }
    scene.placers[found] = pose;
    ToldGlowPlacer(found, at);
    return found;
}

namespace
{
    // Emissive lighting: glowing surfaces light the scene in place of the game's placed lights and ambient, with the
    // traced light level (the game's own light level goes by its placed lights), which emissive turns on whatever
    // PathTracing.TracedLightLevel says (pt_light_level.cpp). placed by default (disabled 2026-12-11): emissive turns it
    // on. Read at the start of the game (PathTracing_LightingEmissiveAtStart)
    Config::String sPtLightingMode("PathTracing", "LightingMode", "placed");

    bool EmissiveModeChosen()
    {
        std::string v = sPtLightingMode;
        std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        return v == "emissive";
    }
    // Particles (fire, smoke, dust, spray) as lights of it: off by default (a smoke or dust system lights a whole yard flat)
    Config::Value bPtEmissiveParticles("PathTracing", "EmissiveParticles", 0);
    // Glows with no surface of their own (bRenderBase off: light beams, halo cards) as lights of it: off by default, they
    // paint light that is already there
    Config::Value bPtEmissiveGlowCards("PathTracing", "EmissiveGlowCards", 0);
    // The glowing surfaces as lights of the light list (on by default); 0: the picked-point lighting it had before
    Config::Value bPtEmissiveLights("PathTracing", "EmissiveLightList", 1);
    // Test: logs the lamps nearest the camera with what each sends, whenever their count changes
    Config::Value bPtEmissiveLog("PathTracingDev", "LogEmissiveLamps", 0);
    // Sheets the game draws with its glass shaders but no reflection (paper notes, labels) are lit surfaces in it (on by
    // default); 0: glass layers, as without the emissive lighting
    Config::Value bPtEmissiveSheets("PathTracing", "EmissiveLitSheets", 1);

    // What tells whether a lamp's glowing mesh is lit: any actor's bHidden and ObjectState (EObjectState: default, off,
    // damaged), and an EGameplayObjectLight's linked lights (sLinkedLight: its ELight, link type, MakeBase), which
    // flicker while it malfunctions
    struct FixtureFields
    {
        const ue::UClass* actor = FindClass("Engine.Actor");
        const ue::UClass* fixture = FindClass("Echelon.EGameplayObjectLight");
        const ue::UClass* light = FindClass("Echelon.ELight");
        Property hidden = FindProperty(actor, "bHidden", "BoolProperty");
        Property state = FindProperty(actor, "ObjectState", "ByteProperty");
        Property linked = FindProperty(fixture, "LinkedLights", "ArrayProperty");
    };

    struct ArrayHeader
    {
        const void* data;
        int32_t     count, capacity;
    };

    // A flashlight (EFlashLight) and the light the game hangs on it while it shines (its ToggleLight)
    struct FlashlightFields
    {
        const ue::UClass* flashlight = FindClass("Echelon.EFlashLight");
        const ue::UClass* light = FindClass("Engine.Light");
        Property carried = FindProperty(flashlight, "light", "ObjectProperty");
        Property hidden = FindProperty(FindClass("Engine.Actor"), "bHidden", "BoolProperty");
        // A guard's thrown flare, with the light the game hangs on it while it burns
        const ue::UClass* flare = FlareClass();
        Property flareLight = flare ? FindProperty(flare, "FlareLight", "ObjectProperty") : Property{};

        static const ue::UClass* FlareClass()
        {
            for (const char* name : { "EchelonIngredient.EFlare", "Echelon.EFlare", "EchelonGameObject.EFlare" })
                if (const ue::UClass* found = FindClass(name))
                    return found;
            return nullptr;
        }
    };
    // How far ahead of the flashlight's origin its lens is (units): the mesh is a hand long
    constexpr float FlashlightLens = 5.0f;
    std::vector<ue::ObjectRef> flashlightActors;
    const void* flashlightLevel = nullptr;
    Clock::time_point nextFlashlightScan;
    std::vector<pt::Lights::Flashlight> flashlights;

    struct LinkedLight
    {
        const void* light;
        uint32_t    linkType, makeBase;
    };
}

bool pt::Lights::EmissiveLog()
{
    return bPtEmissiveLog != 0;
}

bool pt::Lights::EmissiveSurfaceLights()
{
    return EmissiveLighting() && bPtEmissiveLights != 0;
}

float pt::Lights::FixtureLevel(const void* actor)
{
    if (!actor || !fields || !scene.level.address)
        return 1.0f;
    static const FixtureFields ff;
    static const bool logged = [] {
        spdlog::info("PathTracing: lamps' state from the game: bHidden {}, ObjectState {}, EGameplayObjectLight.LinkedLights {}",
            ff.hidden.mask ? "found" : "missing", ff.state.offset >= 0 ? "found" : "missing",
            ff.linked.offset >= 0 ? "found" : "missing");
        return true;
    }();
    const Fields& f = *fields;
    const auto view = ue::Reference(actor).Open();
    if (view.empty() || !f.InLevel(view, scene.level.address))
        return 0.0f;
    if (ue::ReadBool(view, ff.hidden).value_or(false))
        return 0.0f;
    if (Read<uint8_t>(view, ff.state).value_or(0) != 0)
        return 0.0f;
    float level = 1.0f;
    if (ff.fixture && ff.light && ff.linked.offset >= 0 && ue::IsA(actor, ff.fixture))
    {
        // Its lights that flicker (LT_Flicker, 2) dim it as they dim themselves; the weakest of them, so a lamp of
        // several lights flickers as one
        const auto header = Read<ArrayHeader>(view, ff.linked);
        if (header && header->data && header->count > 0 && header->count <= 16 &&
            scct::IsReadable(header->data, size_t(header->count) * sizeof(LinkedLight)))
        {
            const auto* links = static_cast<const LinkedLight*>(header->data);
            int linked = 0, lit = 0;
            for (int32_t i = 0; i < header->count; ++i)
            {
                if (!links[i].light || !ue::IsA(links[i].light, ff.light))
                    continue;
                const auto lightView = ue::Reference(links[i].light).Open();
                const auto type = Read<uint8_t>(lightView, f.type);
                const auto effect = Read<uint8_t>(lightView, f.effect);
                if (!type || !f.InLevel(lightView, scene.level.address))
                    continue;
                ++linked;
                // Switched off (LT_None) or shot out (bDeadLight): the game's own word on the fixture's state
                if (*type == 0 || ue::ReadBool(lightView, scene.deadLight).value_or(false))
                    continue;
                ++lit;
                if (effect && *type == 2)
                    level = std::min(level, Flicker(lightView, f, *effect));
            }
            // A fixture all of whose lights the game has put out is off (a switch, a shot, a power cut)
            if (linked > 0 && lit == 0)
                return 0.0f;
        }
    }
    return level;
}

std::vector<pt::Lights::FixtureBeam> pt::Lights::FixtureBeams(const void* actor, const std::vector<Light>& placed)
{
    std::vector<FixtureBeam> beams;
    if (!actor || !fields || !scene.level.address || placed.empty() ||
        std::find(scene.movers.begin(), scene.movers.end(), actor) == scene.movers.end())
        return beams;
    static const FixtureFields ff;
    const Fields& f = *fields;
    static const Property physics = FindProperty(f.actor, "Physics", "ByteProperty");
    if (physics.offset < 0 || f.base.offset < 0)
        return beams;
    // It turns: it rotates by itself (EPhysics Rotating, 4), or stands on what does
    bool turns = false;
    const void* link = actor;
    for (int depth = 0; depth < 4 && link && link != scene.level.address && ue::IsA(link, f.actor); ++depth)
    {
        const auto linkView = ue::Reference(link).Open();
        if (Read<uint8_t>(linkView, physics).value_or(0) == 4)
        {
            turns = true;
            break;
        }
        link = Read<const void*>(linkView, f.base).value_or(nullptr);
    }
    if (!turns)
        return beams;
    // Its linked lights, and the lights that stand on it
    std::vector<const void*> own;
    if (ff.fixture && ff.linked.offset >= 0 && ue::IsA(actor, ff.fixture))
    {
        const auto header = Read<ArrayHeader>(ue::Reference(actor).Open(), ff.linked);
        if (header && header->data && header->count > 0 && header->count <= 16 &&
            scct::IsReadable(header->data, size_t(header->count) * sizeof(LinkedLight)))
        {
            const auto* links = static_cast<const LinkedLight*>(header->data);
            for (int32_t i = 0; i < header->count; ++i)
                if (links[i].light)
                    own.push_back(links[i].light);
        }
    }
    for (const Light& light : placed)
    {
        if (light.kind != LightKind::Spot || !light.actor)
            continue;
        if (std::find(own.begin(), own.end(), light.actor) == own.end() &&
            Read<const void*>(ue::Reference(light.actor).Open(), f.base).value_or(nullptr) != actor)
            continue;
        beams.push_back({ light.direction, light.cosInner, light.cosOuter });
    }
    return beams;
}

const std::vector<pt::Lights::Flashlight>& pt::Lights::Flashlights()
{
    flashlights.clear();
    if (!fields || !scene.level.address)
        return flashlights;
    static const FlashlightFields ff;
    static const bool logged = [] {
        spdlog::info("PathTracing: flashlights from the game: EFlashLight {}, its light {}; flares: EFlare {}, its light {}",
            ff.flashlight ? "found" : "missing", ff.carried.offset >= 0 ? "found" : "missing", ff.flare ? "found" : "missing",
            ff.flareLight.offset >= 0 ? "found" : "missing");
        return true;
    }();
    const bool haveFlashlights = ff.flashlight && ff.carried.offset >= 0;
    const bool haveFlares = ff.flare && ff.flareLight.offset >= 0;
    if (!haveFlashlights && !haveFlares)
        return flashlights;
    const Fields& f = *fields;
    const auto now = Clock::now();
    if (flashlightLevel != scene.level.address || now >= nextFlashlightScan)
    {
        flashlightLevel = scene.level.address;
        nextFlashlightScan = now + RefreshInterval;
        flashlightActors.clear();
        if (haveFlashlights)
            ForEachLevelActor(scene.level.address, ff.flashlight, [&](ue::ObjectRef ref) {
                if (f.InLevel(ref.Open(), scene.level.address))
                    flashlightActors.push_back(ref);
            });
        const size_t torches = flashlightActors.size();
        if (haveFlares)
            ForEachLevelActor(scene.level.address, ff.flare, [&](ue::ObjectRef ref) {
                if (f.InLevel(ref.Open(), scene.level.address))
                    flashlightActors.push_back(ref);
            });
        static size_t most = 0, mostFlares = 0;
        if (torches > most || flashlightActors.size() - torches > mostFlares)
        {
            most = std::max(most, torches);
            mostFlares = std::max(mostFlares, flashlightActors.size() - torches);
            spdlog::info("PathTracing: {} flashlights and {} flares in the level", torches, flashlightActors.size() - torches);
        }
    }
    for (const auto& ref : flashlightActors)
    {
        const auto view = ref.Open();
        if (view.empty() || !f.InLevel(view, scene.level.address))
            continue;
        const auto at = Read<Float3>(view, f.location);
        const auto rot = Read<Rotator>(view, f.rotation);
        if (!at || !rot || !std::isfinite(DistanceSquared(*at, {})))
            continue;
        Flashlight light;
        light.actor = ref.address;
        light.flare = haveFlares && ue::IsA(ref.address, ff.flare);
        light.direction = AxesOf(*rot).x;
        light.lens = light.flare ? *at : Float3{ at->x + light.direction.x * FlashlightLens,
            at->y + light.direction.y * FlashlightLens, at->z + light.direction.z * FlashlightLens };
        // It shines while it is shown and the game has its light lit (IsLightOn; a flare's until it has burnt out)
        const auto carried = Read<const void*>(view, light.flare ? ff.flareLight : ff.carried);
        if (!ue::ReadBool(view, ff.hidden).value_or(false) && carried && *carried && ue::IsA(*carried, ff.light))
        {
            const auto lightView = ue::Reference(*carried).Open();
            const auto type = Read<uint8_t>(lightView, f.type);
            light.on = !lightView.empty() && f.InLevel(lightView, scene.level.address) && type && *type != 0 &&
                !ue::ReadBool(lightView, ff.hidden).value_or(false);
        }
        flashlights.push_back(light);
    }
    return flashlights;
}

namespace
{
    // A particle system's actor (Engine.Emitter), its systems (Emitters: ParticleEmitter objects, each with the material
    // its particles are drawn with, whether the game has it disabled and whether it makes new particles for the dead
    // ones), and the actor that spawned it (Owner: a candle)
    struct EmitterFields
    {
        const ue::UClass* actor = FindClass("Engine.Actor");
        const ue::UClass* emitter = FindClass("Engine.Emitter");
        const ue::UClass* system = FindClass("Engine.ParticleEmitter");
        Property systems = FindProperty(emitter, "Emitters", "ArrayProperty");
        Property material = FirstOf({ "Material", "ParticleMaterial", "Texture" });
        Property disabled = FindProperty(system, "Disabled", "BoolProperty");
        Property respawns = FindProperty(system, "RespawnDeadParticles", "BoolProperty");
        Property hidden = FindProperty(actor, "bHidden", "BoolProperty");
        Property owner = FindProperty(actor, "Owner", "ObjectProperty");

        Property FirstOf(std::initializer_list<const char*> names) const
        {
            for (const char* name : names)
                if (const Property found = FindProperty(system, name, "ObjectProperty"); found.offset >= 0)
                    return found;
            return {};
        }
    };
    // The level's emitters as the last scan found them, each with its systems' materials
    struct EmitterActor
    {
        ue::ObjectRef ref;
        std::vector<std::pair<const void*, std::string>> systems;   // the ParticleEmitter and its material's name
    };
    std::vector<EmitterActor> emitterActors;
    const void* emitterLevel = nullptr;
    Clock::time_point nextEmitterScan;
    std::vector<pt::Lights::ParticleSystem> particleSystems;
}

const std::vector<pt::Lights::ParticleSystem>& pt::Lights::ParticleSystems()
{
    particleSystems.clear();
    if (!fields || !scene.level.address)
        return particleSystems;
    static const EmitterFields ef;
    static const bool logged = [] {
        spdlog::info("PathTracing: particle systems from the game: Emitter {}, its Emitters {}, their material {}, Disabled {}, "
            "RespawnDeadParticles {}, an actor's Owner {}", ef.emitter ? "found" : "missing",
            ef.systems.offset >= 0 ? "found" : "missing", ef.material.offset >= 0 ? "found" : "missing",
            ef.disabled.mask ? "found" : "missing", ef.respawns.mask ? "found" : "missing",
            ef.owner.offset >= 0 ? "found" : "missing");
        return true;
    }();
    if (!ef.emitter || !ef.system || ef.systems.offset < 0)
        return particleSystems;
    const Fields& f = *fields;
    const auto now = Clock::now();
    if (emitterLevel != scene.level.address || now >= nextEmitterScan)
    {
        emitterLevel = scene.level.address;
        nextEmitterScan = now + RefreshInterval;
        emitterActors.clear();
        ForEachLevelActor(scene.level.address, ef.emitter, [&](ue::ObjectRef ref) {
            const auto view = ref.Open();
            if (!f.InLevel(view, scene.level.address))
                return;
            EmitterActor actor{ ref, {} };
            const auto header = Read<ArrayHeader>(view, ef.systems);
            if (header && header->data && header->count > 0 && header->count <= 64 &&
                scct::IsReadable(header->data, size_t(header->count) * sizeof(void*)))
                for (int32_t i = 0; i < header->count; ++i)
                {
                    const void* system = static_cast<const void* const*>(header->data)[i];
                    if (!system || !ue::IsA(system, ef.system))
                        continue;
                    static bool listed = false;
                    if (ef.material.offset < 0 && !std::exchange(listed, true))
                    {
                        // Its material is not where it is looked for: what it has, for whoever fixes that
                        std::string names;
                        ue::ForEachProperty(system, [&](std::string_view name, std::string_view kind, Property) {
                            if (kind == "ObjectProperty" || kind == "ClassProperty")
                                names += fmt::format(" {}", name);
                        });
                        spdlog::warn("PathTracing: a particle system's material was not found; its object properties:{}", names);
                    }
                    const auto material = Read<const void*>(ue::Reference(system).Open(), ef.material);
                    actor.systems.emplace_back(system, material && *material ? ActorName(*material) : std::string());
                }
            if (!actor.systems.empty())
                emitterActors.push_back(std::move(actor));
        });
    }
    std::unordered_map<const void*, float> owners;
    for (const auto& actor : emitterActors)
    {
        const auto view = actor.ref.Open();
        // Gone (the game deletes a system it has put out: a blown-out candle's flame) or hidden
        if (view.empty() || !f.InLevel(view, scene.level.address) || ue::ReadBool(view, ef.hidden).value_or(false))
            continue;
        const auto at = Read<Float3>(view, f.location);
        if (!at || !std::isfinite(DistanceSquared(*at, {})))
            continue;
        // What spawned it (a candle, a lamp), where that is one of the level's actors: put out, it is too
        float level = 1.0f;
        if (const auto owner = Read<const void*>(view, ef.owner); owner && *owner && ue::IsA(*owner, ef.actor))
        {
            const auto [it, added] = owners.try_emplace(*owner, 1.0f);
            if (added)
                it->second = FixtureLevel(*owner);
            level = it->second;
        }
        if (level <= 0.0f)
            continue;
        for (const auto& [system, material] : actor.systems)
        {
            const auto systemView = ue::Reference(system).Open();
            if (systemView.empty() || ue::ReadBool(systemView, ef.disabled).value_or(false))
                continue;
            particleSystems.push_back({ actor.ref.address, material, *at, level,
                !ef.respawns.mask || ue::ReadBool(systemView, ef.respawns).value_or(true) });
        }
    }
    return particleSystems;
}

namespace
{
    // The player's controller and pawn, as the last scan found them
    struct PlayerFields
    {
        const ue::UClass* controller = FindClass("Engine.PlayerController");
        const ue::UClass* pawn = FindClass("Engine.Pawn");
        Property pawnOf = FindProperty(FindClass("Engine.Controller"), "Pawn", "ObjectProperty");
    };

    struct Player
    {
        void* controller = nullptr;
        void* pawn = nullptr;
        Float3 at{};
    };

    Player PlayerOf()
    {
        static const PlayerFields pf;
        Player player;
        if (!fields || !pf.controller || !pf.pawn || pf.pawnOf.offset < 0 || !scene.level.address)
            return player;
        for (const auto& ref : scene.cameras)
        {
            if (!ue::IsA(ref.address, pf.controller))
                continue;
            const auto view = ref.Open();
            if (!fields->InLevel(view, scene.level.address))
                continue;
            const auto pawn = Read<const void*>(view, pf.pawnOf);
            if (!pawn || !*pawn || !ue::IsA(*pawn, pf.pawn))
                continue;
            const auto pawnView = ue::Reference(*pawn).Open();
            const auto at = Read<Float3>(pawnView, fields->location);
            if (!at || !fields->InLevel(pawnView, scene.level.address))
                continue;
            player.controller = const_cast<void*>(ref.address);
            player.pawn = const_cast<void*>(*pawn);
            player.at = *at;
            break;
        }
        return player;
    }

    // Sam flies (the ghost cheat) since FlyTo took him somewhere: where he stood before, in which level
    bool flyingPlayer = false;
    Float3 flyingFrom{};
    const void* flyingLevel = nullptr;

    // Actor.SetLocation(vector NewLocation, optional bool NoCheck) returns bool, as the game's script declares it;
    // without the check: Sam flies, what stands there does not matter
    bool MoveActor(void* actor, const Float3& to)
    {
        struct { Float3 to; uint32_t noCheck; uint32_t moved; } parms{ to, 1, 0 };
        const bool called = GameScript::Call(actor, L"SetLocation", &parms);
        const auto now = Read<Float3>(ue::Reference(actor).Open(), fields->location);
        // Where it stands now tells: the return value's other bits are whatever the stack held
        if (called && now && DistanceSquared(*now, to) < 1.0f)
            return true;
        // The game refuses the call for Sam. While he flies (ghost) nothing collides with him and he is in no
        // collision list, so his place can be written: the next step of his flight goes on from there
        if (!flyingPlayer || !now || fields->location.offset < 0)
            return false;
        auto* place = reinterpret_cast<Float3*>(static_cast<uint8_t*>(actor) + fields->location.offset);
        if (!scct::IsReadable(place, sizeof(Float3)))
            return false;
        *place = to;
        return true;
    }
}

bool pt::Lights::FlyingOn()
{
    if (flyingPlayer && flyingLevel != scene.level.address)
        flyingPlayer = false;
    return flyingPlayer;
}

bool pt::Lights::FlyTo(const Float3& target, const Float3& eye)
{
    const Player player = PlayerOf();
    if (!player.controller || !std::isfinite(DistanceSquared(target, {})))
        return false;
    // The camera rides behind Sam and above him, looking the way it looks now: Sam goes a little short of the target
    // on that line and under it, so that the target is ahead of the camera
    Float3 ahead{ player.at.x - eye.x, player.at.y - eye.y, 0.0f };
    const float length = std::sqrt(ahead.x * ahead.x + ahead.y * ahead.y);
    ahead = length > 1.0f ? Float3{ ahead.x / length, ahead.y / length, 0.0f } : Float3{ 1.0f, 0.0f, 0.0f };
    const Float3 at{ target.x - ahead.x * 60.0f, target.y - ahead.y * 60.0f, target.z - 40.0f };
    if (!FlyingOn())
    {
        // Through walls and without falling, as the game's own cheat does it; the camera goes where Sam goes
        if (!GameScript::ConsoleCommand(player.controller, L"ghost"))
            return false;
        flyingPlayer = true;
        flyingFrom = player.at;
        flyingLevel = scene.level.address;
    }
    const bool moved = MoveActor(player.pawn, at);
    spdlog::info("PathTracing: Sam flies to {:.0f} {:.0f} {:.0f}: {}", at.x, at.y, at.z, moved ? "there" : "the game did not move him");
    return moved;
}

bool pt::Lights::FlyBack()
{
    if (!FlyingOn())
        return false;
    const Player player = PlayerOf();
    if (!player.controller)
        return false;
    const bool moved = MoveActor(player.pawn, flyingFrom);
    GameScript::ConsoleCommand(player.controller, L"walk");
    flyingPlayer = false;
    spdlog::info("PathTracing: Sam walks again at {:.0f} {:.0f} {:.0f}{}", flyingFrom.x, flyingFrom.y, flyingFrom.z,
        moved ? "" : " (the game did not move him back)");
    return true;
}

bool pt::Lights::FreezeLevel()
{
    const Player player = PlayerOf();
    return player.controller && GameScript::ConsoleCommand(player.controller, L"PlayersOnly");
}

bool pt::Lights::TestCallFixture(const std::string& name, const wchar_t* function)
{
    for (const auto& [actor, pose] : scene.placers)
    {
        if (ActorName(actor) != name)
            continue;
        // No arguments: zeroes, as many as any function takes
        alignas(8) uint8_t parms[512]{};
        return GameScript::Call(const_cast<void*>(actor), function, parms);
    }
    return false;
}

std::string pt::Lights::ActorName(const void* actor)
{
    if (!actor)
        return {};
    const char* name = scct::NameAnsi(ue::Reference(actor).name);
    return name && scct::IsReadable(name, 1) ? std::string(name) : std::string();
}

bool pt::Lights::EmissiveParticles()
{
    return EmissiveLighting() && bPtEmissiveParticles != 0;
}

bool pt::Lights::EmissiveGlowCards()
{
    return EmissiveLighting() && bPtEmissiveGlowCards != 0;
}

bool pt::Lights::EmissiveSheets()
{
    return EmissiveLighting() && bPtEmissiveSheets != 0;
}

bool PathTracing_LightingEmissive()
{
    return EmissiveModeChosen();
}

bool PathTracing_LightingEmissiveAtStart()
{
    // Read once, by the traced light level's PreInit before anything can change it: the menu writes the ini only
    static const bool chosen = EmissiveModeChosen();
    return chosen;
}

bool PathTracing_SetLightingEmissive(bool on)
{
    auto requested = sPtLightingMode;
    requested.text = on ? "emissive" : "placed";
    if (!Config::Write(requested))
        return false;
    sPtLightingMode.text = requested.text;
    spdlog::info("PathTracing: lighting mode {}, from the next start of the game", sPtLightingMode.text);
    return true;
}

bool pt::Lights::EmissiveLighting()
{
    // The mode the game started with, alone: the renderer never falls back to the placed lights in emissive. The traced
    // light level (its hooks go in at PreInit) only decides what the guards see; when its hooks are missing the game's
    // own light level is used, and the log says so, but the picture stays emissive
    const bool on = PathTracing_LightingEmissiveAtStart();
    static const bool logged = [on] {
        spdlog::info("PathTracing: emissive lighting {} (PathTracing.LightingMode {}, traced light level {})",
            on ? "on: glowing surfaces light the scene, the game's placed lights and ambient are left out" : "off",
            static_cast<const std::string&>(sPtLightingMode), PathTracing_LightLevelRunning() ? "on" : "off");
        if (on && !PathTracing_LightLevelRunning())
            spdlog::warn("PathTracing: emissive lighting without the traced light level (its hooks are not in): the guards "
                "see Sam by the game's own light level");
        return true;
    }();
    return on;
}

namespace
{
    // ---- Level dump, its actors (PathTracingDev.LevelDump, docs/MapRemake.md; the geometry: pt_backend_scene.cpp)
    // Every actor of the level, once per level a while after it starts: its class, name, and every property of its class
    // with its value (static mesh actors, the level's bulk, with their place, mesh and collision only), into
    // plugins\LevelDump\<map>\actors.json. The remake reads the walkable space, the navigation points and what the
    // game's logic stands on from it.
    Config::Value actorDump("PathTracingDev", "LevelDump", 0);
    std::string actorsDumpedMap;
    Clock::time_point actorDumpAt{};

    std::string DumpEscape(std::string_view s)
    {
        std::string out;
        for (const char c : s)
        {
            if (c == '"' || c == '\\')
                out += '\\', out += c;
            else if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7F)
                out += '?';
            else
                out += c;
        }
        return out;
    }

    std::string DumpObjectName(const void* object)
    {
        if (!object)
            return "None";
        const std::string path = Loose::ObjectPath(object);
        if (!path.empty())
            return path;
        const char* name = scct::NameAnsi(ue::Reference(object).name);
        return name && scct::IsReadable(name, 1) ? std::string(name) : std::string("?");
    }

    std::string DumpValue(ue::View view, std::string_view propertyClass, const ue::Property& field)
    {
        const auto raw = [&](void* out, size_t bytes, unsigned element) {
            const uint64_t at = uint64_t(field.offset) + uint64_t(element) * field.elementSize;
            if (field.offset < 0 || at + bytes > view.size())
                return false;
            std::memcpy(out, view.data() + size_t(at), bytes);
            return true;
        };
        const auto one = [&](unsigned element) -> std::string {
            if (propertyClass == "BoolProperty")
            {
                uint32_t word = 0;
                return raw(&word, 4, element) ? ((word & field.mask) ? "true" : "false") : "null";
            }
            if (propertyClass == "FloatProperty")
            {
                float v = 0;
                return raw(&v, 4, element) && std::isfinite(v) ? std::format("{:.6g}", v) : "null";
            }
            if (propertyClass == "IntProperty")
            {
                int32_t v = 0;
                return raw(&v, 4, element) ? std::format("{}", v) : "null";
            }
            if (propertyClass == "ByteProperty")
            {
                uint8_t v = 0;
                return raw(&v, 1, element) ? std::format("{}", v) : "null";
            }
            if (propertyClass == "NameProperty")
            {
                int32_t v = 0;
                if (!raw(&v, 4, element))
                    return "null";
                const char* n = scct::NameAnsi(v);
                return std::format("\"{}\"", n && scct::IsReadable(n, 1) ? DumpEscape(n) : "?");
            }
            if (propertyClass == "ObjectProperty" || propertyClass == "ClassProperty")
            {
                const void* v = nullptr;
                if (!raw(&v, sizeof(v), element))
                    return "null";
                return std::format("\"{}\"", DumpEscape(DumpObjectName(v)));
            }
            if (propertyClass == "ArrayProperty")
            {
                struct { const void* data; int32_t count; int32_t max; } a{};
                return raw(&a, sizeof(a), element) ? std::format("{{\"count\":{}}}", a.count) : "null";
            }
            if (propertyClass == "StructProperty" && field.elementSize <= 64 && field.elementSize % 4 == 0)
            {
                uint32_t words[16]{};
                if (!raw(words, field.elementSize, element))
                    return "null";
                std::string f, i;
                for (unsigned w = 0; w < field.elementSize / 4u; ++w)
                {
                    float x;
                    std::memcpy(&x, &words[w], 4);
                    f += std::format("{}{:.6g}", w ? "," : "", std::isfinite(x) ? x : 0.0f);
                    i += std::format("{}{}", w ? "," : "", static_cast<int32_t>(words[w]));
                }
                const char* sn = field.structure ? scct::NameAnsi(ue::Reference(field.structure).name) : nullptr;
                return std::format("{{\"struct\":\"{}\",\"f\":[{}],\"i\":[{}]}}", sn && scct::IsReadable(sn, 1) ? DumpEscape(sn) : "?", f, i);
            }
            return std::format("\"<{}>\"", DumpEscape(propertyClass));
        };
        if (field.arrayDim <= 1)
            return one(0);
        std::string all = "[";
        for (unsigned e = 0; e < field.arrayDim && e < 64; ++e)
            all += (e ? "," : "") + one(e);
        return all + "]";
    }

    void DumpActors(const void* level)
    {
        const auto* meshActorClass = ue::FindClass("Engine.StaticMeshActor");
        static const std::unordered_set<std::string_view> meshCore = { "Location", "Rotation", "DrawScale", "DrawScale3D",
            "StaticMesh", "CollisionRadius", "CollisionHeight", "bCollideActors", "bBlockActors", "bBlockPlayers",
            "bBlockZeroExtentTraces", "bBlockNonZeroExtentTraces", "bHidden", "bStatic", "bMovable", "Tag", "Group", "Skins",
            "UseSimpleCollision", "bUseSimpleCollision" };
        std::string json = std::format("{{\n\"map\": \"{}\",\n\"actors\": [\n", DumpEscape(pt::LevelSettings::Map()));
        size_t count = 0;
        WalkLevelActors(level, [&](const void* actor, const ue::UClass* type) {
            const ue::ObjectRef ref = ue::Reference(actor);
            const ue::View view = ref.Open();
            if (view.empty())
                return;
            const char* cn = scct::NameAnsi(ue::Reference(type).name);
            const char* an = scct::NameAnsi(ref.name);
            const bool meshActor = meshActorClass && ue::IsA(actor, meshActorClass);
            std::string props;
            ue::ForEachProperty(actor, [&](std::string_view name, std::string_view propertyClass, ue::Property field) {
                if (meshActor && !meshCore.contains(name))
                    return;
                props += std::format("{}\"{}\":{}", props.empty() ? "" : ",", DumpEscape(name), DumpValue(view, propertyClass, field));
            });
            json += std::format("{}{{\"class\":\"{}\",\"name\":\"{}\",\"props\":{{{}}}}}\n", count ? "," : "",
                cn && scct::IsReadable(cn, 1) ? DumpEscape(cn) : "?", an && scct::IsReadable(an, 1) ? DumpEscape(an) : "?", props);
            ++count;
        });
        json += "]\n}\n";
        std::error_code ec;
        const auto dir = sAsiPath / "LevelDump" / pt::LevelSettings::Map();
        std::filesystem::create_directories(dir, ec);
        if (FILE* f = _wfopen((dir / "actors.json").c_str(), L"wb"))
        {
            fwrite(json.data(), 1, json.size(), f);
            fclose(f);
        }
        spdlog::info("PathTracing: level dump: {} actors written to {}", count, (dir / "actors.json").string());
    }
}

void pt::Lights::Collect(const Camera& camera)
{
    static Clock::time_point nextBind;
    scene.searchesThisFrame = 0;
    auto now = Clock::now();
    if (!fields && now >= nextBind)
    {
        nextBind = now + RefreshInterval;
        if (ue::Validate() && !fields.emplace().Ready())
            fields.reset();
    }
    const float scale = lightScale, distanceLimit = lightDistance;
    if (!fields || !camera.valid || !std::isfinite(DistanceSquared(camera.position, {})) ||
        !std::isfinite(scale) || scale <= 0 || !std::isfinite(distanceLimit) || distanceLimit < 0)
    {
        Capture::SetLights({}, {});
        Capture::SetActorPoses({});
        return;
    }
    auto active = CurrentLevel(*fields);
    const bool newLevel = active != scene.level || Capture::Current().levelChanged;
    if (newLevel || now >= scene.nextScan)
        scene.Scan(*fields, active, now);
    ScanMovers(*fields, now);
    // The level dump's actors (PathTracingDev.LevelDump), ten seconds into a level: its spawned actors are there by then
    if (actorDump != 0 && active.address && actorsDumpedMap != pt::LevelSettings::Map())
    {
        if (newLevel || actorDumpAt == Clock::time_point{})
            actorDumpAt = now + std::chrono::seconds(10);
        else if (now >= actorDumpAt)
        {
            actorsDumpedMap = pt::LevelSettings::Map();
            actorDumpAt = {};
            DumpActors(active.address);
        }
    }
    if (newLevel || !scene.meshZones || scene.meshZonesSkip != pt::LevelSettings::Key("TraceSkip").value_or(""))
    {
        scene.meshZonesSkip = pt::LevelSettings::Key("TraceSkip").value_or("");
        scene.meshZones = MapMeshZones(scene, *fields);
    }
    auto lights = Nearest(scene, *fields, camera.position, distanceLimit, scale);
    auto env = CollectEnvironment(scene, *fields, camera.position, scale);
    env.meshZones = scene.meshZones;
    if (!scene.loggedSummary && !lights.empty())
    {
        scene.loggedSummary = true;
        size_t spots = 0, shadowCasters = 0;
        for (const auto& l : lights)
        {
            spots += (l.kind == LightKind::Spot);
            shadowCasters += l.castShadows;
        }
        spdlog::info("PathTracing: collected {} lights ({} spot, {} shadow-casting) from {} emitters; interior={}, ambient=({:.3f},{:.3f},{:.3f}), sky=({:.3f},{:.3f},{:.3f})",
            lights.size(), spots, shadowCasters, scene.emitters.size(), env.interiorZone ? "yes" : "no",
            env.ambient.x, env.ambient.y, env.ambient.z, env.skyHorizon.x, env.skyHorizon.y, env.skyHorizon.z);
    }
    {
        static Float4 loggedFog{ -1, -1, -1, -1 };
        const Float4 fog{ env.fogStart, env.fogEnd, env.fogDensity, env.fogColor.x + env.fogColor.y + env.fogColor.z };
        if (fog.x != loggedFog.x || fog.y != loggedFog.y || fog.z != loggedFog.z || fog.w != loggedFog.w)
        {
            loggedFog = fog;
            spdlog::info("PathTracing: zone fog from {:.0f} to {:.0f}, density {:.3f}, colour ({:.4f},{:.4f},{:.4f})",
                env.fogStart, env.fogEnd, env.fogDensity, env.fogColor.x, env.fogColor.y, env.fogColor.z);
        }
    }
    Capture::SetLights(std::move(lights), env.ambient, env);
    SearchOwed();
    ReportPlacers();
}

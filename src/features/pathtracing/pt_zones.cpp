#include "stdafx.h"
#include "config.hpp"
#include "pt_zones.hpp"
#include "pt_scene.hpp"
#include "pt_level_settings.hpp"
#include "scct_globals.hpp"
#include "ue_reflect.hpp"

#include <format>
#include <map>
#include <set>

// The model's zone table: UE2's UModel holds NumZones and after it FZoneProperties Zones[64] (the zone's actor, the
// zones it joins through portals and the zones it sees, as bit sets). Where the table starts and how long an entry is
// is not known for SCCT's build: the census finds both by the zone actors (every entry up to NumZones holds a ZoneInfo,
// the LevelInfo being one), and the bit sets by their own zone's bit (each zone joins and sees itself). What it found is
// logged once per level.

namespace
{
    // The scene node of the main view (pt_capture.cpp node::)
    constexpr ptrdiff_t NodeModel = 0x220;
    constexpr ptrdiff_t NodeViewZone = 0x228;
    constexpr ptrdiff_t NodeViewOrigin = 0x1CC;
    constexpr ptrdiff_t ModelNumZones = 0x118;

    // Test setting: the model's arrays (pointer, count, room) before the zone count, each with its first values, for
    // finding its BSP (once per level)
    Config::Value bPtZoneProbe("PathTracingDev", "ZoneProbe", 0);
    // Test runs: Sam flies to this zone's ZoneInfo, this high above it, once the level is ready (-1: never)
    Config::Value bPtZoneFly("PathTracingDev", "ZoneFly", -1);
    Config::Value bPtZoneFlyUp("PathTracingDev", "ZoneFlyUp", 0);
    // ...or to this place, "x y z" (world units), ZoneFlyUp above it
    Config::String bPtZoneFlyAt("PathTracingDev", "ZoneFlyAt", "");
    const uint8_t* flownModel = nullptr;
    int flyFrames = 0;

    std::vector<pt::Zones::Zone> zones;
    std::vector<pt::Zones::BspNode> nodes;
    bool named = false;
    const uint8_t* censusModel = nullptr;
    int cameraZone = 0;
    int loggedCameraZone = -1;
    uint32_t generation = 0;

    template<class T>
    bool ReadAt(const uint8_t* base, ptrdiff_t offset, T& out)
    {
        if (!base || !scct::IsReadable(base + offset, sizeof(T)))
            return false;
        std::memcpy(&out, base + offset, sizeof(T));
        return true;
    }

    void Probe(const uint8_t* model)
    {
        std::string list;
        for (ptrdiff_t o = 0x20; o + 12 <= ModelNumZones; o += 4)
        {
            uintptr_t data = 0;
            int num = 0, max = 0;
            if (!ReadAt(model, o, data) || !ReadAt(model, o + 4, num) || !ReadAt(model, o + 8, max))
                continue;
            if (!data || num <= 0 || num > max || max > 4000000 || !scct::IsReadable(reinterpret_cast<const void*>(data), 64))
                continue;
            std::string head;
            for (int k = 0; k < 24; ++k)
            {
                uint32_t v = 0;
                ReadAt(reinterpret_cast<const uint8_t*>(data), k * 4, v);
                float f;
                std::memcpy(&f, &v, 4);
                head += std::abs(f) > 1e-3f && std::abs(f) < 1e7f ? std::format(" {:.3f}", f) : std::format(" #{:X}", v);
            }
            list += std::format("\n    +0x{:X}: {} of {}:{}", o, num, max, head);
        }
        spdlog::info("PtZones probe: the model's arrays:{}", list);
        // Where ZoneInfo actors stand in the model after its arrays
        const ue::UClass* zoneClass = ue::FindClass("Engine.ZoneInfo");
        std::string actors;
        for (ptrdiff_t o = 0x100; o < 0x2000; o += 4)
        {
            const void* p = nullptr;
            if (ReadAt(model, o, p) && p && scct::IsReadable(p, 64) && ue::IsA(p, zoneClass))
                actors += std::format(" +0x{:X}={}", o, pt::Lights::ActorName(p));
        }
        spdlog::info("PtZones probe: zone actors in the model:{}", actors);
        // The arrays whose elements begin with a plane (a unit normal) at a fixed length: BSP nodes
        for (ptrdiff_t o = 0x20; o + 12 <= ModelNumZones; o += 4)
        {
            uintptr_t data = 0;
            int num = 0, max = 0;
            if (!ReadAt(model, o, data) || !ReadAt(model, o + 4, num) || !ReadAt(model, o + 8, max) || !data || num < 64 || num > max || max > 4000000)
                continue;
            const auto* base = reinterpret_cast<const uint8_t*>(data);
            for (ptrdiff_t len = 16; len <= 160; len += 4)
            {
                if (!scct::IsReadable(base, size_t(len) * 64))
                    break;
                bool planes = true;
                for (int i = 0; i < 64 && planes; ++i)
                {
                    float n[3];
                    std::memcpy(n, base + i * len, sizeof(n));
                    const float l = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
                    planes = std::abs(l - 1.0f) < 1e-3f;
                }
                if (planes)
                {
                    std::string first;
                    for (int k = 0; k < 2 * len / 4; ++k)
                    {
                        uint32_t v = 0;
                        ReadAt(base, k * 4, v);
                        float f;
                        std::memcpy(&f, &v, 4);
                        first += std::abs(f) > 1e-3f && std::abs(f) < 1e7f ? std::format(" {:.3f}", f) : std::format(" #{:X}", v);
                    }
                    spdlog::info("PtZones probe: +0x{:X} holds planes every {} bytes; its first two:{}", o, len, first);
                }
            }
        }
    }

    // The model's BSP nodes (found with PathTracingDev.ZoneProbe on 01_Lighthouse, 2026-12-13): an array at +0x58 (data,
    // count, room), 128 bytes a node: its plane (x y z w, a point p in front where dot(xyz, p) > w) at +0, the child
    // behind it at +40 and in front at +44 (-1: none), the zone behind and in front of it as bytes at +92 and +93
    constexpr ptrdiff_t ModelNodes = 0x58;
    constexpr ptrdiff_t NodeSize = 128, NodeBack = 40, NodeFront = 44, NodeZones = 92;

    bool ReadNodes(const uint8_t* model, int count)
    {
        nodes.clear();
        uintptr_t data = 0;
        int num = 0, max = 0;
        if (!ReadAt(model, ModelNodes, data) || !ReadAt(model, ModelNodes + 4, num) || !ReadAt(model, ModelNodes + 8, max) ||
            !data || num <= 0 || num > max || !scct::IsReadable(reinterpret_cast<const void*>(data), size_t(num) * NodeSize))
        {
            spdlog::warn("PtZones: the model's BSP nodes could not be read ({} of {})", num, max);
            return false;
        }
        const auto* base = reinterpret_cast<const uint8_t*>(data);
        nodes.resize(size_t(num));
        for (int i = 0; i < num; ++i)
        {
            const uint8_t* n = base + size_t(i) * NodeSize;
            pt::Zones::BspNode& node = nodes[size_t(i)];
            std::memcpy(node.plane, n, sizeof(node.plane));
            std::memcpy(&node.back, n + NodeBack, 4);
            std::memcpy(&node.front, n + NodeFront, 4);
            node.zone[0] = n[NodeZones];
            node.zone[1] = n[NodeZones + 1];
            const float l = node.plane[0] * node.plane[0] + node.plane[1] * node.plane[1] + node.plane[2] * node.plane[2];
            if (std::abs(l - 1.0f) > 1e-3f || node.back < -1 || node.back >= num || node.front < -1 || node.front >= num ||
                node.zone[0] >= count || node.zone[1] >= count)
            {
                spdlog::warn("PtZones: BSP node {} of {} is not as expected (normal length {:.4f}, children {} {}, zones {} {}): "
                    "no zone by place", i, num, std::sqrt(l), node.back, node.front, node.zone[0], node.zone[1]);
                nodes.clear();
                return false;
            }
        }
        return true;
    }

    // The model's surfaces (an array at +0x98, ZoneProbe 2026-12-13): a node's surface index at +36; a surface's
    // material at +0, its flags at +4, its plane at +44; its size is found as the length at which every surface's plane
    // is a unit normal. A zone portal's surface has UE2's PF_Portal flag: the zones on its two sides join there
    constexpr ptrdiff_t ModelSurfs = 0x98, NodeSurf = 36, SurfFlags = 4, SurfPlane = 44;
    constexpr uint32_t PolyPortal = 0x04000000;
    std::vector<std::pair<uint8_t, uint8_t>> portals;
    bool joinedSeeded = false;

    void ReadPortals(const uint8_t* model, int count)
    {
        portals.clear();
        uintptr_t data = 0, nodeData = 0;
        int num = 0, max = 0, nodeNum = 0;
        if (nodes.empty() || !ReadAt(model, ModelSurfs, data) || !ReadAt(model, ModelSurfs + 4, num) || !ReadAt(model, ModelSurfs + 8, max) ||
            !data || num <= 0 || num > max || !ReadAt(model, ModelNodes, nodeData) || !ReadAt(model, ModelNodes + 4, nodeNum))
        {
            spdlog::warn("PtZones: the model's surfaces could not be read ({} of {}): no portals", num, max);
            return;
        }
        const auto* base = reinterpret_cast<const uint8_t*>(data);
        ptrdiff_t size = 0;
        const int check = std::min(num, 64);
        for (ptrdiff_t len = 48; len <= 256 && !size; len += 4)
        {
            if (!scct::IsReadable(base, size_t(len) * check))
                break;
            bool planes = true;
            for (int i = 0; i < check && planes; ++i)
            {
                float n[3];
                std::memcpy(n, base + i * len + SurfPlane, sizeof(n));
                planes = std::abs(n[0] * n[0] + n[1] * n[1] + n[2] * n[2] - 1.0f) < 1e-3f;
            }
            if (planes)
                size = len;
        }
        if (!size || !scct::IsReadable(base, size_t(size) * num))
        {
            spdlog::warn("PtZones: the model's surfaces are not as expected (no length with a plane at +{}): no portals", SurfPlane);
            return;
        }
        const auto* nodeBase = reinterpret_cast<const uint8_t*>(nodeData);
        std::set<std::pair<uint8_t, uint8_t>> pairs;
        int portalNodes = 0;
        for (int i = 0; i < nodeNum && i < static_cast<int>(nodes.size()); ++i)
        {
            int surf = -1;
            std::memcpy(&surf, nodeBase + size_t(i) * NodeSize + NodeSurf, 4);
            if (surf < 0 || surf >= num)
                continue;
            uint32_t flags = 0;
            std::memcpy(&flags, base + size_t(surf) * size + SurfFlags, 4);
            if (!(flags & PolyPortal))
                continue;
            ++portalNodes;
            const uint8_t a = nodes[size_t(i)].zone[0], b = nodes[size_t(i)].zone[1];
            if (a != b && a < count && b < count)
                pairs.insert({ std::min(a, b), std::max(a, b) });
        }
        portals.assign(pairs.begin(), pairs.end());
        spdlog::info("PtZones: {} surfaces of {} bytes, {} portal nodes joining {} pairs of zones", num, size, portalNodes, portals.size());
    }

    // The zones a portal path joins to this one (the camera's zone at the level's start): the level as played. The
    // others (the sky zone, the OPSAT's) are drawn by views of their own
    void Join(int from)
    {
        for (auto& z : zones)
            z.joined = false;
        if (from < 0 || from >= static_cast<int>(zones.size()) || portals.empty())
        {
            for (auto& z : zones)
                z.joined = true;
            return;
        }
        // Zone 0 is no place: what the BSP has outside every zone. Meshes whose anchor sits in the solid (grass,
        // junk on the ground) report it, so it stays in
        zones[0].joined = true;
        std::vector<int> open{ from };
        zones[size_t(from)].joined = true;
        while (!open.empty())
        {
            const int at = open.back();
            open.pop_back();
            for (const auto& [a, b] : portals)
            {
                const int other = a == at ? b : b == at ? a : -1;
                if (other >= 0 && !zones[size_t(other)].joined)
                {
                    zones[size_t(other)].joined = true;
                    open.push_back(other);
                }
            }
        }
        std::string list;
        int apart = 0;
        for (const auto& z : zones)
            if (!z.joined)
            {
                ++apart;
                list += std::format("\n    {:2} {}{}", z.number, z.key, z.placed ? std::format(" at {:.0f} {:.0f} {:.0f}", z.at.x, z.at.y, z.at.z) : std::string());
            }
        std::string pairs;
        for (const auto& [a, b] : portals)
            pairs += std::format(" {}-{}", a, b);
        spdlog::info("PtZones: from zone {}, {} zones joined by portals, {} apart:{}\n    portals:{}", from, zones.size() - apart, apart, list, pairs);
        ++generation;
    }

    void Census(const uint8_t* model)
    {
        if (bPtZoneProbe != 0)
            Probe(model);
        zones.clear();
        nodes.clear();
        named = false;
        ++generation;
        int count = 0;
        // SCCT's levels have more than UE2's 64 (the bank 56, Hokkaido 80); a node holds its zones as bytes
        if (!ReadAt(model, ModelNumZones, count) || count < 1 || count > 256)
        {
            spdlog::warn("PtZones: the model's zone count could not be read ({}): no zones, no zone keys", count);
            return;
        }
        zones.resize(size_t(count));
        for (int i = 0; i < count; ++i)
            zones[size_t(i)].number = i;
        ReadNodes(model, count);
        spdlog::info("PtZones: {} zones, {} BSP nodes", count, nodes.size());
        ReadPortals(model, count);
        joinedSeeded = false;
    }

    // The zones' actors and keys, once the level's actors can be read (pt_lights.cpp)
    void Name()
    {
        if (named || zones.empty() || !pt::Lights::LevelInfo())
            return;
        named = true;
        const void* levelInfo = pt::Lights::LevelInfo();
        for (auto& z : zones)
        {
            z.actor = levelInfo;
            z.interior = false;
        }
        std::map<int, int> claims;
        for (const auto& a : pt::Lights::ZoneActors())
        {
            if (a.number <= 0 || a.number >= static_cast<int>(zones.size()))
                continue;
            if (++claims[a.number] == 1)
            {
                zones[size_t(a.number)].actor = a.actor;
                zones[size_t(a.number)].interior = a.interior;
                zones[size_t(a.number)].placed = true;
                zones[size_t(a.number)].at = a.at;
            }
        }
        std::map<std::string, int> names;
        for (auto& z : zones)
        {
            z.actorName = pt::Lights::ActorName(z.actor);
            ++names[z.actorName];
        }
        // Its ini key: its ZoneInfo's name where that actor is its alone, else its number (the zones the level placed
        // no ZoneInfo in all report the LevelInfo; a zone two ZoneInfos stand in goes by its number too)
        std::string list;
        int byName = 0;
        for (auto& z : zones)
        {
            const bool own = !z.actorName.empty() && names[z.actorName] == 1 && z.actor != levelInfo && claims[z.number] == 1;
            z.key = own ? z.actorName : std::format("Zone{}", z.number);
            byName += own;
            list += std::format("\n    {:2} {}{}{}{}", z.number, z.key, own ? "" : std::format(" ({})", z.actorName.empty() ? "no actor" : z.actorName),
                z.interior ? ", interior" : "", z.placed ? std::format(", at {:.0f} {:.0f} {:.0f}", z.at.x, z.at.y, z.at.z) : std::string());
        }
        spdlog::info("PtZones: map {}: {} zones, {} by their own ZoneInfo's name, {} by number:{}", pt::LevelSettings::Map(),
            zones.size(), byName, zones.size() - byName, list);
        ++generation;
    }
}

int pt::Zones::At(const Float3& p)
{
    if (nodes.empty())
        return -1;
    int node = 0, parent = 0;
    bool front = false;
    for (size_t steps = 0; node >= 0 && steps < nodes.size(); ++steps)
    {
        const BspNode& n = nodes[size_t(node)];
        parent = node;
        front = n.plane[0] * p.x + n.plane[1] * p.y + n.plane[2] * p.z > n.plane[3];
        node = front ? n.front : n.back;
    }
    return nodes[size_t(parent)].zone[front ? 1 : 0];
}

const std::vector<pt::Zones::BspNode>& pt::Zones::Nodes()
{
    return nodes;
}

void pt::Zones::OnMainView(const uint8_t* sceneNode)
{
    const uint8_t* model = nullptr;
    if (!ReadAt(sceneNode, NodeModel, model) || !model)
        return;
    if (model != censusModel)
    {
        censusModel = model;
        loggedCameraZone = -1;
        Census(model);
    }
    Name();
    // The camera's zone by the BSP at the view's origin. The view zone the scene node holds before the game draws is
    // not the camera's on every frame (0 on most, 2026-12-13): only where the BSP could not be read
    Float3 origin{};
    ReadAt(sceneNode, NodeViewOrigin, origin);
    int zone = At(origin);
    if (zone < 0)
        ReadAt(sceneNode, NodeViewZone, zone);
    cameraZone = zone >= 0 && zone < static_cast<int>(zones.size()) ? zone : 0;
    if (named && !joinedSeeded)
    {
        joinedSeeded = true;
        Join(cameraZone);
    }
    const std::string& flyAt = bPtZoneFlyAt;
    if ((bPtZoneFly >= 0 || !flyAt.empty()) && named && flownModel != model && ++flyFrames > 60)
    {
        Float3 place{};
        Zone at{};
        if (!flyAt.empty() && std::sscanf(flyAt.c_str(), "%f %f %f", &place.x, &place.y, &place.z) == 3)
        {
            at.placed = true;
            at.at = place;
        }
        const Zone* target = at.placed ? &at : Find(bPtZoneFly);
        if (!target || !target->placed)
        {
            flownModel = model;
            spdlog::warn("PtZones: ZoneFly: zone {} has no ZoneInfo of its own to fly to (ZoneFlyAt: \"{}\")", static_cast<int>(bPtZoneFly), flyAt);
        }
        else
        {
            const Float3 to{ target->at.x, target->at.y, target->at.z + static_cast<float>(bPtZoneFlyUp) };
            if (pt::Lights::FlyTo(to, origin))
                flownModel = model;
        }
    }
    if (cameraZone != loggedCameraZone && named)
    {
        loggedCameraZone = cameraZone;
        const Zone* z = Find(cameraZone);
        spdlog::info("PtZones: the camera is in zone {} ({}) at {:.0f} {:.0f} {:.0f}", cameraZone, z ? z->key : std::string("?"),
            origin.x, origin.y, origin.z);
    }
}

const std::vector<pt::Zones::Zone>& pt::Zones::All()
{
    return zones;
}

int pt::Zones::Camera()
{
    return cameraZone;
}

const pt::Zones::Zone* pt::Zones::Find(int number)
{
    return number >= 0 && number < static_cast<int>(zones.size()) ? &zones[number] : nullptr;
}

uint32_t pt::Zones::Generation()
{
    return generation;
}

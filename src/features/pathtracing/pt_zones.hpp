#pragma once

#include "pt_scene.hpp"

#include <cstdint>
#include <string>
#include <vector>

// The level's BSP zones: their number (the model's zone count), the ZoneInfo actor that stands in each (the LevelInfo
// where the level placed none) and the name an ini key goes by, the zone the camera is in (the main view's view zone),
// and the zone of any point (the model's BSP). Read once per level, at the main view's first frame of it
// (pt_capture.cpp RenderLevel).
namespace pt::Zones
{
    struct Zone
    {
        int         number = 0;
        const void* actor = nullptr;   // its ZoneInfo (the LevelInfo where the level placed none)
        std::string actorName;
        std::string key;               // what its ini keys go by after the '@' (Key)
        bool        interior = false;  // ZoneInfo.InteriorZone
        bool        placed = false;    // its own ZoneInfo stands in it, at
        Float3      at{};
        // A portal path joins it to the zone the camera was in at the level's start: a zone of the level as played.
        // Not joined: a zone the game shows through a view of its own (the sky zone, the OPSAT's). All joined where
        // the portals could not be read
        bool        joined = true;
    };

    // Each frame of the main view, before the game draws it: the camera's zone and, at a new model, the census
    void OnMainView(const uint8_t* sceneNode);
    // The level's zones (empty until the census ran; keys and actors empty until the level's actors were read)
    const std::vector<Zone>& All();
    // The camera's zone number, 0 when not known
    int Camera();
    const Zone* Find(int number);
    // Goes up whenever the census is taken again (a new level) or its zones are named
    uint32_t Generation();
    // The zone a point of the level is in, by the model's BSP (as the engine finds an actor's): -1 where the BSP could
    // not be read
    int At(const Float3& p);
    // The model's BSP, as At walks it: a node's plane (a point is in front where dot(xyz, p) > w), its children (-1:
    // none), the zone behind and in front of it
    struct BspNode
    {
        float   plane[4];
        int32_t back, front;
        uint8_t zone[2];
    };
    const std::vector<BspNode>& Nodes();
}

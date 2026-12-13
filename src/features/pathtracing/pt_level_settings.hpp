#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// The path tracer's values per level: plugins\EnhancedSCCT_PathTracing.ini, a section per map (its package name,
// e.g. [01_Lighthouse]) over [Default]. The file is read again when it changes, so a level can be tuned while it runs.
namespace pt::LevelSettings
{
    // At a level change: its map
    void SetMap(std::string map);
    const std::string& Map();
    // Once a frame: notices a change to the file (every 30 frames)
    void Poll();
    // Goes up at each map change and each change to the file: a reader reads its keys again when it differs
    uint32_t Generation();
    bool Exists();
    // A key's text: the map's section (the editor's unsaved value of it first), then [Default]
    std::optional<std::string> Key(const char* key);
    std::optional<float> Float(const char* key);
    // Every key beginning with prefix (case ignored), the rest of its name (lower case) and its text: the map's section
    // (its unsaved values first; one taken out there is left out) over [Default]
    std::vector<std::pair<std::string, std::string>> KeysWith(std::string_view prefix);
    // A zone's own value of a key in the map's section (key@zone, its unsaved value first), nothing where the level gives
    // the zone none: a reader falls back to Key
    std::optional<std::string> ZoneKey(const char* key, const std::string& zone);
    std::optional<float> ZoneFloat(const char* key, const std::string& zone);
    // Where a key's value comes from, for the editor: the map's section alone (its unsaved value first), [Default] alone
    std::optional<std::string> OwnKey(const std::string& key);
    std::optional<std::string> DefaultKey(const std::string& key);

    // The editor's values, not yet in the file: a key of the map's section (as written: FogDensity, FogDensity@EZoneInfo4)
    // and its text, or nothing to take the key out. They stand over the file's until saved or the map changes
    void SetUnsaved(const std::string& key, std::optional<std::string> value);
    bool HasUnsaved();
    bool IsUnsaved(const std::string& key);
    // Writes them into the map's section (WriteSection); false where it could not
    bool SaveUnsaved();
    // Goes up with each unsaved change (and when they are saved): a reader of edited keys reads them again
    uint32_t UnsavedGeneration();

    // Writes keys into the map's section of the file: a key's line is replaced where it stands, a new one goes after the
    // section's last line, a key without a value has its line taken out; every other line stays as it is, a map without
    // a section gets one at the end. Written beside the file, then put in its place. False where it could not; written
    // and removed count the lines
    bool WriteSection(const std::vector<std::pair<std::string, std::optional<std::string>>>& keys, size_t& written, size_t& removed);
    // How much of the sky's light a diffuse bounce gathers (SkyLight), 0..1
    float SkyLight();
    // The emissive lighting (PathTracing.LightingMode): the light of the glowing surfaces, times
    // (EmissiveScale, 10 when not given)
    float EmissiveScale();
    // The depth the relief's shadows on itself are cast as (ReliefShadowDepth, as ReliefDepth: 1 when not given; 0: as
    // deep as the relief): the relief made ReliefDepth deep shadows itself as relief this deep would
    float ReliefShadowDepth();
}

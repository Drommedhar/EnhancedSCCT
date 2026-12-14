#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "pt_level_settings.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <unordered_map>
#include <unordered_set>

namespace
{
    std::string map;
    // The map's own section: [<map>] or, while the map remake is on ([MapRemake] Enabled, docs/MapRemake.md), the remake's
    // [<map>.Remake], whose keys stand over the map's (the remake's content, materials and look); the editor writes here
    Config::Value bMapRemakeOn("MapRemake", "Enabled", false);
    std::string section;
    uint32_t generation = 1;
    // The file as last seen: a change to it counts as a new generation
    std::filesystem::file_time_type seenTime{};
    uint32_t framesSinceCheck = 0;

    // The editor's unsaved keys of the map's section, by the key in lower case: as written, and the text (none: taken out)
    std::map<std::string, std::pair<std::string, std::optional<std::string>>> unsaved;
    uint32_t unsavedGeneration = 1;

    float skyLight = 1.0f;
    uint32_t skyGeneration = 0;
    float emissiveScale = 1.0f;
    uint32_t emissiveGeneration = 0;
    float reliefShadowDepth = 1.0f;
    uint32_t reliefShadowGeneration = 0;

    std::filesystem::path File()
    {
        return sAsiPath / "EnhancedSCCT_PathTracing.ini";
    }

    std::string Lower(std::string_view text)
    {
        std::string out(text);
        for (char& c : out)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    std::string_view Trim(std::string_view text)
    {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
            text.remove_prefix(1);
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r'))
            text.remove_suffix(1);
        return text;
    }

    // The file, read once a generation: each section's keys (lower case) and their text, the first of a section's name and
    // the first line of a key in it standing, as the Windows profile functions read it
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> fileKeys;
    uint32_t fileKeysGeneration = 0;

    void ReadFile()
    {
        fileKeysGeneration = generation;
        fileKeys.clear();
        std::ifstream in(File(), std::ios::binary);
        std::string line, section;
        bool skip = false;
        std::unordered_set<std::string> seen;
        while (std::getline(in, line))
        {
            const auto text = Trim(line);
            if (text.empty() || text.front() == ';' || text.front() == '#')
                continue;
            if (text.front() == '[')
            {
                const auto end = text.find(']');
                section = Lower(Trim(text.substr(1, end == std::string_view::npos ? text.size() - 1 : end - 1)));
                skip = !seen.insert(section).second;
                continue;
            }
            const auto eq = text.find('=');
            if (skip || eq == std::string_view::npos)
                continue;
            auto value = Trim(text.substr(eq + 1));
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            fileKeys[section].try_emplace(Lower(Trim(text.substr(0, eq))), std::string(value));
        }
    }

    std::optional<std::string> FileKey(const char* section, const char* key)
    {
        if (!*section)
            return std::nullopt;
        if (fileKeysGeneration != generation)
            ReadFile();
        const auto s = fileKeys.find(Lower(section));
        if (s == fileKeys.end())
            return std::nullopt;
        const auto k = s->second.find(Lower(key));
        return k == s->second.end() ? std::nullopt : std::optional(k->second);
    }

    // The unsaved value of a key of the map's section: found (with its text, or none where it is taken out) or not
    const std::pair<std::string, std::optional<std::string>>* Unsaved(const std::string& key)
    {
        const auto it = unsaved.find(Lower(key));
        return it == unsaved.end() ? nullptr : &it->second;
    }

    std::optional<float> Number(const std::optional<std::string>& text, const char* key)
    {
        if (!text)
            return std::nullopt;
        char* end = nullptr;
        const float value = std::strtof(text->c_str(), &end);
        if (end == text->c_str() || !std::isfinite(value))
        {
            spdlog::warn("PtLevelSettings: [{}] {} = {} is not a number", map, key, *text);
            return std::nullopt;
        }
        return value;
    }

    std::filesystem::file_time_type WriteTime()
    {
        std::error_code ec;
        const auto t = std::filesystem::last_write_time(File(), ec);
        return ec ? std::filesystem::file_time_type{} : t;
    }
}

void pt::LevelSettings::SetMap(std::string name)
{
    if (!unsaved.empty() && name != map)
    {
        spdlog::warn("PtLevelSettings: {} unsaved values of [{}] dropped at the map change", unsaved.size(), map);
        unsaved.clear();
        ++unsavedGeneration;
    }
    map = std::move(name);
    section = map.empty() || !bMapRemakeOn ? map : map + ".Remake";
    seenTime = WriteTime();
    ++generation;
    spdlog::info("PtLevelSettings: map {}, {} {}{}", map.empty() ? "?" : map, File().string(), Exists() ? "read" : "not found",
        section != map ? fmt::format(", the remake's [{}] over [{}]", section, map) : std::string());
}

const std::string& pt::LevelSettings::Map()
{
    return map;
}

void pt::LevelSettings::Poll()
{
    if (++framesSinceCheck < 30)
        return;
    framesSinceCheck = 0;
    if (const auto t = WriteTime(); t != seenTime)
    {
        seenTime = t;
        ++generation;
        spdlog::info("PtLevelSettings: {} changed, read again", File().string());
    }
}

uint32_t pt::LevelSettings::Generation()
{
    return generation;
}

bool pt::LevelSettings::Exists()
{
    std::error_code ec;
    return std::filesystem::exists(File(), ec);
}

std::optional<std::string> pt::LevelSettings::Key(const char* key)
{
    if (const auto* edit = Unsaved(key))
        return edit->second ? edit->second : FileKey("Default", key);
    if (section != map)
        if (auto text = FileKey(section.c_str(), key))
            return text;
    if (auto text = FileKey(map.c_str(), key))
        return text;
    return FileKey("Default", key);
}

std::vector<std::pair<std::string, std::string>> pt::LevelSettings::KeysWith(std::string_view prefix)
{
    if (fileKeysGeneration != generation)
        ReadFile();
    const std::string lowPrefix = Lower(prefix);
    std::map<std::string, std::optional<std::string>> found;
    for (const std::string& name : { std::string("default"), map, section })
    {
        if (name.empty() || (&name == &section && section == map))
            continue;
        const auto s = fileKeys.find(Lower(name));
        if (s == fileKeys.end())
            continue;
        for (const auto& [key, text] : s->second)
            if (key.size() > lowPrefix.size() && key.starts_with(lowPrefix))
                found[key.substr(lowPrefix.size())] = text;
    }
    for (const auto& [key, edit] : unsaved)
        if (key.size() > lowPrefix.size() && key.starts_with(lowPrefix))
            found[key.substr(lowPrefix.size())] = edit.second;
    std::vector<std::pair<std::string, std::string>> out;
    for (auto& [key, text] : found)
        if (text)
            out.emplace_back(key, std::move(*text));
    return out;
}

std::optional<float> pt::LevelSettings::Float(const char* key)
{
    return Number(Key(key), key);
}

std::optional<std::string> pt::LevelSettings::ZoneKey(const char* key, const std::string& zone)
{
    if (zone.empty())
        return std::nullopt;
    const std::string name = std::string(key) + "@" + zone;
    if (const auto* edit = Unsaved(name))
        return edit->second;
    if (section != map)
        if (auto text = FileKey(section.c_str(), name.c_str()))
            return text;
    return FileKey(map.c_str(), name.c_str());
}

std::optional<float> pt::LevelSettings::ZoneFloat(const char* key, const std::string& zone)
{
    return Number(ZoneKey(key, zone), key);
}

std::optional<std::string> pt::LevelSettings::OwnKey(const std::string& key)
{
    if (const auto* edit = Unsaved(key))
        return edit->second;
    if (section != map)
        if (auto text = FileKey(section.c_str(), key.c_str()))
            return text;
    return FileKey(map.c_str(), key.c_str());
}

std::optional<std::string> pt::LevelSettings::DefaultKey(const std::string& key)
{
    return FileKey("Default", key.c_str());
}

void pt::LevelSettings::SetUnsaved(const std::string& key, std::optional<std::string> value)
{
    unsaved.insert_or_assign(Lower(key), std::pair{ key, std::move(value) });
    ++unsavedGeneration;
}

bool pt::LevelSettings::HasUnsaved()
{
    return !unsaved.empty();
}

bool pt::LevelSettings::IsUnsaved(const std::string& key)
{
    return Unsaved(key) != nullptr;
}

uint32_t pt::LevelSettings::UnsavedGeneration()
{
    return unsavedGeneration;
}

bool pt::LevelSettings::SaveUnsaved()
{
    if (unsaved.empty())
        return true;
    std::vector<std::pair<std::string, std::optional<std::string>>> keys;
    for (const auto& [lower, edit] : unsaved)
        keys.push_back(edit);
    size_t written = 0, removed = 0;
    if (!WriteSection(keys, written, removed))
        return false;
    spdlog::info("PtLevelSettings: [{}]: {} values written, {} taken out", section, written, removed);
    unsaved.clear();
    ++unsavedGeneration;
    return true;
}

bool pt::LevelSettings::WriteSection(const std::vector<std::pair<std::string, std::optional<std::string>>>& keys, size_t& written,
    size_t& removed)
{
    written = removed = 0;
    if (map.empty())
    {
        spdlog::warn("PtLevelSettings: no map known, nothing saved");
        return false;
    }
    std::vector<std::string> lines;
    std::string newline = "\r\n";
    {
        std::ifstream in(File(), std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!text.empty() && text.find("\r\n") == std::string::npos)
            newline = "\n";
        size_t at = 0;
        while (at < text.size())
        {
            size_t end = text.find('\n', at);
            if (end == std::string::npos)
                end = text.size();
            std::string line = text.substr(at, end - at);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            lines.push_back(std::move(line));
            at = end + 1;
        }
    }
    // The map's own section (the remake's while it is on): its header's line, and the line after its last one that holds
    // anything
    const std::string wanted = Lower(section);
    size_t header = lines.size(), last = lines.size();
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const auto line = Trim(lines[i]);
        if (line.empty() || line.front() != '[')
        {
            if (header != lines.size() && !line.empty())
                last = i + 1;
            continue;
        }
        if (header != lines.size())
            break;
        const auto end = line.find(']');
        if (end != std::string_view::npos && Lower(Trim(line.substr(1, end - 1))) == wanted)
        {
            header = i;
            last = i + 1;
        }
    }
    if (header == lines.size())
    {
        while (!lines.empty() && Trim(lines.back()).empty())
            lines.pop_back();
        lines.push_back("");
        lines.push_back("[" + section + "]");
        header = lines.size() - 1;
        last = lines.size();
    }
    for (const auto& [key, value] : keys)
    {
        const std::string wantedKey = Lower(key);
        size_t found = lines.size();
        for (size_t i = header + 1; i < last; ++i)
        {
            const auto line = Trim(lines[i]);
            const auto eq = line.find('=');
            if (line.empty() || line.front() == ';' || eq == std::string_view::npos)
                continue;
            if (Lower(Trim(line.substr(0, eq))) == wantedKey)
            {
                found = i;
                break;
            }
        }
        if (value)
        {
            const std::string text = key + " = " + *value;
            if (found != lines.size())
                lines[found] = text;
            else
            {
                lines.insert(lines.begin() + static_cast<ptrdiff_t>(last), text);
                ++last;
            }
            ++written;
        }
        else if (found != lines.size())
        {
            lines.erase(lines.begin() + static_cast<ptrdiff_t>(found));
            --last;
            ++removed;
        }
    }
    std::string out;
    for (const auto& line : lines)
        out += line + newline;
    const auto file = File();
    auto temp = file;
    temp += ".tmp";
    {
        std::ofstream o(temp, std::ios::binary | std::ios::trunc);
        o.write(out.data(), static_cast<std::streamsize>(out.size()));
        if (!o)
        {
            spdlog::warn("PtLevelSettings: {} could not be written", temp.string());
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp, file, ec);
    if (ec)
    {
        spdlog::warn("PtLevelSettings: {} could not be replaced: {}", file.string(), ec.message());
        std::filesystem::remove(temp, ec);
        return false;
    }
    // Its readers read it again now, not at the next look at the file
    seenTime = WriteTime();
    ++generation;
    return true;
}

float pt::LevelSettings::EmissiveScale()
{
    if (emissiveGeneration != generation)
    {
        emissiveGeneration = generation;
        const auto v = Float("EmissiveScale");
        emissiveScale = v ? std::max(*v, 0.0f) : 10.0f;
        spdlog::info("PtLevelSettings: map {}: glowing surfaces' light x{}", map.empty() ? "?" : map, emissiveScale);
    }
    return emissiveScale;
}

float pt::LevelSettings::ReliefShadowDepth()
{
    if (reliefShadowGeneration != generation)
    {
        reliefShadowGeneration = generation;
        const auto v = Float("ReliefShadowDepth");
        reliefShadowDepth = v ? (*v <= 0.0f ? 0.0f : std::clamp(*v, 0.1f, 10.0f)) : 1.0f;
        spdlog::info("PtLevelSettings: map {}: relief's shadows as deep as relief {}", map.empty() ? "?" : map,
            reliefShadowDepth > 0.0f ? fmt::format("{:.2f}", reliefShadowDepth) : std::string("as made"));
    }
    return reliefShadowDepth;
}

float pt::LevelSettings::SkyLight()
{
    if (skyGeneration != generation)
    {
        skyGeneration = generation;
        const auto v = Float("SkyLight");
        skyLight = v ? std::clamp(*v, 0.0f, 1.0f) : 1.0f;
        spdlog::info("PtLevelSettings: map {}: sky light x{}", map.empty() ? "?" : map, skyLight);
    }
    return skyLight;
}

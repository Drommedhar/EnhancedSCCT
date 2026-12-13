#include "stdafx.h"
#include "common.hpp"
#include "pt_emit_settings.hpp"
#include "pt_level_settings.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_map>

namespace
{
    using pt::EmitSettings::Value;

    constexpr std::string_view Prefix = "emit.";

    // Entries by their name in lower case (material, or material@lamp): the file's ([Default], then the map's over
    // them), then the editor's unsaved ones over those
    std::unordered_map<std::string, Value> entries;
    // Entries for every material whose name begins so ("Emit.Sam* = off"): the beginning in lower case, longest first.
    // A material's own entry stands over them
    std::vector<std::pair<std::string, Value>> beginnings;
    // The editor's entries not yet in the file, by name in lower case: the name as written, and the value (not Given:
    // the entry is to be removed)
    std::map<std::string, std::pair<std::string, Value>> unsaved;
    pt::EmitSettings::Defaults defaults;
    uint32_t readGeneration = 0;
    uint32_t generation = 1;

    std::filesystem::path File()
    {
        return sAsiPath / "EnhancedSCCT_PathTracing.ini";
    }

    std::string Lower(std::string_view s)
    {
        std::string r(s);
        for (auto& c : r)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    }

    std::string_view Trim(std::string_view s)
    {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos)
            return {};
        return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
    }

    std::string Name(std::string_view material, std::string_view lamp)
    {
        std::string name(material);
        if (!lamp.empty())
        {
            name += '@';
            name += lamp;
        }
        return name;
    }

    // "off", "on", "<strength>", each with "beam <degrees>", "colour <r> <g> <b>", "inside" and "steady" after it
    bool Parse(std::string_view text, Value& value)
    {
        value = {};
        std::istringstream in{ std::string(text) };
        std::string word;
        bool any = false;
        while (in >> word)
        {
            const std::string w = Lower(word);
            if (w == "off" || w == "on")
                value.emits = w == "on";
            else if (w == "inside")
                value.inside = true;
            else if (w == "steady")
                value.steady = true;
            else if (w == "beam")
            {
                float degrees = 0.0f;
                if (!(in >> degrees) || !std::isfinite(degrees))
                    return false;
                value.beam = std::clamp(degrees, 0.0f, 180.0f);
            }
            else if (w == "colour" || w == "color")
            {
                std::array<float, 3> c{};
                for (float& v : c)
                {
                    if (!(in >> v) || !std::isfinite(v))
                        return false;
                    v = std::clamp(v, 0.0f, 1.0f);
                }
                if (c[0] + c[1] + c[2] <= 0.0f)
                    return false;
                value.colour = c;
            }
            else
            {
                char* end = nullptr;
                const float v = std::strtof(word.c_str(), &end);
                if (end == word.c_str() || *end || !std::isfinite(v))
                    return false;
                value.strength = std::max(v, 0.0f);
            }
            any = true;
        }
        return any;
    }

    // The file's lines of a section: key and value, as written
    struct Line
    {
        std::string section, key, value;
    };

    std::vector<Line> ReadLines()
    {
        std::vector<Line> lines;
        std::ifstream in(File());
        std::string text, section;
        while (std::getline(in, text))
        {
            const auto line = Trim(text);
            if (line.empty() || line.front() == ';' || line.front() == '#')
                continue;
            if (line.front() == '[')
            {
                const auto end = line.find(']');
                section = end == std::string_view::npos ? std::string() : std::string(Trim(line.substr(1, end - 1)));
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string_view::npos)
                continue;
            lines.push_back({ section, std::string(Trim(line.substr(0, eq))), std::string(Trim(line.substr(eq + 1))) });
        }
        return lines;
    }

    void Sync()
    {
        if (readGeneration == pt::LevelSettings::Generation())
            return;
        readGeneration = pt::LevelSettings::Generation();
        ++generation;
        entries.clear();
        beginnings.clear();
        defaults = {};
        const std::string map = Lower(pt::LevelSettings::Map());
        const auto lines = ReadLines();
        size_t count = 0;
        // [Default] first, the map's section over it
        for (const bool own : { false, true })
            for (const auto& l : lines)
            {
                const std::string section = Lower(l.section);
                if (own ? (map.empty() || section != map) : section != "default")
                    continue;
                const std::string key = Lower(l.key);
                const auto number = [&](float& target, float low)
                {
                    char* end = nullptr;
                    const float v = std::strtof(l.value.c_str(), &end);
                    if (end != l.value.c_str() && std::isfinite(v))
                        target = std::max(v, low);
                    else
                        spdlog::warn("PtEmitSettings: [{}] {} = {} is not a number", l.section, l.key, l.value);
                };
                if (key == "emitstrength")
                    number(defaults.lamp, 0.0f);
                else if (key == "emitunlitstrength")
                    number(defaults.unlit, 0.0f);
                else if (key == "emitparticlestrength")
                    number(defaults.particle, 0.0f);
                else if (key == "emitsmalllight")
                    number(defaults.smallLight, 1e-3f);
                else if (key == "emitsmallcurve")
                {
                    number(defaults.smallCurve, 0.05f);
                    defaults.smallCurve = std::min(defaults.smallCurve, 4.0f);
                }
                else if (key == "emitflashlightstrength")
                    number(defaults.flashlight, 0.0f);
                else if (key == "emitflarestrength")
                    number(defaults.flare, 0.0f);
                else if (key == "emitflashlightbeam")
                {
                    number(defaults.flashlightBeam, 1.0f);
                    defaults.flashlightBeam = std::min(defaults.flashlightBeam, 179.0f);
                }
                else if (key == "emitnearlimit")
                    number(defaults.nearLimit, 0.0f);
                else if (key == "emitspotbeam")
                {
                    number(defaults.spotBeam, 0.0f);
                    defaults.spotBeam = std::min(defaults.spotBeam, 179.0f);
                }
                else if (key == "emitsheetlift")
                {
                    number(defaults.sheetLift, 0.0f);
                    defaults.sheetLift = std::min(defaults.sheetLift, 4.0f);
                }
                else if (key == "emitsaturation")
                {
                    number(defaults.saturation, 0.0f);
                    defaults.saturation = std::min(defaults.saturation, 1.0f);
                }
                else if (key.starts_with(Prefix) && key.size() > Prefix.size())
                {
                    Value v;
                    if (Parse(l.value, v))
                    {
                        std::string name = key.substr(Prefix.size());
                        if (name.size() > 1 && name.back() == '*')
                        {
                            name.pop_back();
                            std::erase_if(beginnings, [&](const auto& e) { return e.first == name; });
                            beginnings.emplace_back(std::move(name), v);
                        }
                        else
                            count += entries.insert_or_assign(std::move(name), v).second;
                    }
                    else
                        spdlog::warn("PtEmitSettings: [{}] {} = {} is not a strength, on or off, with or without \"beam <degrees>\", "
                            "\"colour <r> <g> <b>\", \"inside\" and \"steady\"", l.section, l.key, l.value);
                }
            }
        std::stable_sort(beginnings.begin(), beginnings.end(), [](const auto& x, const auto& y) { return x.first.size() > y.first.size(); });
        // The editor's unsaved entries stay over the file's
        for (const auto& [name, entry] : unsaved)
        {
            if (entry.second.Given())
                entries.insert_or_assign(name, entry.second);
            else
                entries.erase(name);
        }
        spdlog::info("PtEmitSettings: map {}: {} materials' own light; lamps {}, unlit surfaces {}, particles {}, small below {}, "
            "(curve {}), colour kept {}, near limit {}, spots' beam {}, sheets' lift {}", pt::LevelSettings::Map().empty() ? "?" : pt::LevelSettings::Map(),
            count, defaults.lamp, defaults.unlit, defaults.particle, defaults.smallLight, defaults.smallCurve, defaults.saturation,
            defaults.nearLimit, defaults.spotBeam, defaults.sheetLift);
    }

    std::string Number(float v)
    {
        std::string s = std::format("{:.3f}", v);
        while (s.back() == '0')
            s.pop_back();
        if (s.back() == '.')
            s.pop_back();
        return s;
    }
}

std::string pt::EmitSettings::Text(const Value& value)
{
    std::string text;
    if (value.emits && !*value.emits)
        text = "off";
    else if (value.strength)
        text = Number(*value.strength);
    else
        text = "on";
    if (value.beam > 0.0f)
        text += " beam " + Number(value.beam);
    if (value.colour)
        text += " colour " + Number((*value.colour)[0]) + " " + Number((*value.colour)[1]) + " " + Number((*value.colour)[2]);
    if (value.inside)
        text += " inside";
    if (value.steady)
        text += " steady";
    return text;
}

pt::EmitSettings::Value pt::EmitSettings::Own(std::string_view material, std::string_view lamp)
{
    Sync();
    const auto it = entries.find(Lower(Name(material, lamp)));
    return it != entries.end() ? it->second : Value{};
}

pt::EmitSettings::Value pt::EmitSettings::Find(std::string_view material, std::string_view lamp)
{
    Sync();
    if (!lamp.empty())
        if (const auto it = entries.find(Lower(Name(material, lamp))); it != entries.end())
            return it->second;
    const std::string name = Lower(material);
    if (const auto it = entries.find(name); it != entries.end())
        return it->second;
    for (const auto& [beginning, value] : beginnings)
        if (name.starts_with(beginning))
            return value;
    return {};
}

bool pt::EmitSettings::Names(std::string_view material)
{
    Sync();
    const std::string name = Lower(material);
    if (name.empty())
        return false;
    if (const auto it = entries.find(name); it != entries.end() && it->second.Lights())
        return true;
    // One of its lamps' own entries (material@lamp)
    const std::string lampPrefix = name + "@";
    for (const auto& [key, value] : entries)
        if (value.Lights() && key.starts_with(lampPrefix))
            return true;
    for (const auto& [beginning, value] : beginnings)
        if (name.starts_with(beginning))
            return value.Lights();
    return false;
}

const pt::EmitSettings::Defaults& pt::EmitSettings::Default()
{
    Sync();
    return defaults;
}

uint32_t pt::EmitSettings::Generation()
{
    Sync();
    return generation;
}

void pt::EmitSettings::Set(std::string_view material, std::string_view lamp, const Value& value)
{
    Sync();
    const std::string name = Name(material, lamp);
    const std::string key = Lower(name);
    if (value.Given())
        entries.insert_or_assign(key, value);
    else
        entries.erase(key);
    unsaved.insert_or_assign(key, std::pair{ name, value });
    ++generation;
}

bool pt::EmitSettings::Unsaved()
{
    return !unsaved.empty();
}

// Writes the unsaved entries into the map's section: an entry's line is replaced where it stands, a new one goes after
// the section's last line, a removed one's line is taken out; every other line of the file stays as it is. A map
// without a section gets one at the end.
bool pt::EmitSettings::Save()
{
    if (unsaved.empty())
        return true;
    const std::string map = pt::LevelSettings::Map();
    if (map.empty())
    {
        spdlog::warn("PtEmitSettings: no map known, nothing saved");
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
    // The map's section: its header's line, and the line after its last one that holds anything
    const std::string wanted = Lower(map);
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
        lines.push_back("[" + map + "]");
        header = lines.size() - 1;
        last = lines.size();
    }
    size_t written = 0, removed = 0;
    for (const auto& [key, entry] : unsaved)
    {
        const std::string wantedKey = std::string(Prefix) + key;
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
        if (entry.second.Given())
        {
            const std::string text = "Emit." + entry.first + " = " + Text(entry.second);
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
    // Written beside the file, then put in its place: a failed write leaves the file as it was
    const auto file = File();
    auto temp = file;
    temp += ".tmp";
    {
        std::ofstream o(temp, std::ios::binary | std::ios::trunc);
        o.write(out.data(), static_cast<std::streamsize>(out.size()));
        if (!o)
        {
            spdlog::warn("PtEmitSettings: {} could not be written", temp.string());
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temp, file, ec);
    if (ec)
    {
        spdlog::warn("PtEmitSettings: {} could not be replaced: {}", file.string(), ec.message());
        std::filesystem::remove(temp, ec);
        return false;
    }
    spdlog::info("PtEmitSettings: [{}] of {}: {} entries written, {} removed", map, file.string(), written, removed);
    unsaved.clear();
    return true;
}

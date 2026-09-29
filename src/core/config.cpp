#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "version.h"

#include <inipp/inipp.h>

namespace
{
    std::vector<Config::Setting*>& List()
    {
        static std::vector<Config::Setting*> list;
        return list;
    }

    std::string Strip(std::string text)
    {
        auto comment = text.find("//");
        if (comment != std::string::npos)
            text.erase(comment);

        auto last = text.find_last_not_of(" \t");
        return last == std::string::npos ? std::string() : text.substr(0, last + 1);
    }

    bool Parse(std::string text, Config::Kind kind, float& out)
    {
        text = Strip(text);
        std::transform(text.begin(), text.end(), text.begin(), ::tolower);

        if (kind == Config::Kind::Bool)
        {
            if (text == "1" || text == "true")  { out = 1.0f; return true; }
            if (text == "0" || text == "false") { out = 0.0f; return true; }
            return false;
        }

        return static_cast<bool>(std::istringstream(text) >> out);
    }

    std::string Format(float value, Config::Kind kind)
    {
        switch (kind)
        {
        case Config::Kind::Bool:  return value != 0.0f ? "1" : "0";
        case Config::Kind::Float: return std::format("{}", value);
        default:                  return std::to_string(static_cast<int32_t>(value));
        }
    }
}

Config::Setting::Setting(const char* section, const char* key, Kind kind, float value)
    : section(section), key(key), kind(kind), value(value)
{
    List().push_back(this);
}

void Config::Read()
{
    auto path = sAsiPath / (APP_NAME ".ini");
    spdlog::info("Config: {}", path.string());

    inipp::Ini<char> ini;
    {
        std::ifstream file(path);
        if (file)
            ini.parse(file);
        else
            spdlog::warn("Config: not found, using defaults");
    }

    for (auto* setting : List())
    {
        auto& section = ini.sections[setting->section];
        auto  it = section.find(setting->key);

        if (setting->kind == Kind::String)
        {
            if (it != section.end())
                setting->text = Strip(it->second);

            spdlog::info("[{}] {} = {}", setting->section, setting->key, setting->text);
            continue;
        }

        if (it != section.end())
            Parse(it->second, setting->kind, setting->value);

        spdlog::info("[{}] {} = {}", setting->section, setting->key, Format(setting->value, setting->kind));
    }
}

bool Config::Write(const Setting& setting)
{
    auto path = sAsiPath / (APP_NAME ".ini");

    std::string text;
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            spdlog::warn("Config: {} not found, [{}] {} not saved", path.string(), setting.section, setting.key);
            return false;
        }
        text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    auto same = [](std::string_view a, std::string_view b)
    {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
            [](char x, char y) { return ::tolower(static_cast<uint8_t>(x)) == ::tolower(static_cast<uint8_t>(y)); });
    };
    auto trim = [](std::string_view s)
    {
        auto first = s.find_first_not_of(" \t");
        return first == std::string_view::npos ? std::string_view() : s.substr(first, s.find_last_not_of(" \t") - first + 1);
    };

    const std::string value = setting.kind == Kind::String ? setting.text : Format(setting.value, setting.kind);
    bool inSection = false;

    for (size_t start = 0; start < text.size();)
    {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        size_t lineEnd = end > start && text[end - 1] == '\r' ? end - 1 : end;
        std::string_view line(text.data() + start, lineEnd - start);
        std::string_view body = trim(line);

        if (body.starts_with('['))
        {
            inSection = body.find(']') != std::string_view::npos && same(trim(body.substr(1, body.find(']') - 1)), setting.section);
        }
        else if (inSection && !body.starts_with(';') && !body.starts_with("//"))
        {
            auto equals = line.find('=');
            if (equals != std::string_view::npos && same(trim(line.substr(0, equals)), setting.key))
            {
                auto comment = line.find("//", equals + 1);
                size_t valueEnd = comment == std::string_view::npos ? line.size() : comment;
                size_t valueStart = std::min(line.find_first_not_of(" \t", equals + 1), valueEnd);

                std::string replacement = value;
                if (comment != std::string_view::npos)
                {
                    ptrdiff_t padding = static_cast<ptrdiff_t>(valueEnd - valueStart) - static_cast<ptrdiff_t>(value.size());
                    replacement.append(static_cast<size_t>(std::max<ptrdiff_t>(padding, 1)), ' ');
                }

                text.replace(start + valueStart, valueEnd - valueStart, replacement);

                auto temporary = path;
                temporary += ".tmp";
                {
                    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                    file.write(text.data(), static_cast<std::streamsize>(text.size()));
                    if (!file)
                    {
                        spdlog::error("Config: could not write {}", temporary.string());
                        return false;
                    }
                }

                if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
                {
                    spdlog::error("Config: could not replace {} ({})", path.string(), GetLastError());
                    return false;
                }

                spdlog::info("Config: [{}] {} = {} saved", setting.section, setting.key, value);
                return true;
            }
        }

        start = end + 1;
    }

    spdlog::warn("Config: no {} line under [{}] in {}, not saved", setting.key, setting.section, path.string());
    return false;
}

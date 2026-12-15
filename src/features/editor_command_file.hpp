#pragma once

#include <cwctype>
#include <string>
#include <string_view>
#include <vector>

namespace EditorCommandFile
{
    inline std::vector<std::wstring> Parse(std::wstring_view contents)
    {
        std::vector<std::wstring> commands;
        while (!contents.empty())
        {
            const auto end = contents.find(L'\n');
            auto line = contents.substr(0, end);
            contents = end == std::wstring_view::npos ? std::wstring_view{} : contents.substr(end + 1);

            while (!line.empty() && (line.front() == L' ' || line.front() == L'\t' || line.front() == L'\r'))
                line.remove_prefix(1);
            while (!line.empty() && (line.back() == L' ' || line.back() == L'\t' || line.back() == L'\r'))
                line.remove_suffix(1);

            if (!line.empty() && line.front() != L'#' && line.front() != L';')
                commands.emplace_back(line);
        }
        return commands;
    }

    inline bool StartsWithWord(std::wstring_view text, std::wstring_view word)
    {
        if (text.size() < word.size())
            return false;
        for (size_t i = 0; i < word.size(); ++i)
            if (towupper(text[i]) != towupper(word[i]))
                return false;
        return text.size() == word.size() || text[word.size()] == L' ' || text[word.size()] == L'\t';
    }

    // "PLUGIN <VERB> ..." lines are handled by the plugin itself, not passed to UnrealEd. Returns the verb, or empty.
    inline std::wstring PluginVerb(std::wstring_view command)
    {
        if (!StartsWithWord(command, L"PLUGIN"))
            return {};
        command.remove_prefix(6);
        while (!command.empty() && (command.front() == L' ' || command.front() == L'\t'))
            command.remove_prefix(1);
        std::wstring verb;
        while (!command.empty() && command.front() != L' ' && command.front() != L'\t')
        {
            verb += static_cast<wchar_t>(towupper(command.front()));
            command.remove_prefix(1);
        }
        return verb;
    }

    // The value of KEY= in a command, quoted ("a b") or up to the next blank, the way UnrealEd's Parse reads it.
    inline std::wstring Value(std::wstring_view command, std::wstring_view key)
    {
        for (size_t at = 0; at + key.size() + 1 <= command.size(); ++at)
        {
            if (at > 0 && command[at - 1] != L' ' && command[at - 1] != L'\t')
                continue;
            bool match = command[at + key.size()] == L'=';
            for (size_t i = 0; match && i < key.size(); ++i)
                match = towupper(command[at + i]) == towupper(key[i]);
            if (!match)
                continue;
            auto rest = command.substr(at + key.size() + 1);
            if (!rest.empty() && rest.front() == L'"')
            {
                rest.remove_prefix(1);
                return std::wstring(rest.substr(0, rest.find(L'"')));
            }
            return std::wstring(rest.substr(0, rest.find_first_of(L" \t")));
        }
        return {};
    }
}

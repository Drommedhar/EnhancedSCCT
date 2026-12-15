#pragma once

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
}

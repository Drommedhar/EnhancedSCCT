#pragma once

namespace Logging
{
    void Initialize();
    void LogSystemInfo();

    std::filesystem::path FilePath(std::string_view stem);
}

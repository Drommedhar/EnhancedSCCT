#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace pt::bk
{
    struct PtCustomShaderBlob
    {
        std::string name;
        std::vector<uint8_t> bytes;
    };

    void PtMaterialRuntimeStart(const std::vector<std::pair<std::string, std::string>>& functions);
    // The compiled set for the last Start, once (empty until then); setHash names it (its ShaderCache folder)
    std::vector<PtCustomShaderBlob> PtMaterialRuntimeTake(uint64_t& setHash);
    // The set made last time (ShaderCache\last.txt), when it was compiled from the shaders this build embeds: the path
    // tracer makes its pipelines from it at startup instead of the built-in ones (a custom set is the built-in passes
    // plus the functions), so the driver compiles them once, while the 32-bit game still has the address space
    std::vector<PtCustomShaderBlob> PtMaterialRuntimeStartupSet(uint64_t& setHash);
    // The custom set whose pipelines are live now (0: the built-in passes); remembered for the next startup
    void PtMaterialRuntimeLive(uint64_t setHash);
    // A set compiled and cached whose pipelines could not be made in the level (the driver's compile ran out of the
    // 32-bit game's address space): the next startup makes them, before a level takes the room
    void PtMaterialRuntimeRemember(uint64_t setHash);
    uint64_t PtMaterialRuntimeLiveSet();
    // Whether the live pipelines are the set the level's materials were numbered for: until then their custom function
    // numbers are not uploaded (the live set may be another level's, whose numbers mean other functions)
    bool PtMaterialRuntimeFunctionsLive();
}

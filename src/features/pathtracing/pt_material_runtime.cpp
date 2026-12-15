#include "stdafx.h"
#include "pt_material_runtime.hpp"
#include "pt_shader_sources.h"
#include "common.hpp"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>

namespace
{
    using namespace pt::bk;
    std::mutex resultMutex;
    std::vector<PtCustomShaderBlob> ready;
    uint64_t readyHash = 0;
    std::atomic<uint32_t> generation{ 0 };
    std::atomic<uint64_t> wantedSet{ 0 };   // the set the level's materials need (0: none)
    std::atomic<uint64_t> liveSet{ 0 };     // the set whose pipelines are live (0: the built-in passes)

    std::filesystem::path MaterialPluginPath()
    {
        return sExePath / L"plugins" / L"EnhancedSCCT";
    }

    std::wstring Quote(const std::filesystem::path& path)
    {
        return L"\"" + path.wstring() + L"\"";
    }

    std::filesystem::path DxcPath()
    {
        const auto shipped = MaterialPluginPath() / L"dxc" / L"dxc.exe";
        std::error_code ec;
        if (std::filesystem::is_regular_file(shipped, ec))
            return shipped;
        wchar_t programFiles[32768]{};
        const DWORD length = GetEnvironmentVariableW(L"ProgramFiles(x86)", programFiles, static_cast<DWORD>(std::size(programFiles)));
        if (!length || length >= std::size(programFiles))
            return {};
        const auto sdkRoot = std::filesystem::path(programFiles) / L"Windows Kits" / L"10" / L"bin";
        std::vector<std::filesystem::path> versions;
        for (std::filesystem::directory_iterator it(sdkRoot, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory(ec) && it->path().filename().wstring().starts_with(L"10."))
                versions.push_back(it->path());
        std::sort(versions.rbegin(), versions.rend());
        for (const auto& version : versions)
        {
            const auto candidate = version / L"x64" / L"dxc.exe";
            if (std::filesystem::is_regular_file(candidate, ec))
                return candidate;
        }
        return {};
    }

    uint64_t HashBytes(uint64_t hash, const void* data, size_t size)
    {
        const auto* bytes = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ bytes[i]) * 1099511628211ull;
        return hash;
    }

    struct Pass
    {
        const char* entry;
        const char* source;
        const char* output;
        const char* define;
    };

    constexpr Pass Passes[] = {
        { "main", "pt_primary.hlsl", "PtPrimaryCS", "" },
        { "main", "pt_primary.hlsl", "PtPrimaryNoBoxCS", "-DPT_NO_BOX_RELIEF" },
        { "main", "pt_direct.hlsl", "PtDirectCS", "-DPT_PLACED_LIGHTING" },
        { "main", "pt_direct.hlsl", "PtDirectEmitSurfaceCS", "-DPT_EMIT_SURFACE_LIGHTS" },
        { "EmitPickCS", "pt_direct.hlsl", "PtDirectEmitPickCS", "" },
        { "main", "pt_direct.hlsl", "PtDirectEmitCS", "-DPT_EMIT_LIGHTING" },
        { "TrianglesCS", "pt_emitters.hlsl", "PtEmitTrianglesCS", "" },
        { "SummaryCS", "pt_emitters.hlsl", "PtEmitSummaryCS", "" },
        { "CausticCS", "pt_direct.hlsl", "PtDirectCausticCS", "" },
        { "main", "pt_direct.hlsl", "PtDirectNoBoxCS", "-DPT_NO_BOX_RELIEF" },
        { "CausticCS", "pt_direct.hlsl", "PtDirectCausticNoBoxCS", "-DPT_NO_BOX_RELIEF" },
        { "main", "pt_indirect_diffuse.hlsl", "PtIndirectDiffuseCS", "" },
        { "main", "pt_indirect_specular.hlsl", "PtIndirectSpecularCS", "" },
        { "TraceCS", "pt_reflection.hlsl", "PtReflectionTraceCS", "" },
    };

    bool Compile(const std::filesystem::path& dxc, const std::filesystem::path& folder, const Pass& pass,
        std::string& error)
    {
        const auto output = folder / (std::string(pass.output) + ".cso");
        std::error_code ec;
        if (std::filesystem::is_regular_file(output, ec))
            return true;
        const auto log = folder / (std::string(pass.output) + ".log");
        SECURITY_ATTRIBUTES security{ sizeof(security), nullptr, TRUE };
        HANDLE file = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            error = "could not create dxc log";
            return false;
        }
        HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        if (input == INVALID_HANDLE_VALUE)
        {
            CloseHandle(file);
            error = "could not open NUL for dxc stdin";
            return false;
        }
        STARTUPINFOW startup{ sizeof(startup) };
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = file;
        startup.hStdError = file;
        startup.hStdInput = input;
        PROCESS_INFORMATION process{};
        std::wstring command = Quote(dxc) + L" -nologo -T cs_6_5 -E " + std::filesystem::path(pass.entry).wstring() +
            L" -O3 -HV 2021 -Qstrip_debug -Qstrip_reflect ";
        if (pass.define[0])
            command += std::filesystem::path(pass.define).wstring() + L" ";
        command += L"-Fo " + Quote(output) + L" " + Quote(folder / pass.source);
        const BOOL started = CreateProcessW(dxc.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
            folder.c_str(), &startup, &process);
        CloseHandle(file);
        CloseHandle(input);
        if (!started)
        {
            error = fmt::format("CreateProcess failed ({:08x})", GetLastError());
            return false;
        }
        WaitForSingleObject(process.hProcess, INFINITE);
        DWORD code = 1;
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        if (code != 0)
        {
            std::ifstream input(log, std::ios::binary);
            error.assign(std::istreambuf_iterator<char>(input), {});
            if (error.empty())
                error = fmt::format("dxc exited with {}", code);
            return false;
        }
        return true;
    }

    uint64_t HashPasses(uint64_t hash)
    {
        for (const Pass& pass : Passes)
        {
            hash = HashBytes(hash, pass.entry, std::strlen(pass.entry));
            hash = HashBytes(hash, pass.source, std::strlen(pass.source));
            hash = HashBytes(hash, pass.output, std::strlen(pass.output));
            hash = HashBytes(hash, pass.define, std::strlen(pass.define));
        }
        return hash;
    }

    // The shaders this build embeds and the passes made of them: what a set in the cache must have been compiled from
    uint64_t EmbeddedHash()
    {
        uint64_t hash = 14695981039346656037ull;
        for (const EmbeddedShaderSource& source : EmbeddedShaderSources)
            hash = HashBytes(hash, source.bytes, source.size);
        return HashPasses(hash);
    }

    // A set's name (its ShaderCache folder): the embedded shaders, the functions and the passes
    uint64_t SetHash(const std::vector<std::pair<std::string, std::string>>& functions)
    {
        uint64_t hash = 14695981039346656037ull;
        for (const EmbeddedShaderSource& source : EmbeddedShaderSources)
            hash = HashBytes(hash, source.bytes, source.size);
        for (const auto& [name, source] : functions)
        {
            hash = HashBytes(hash, name.data(), name.size());
            hash = HashBytes(hash, source.data(), source.size());
        }
        return HashPasses(hash);
    }

    std::filesystem::path LastSetFile()
    {
        return MaterialPluginPath() / L"ShaderCache" / L"last.txt";
    }

    void Run(uint32_t runGeneration, std::vector<std::pair<std::string, std::string>> functions)
    {
        std::string materialNames;
        for (const auto& [name, source] : functions)
        {
            materialNames += name + " ";
            (void)source;
        }
        const uint64_t hash = SetHash(functions);
        const auto folder = MaterialPluginPath() / L"ShaderCache" / fmt::format(L"{:016x}", hash);
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        if (ec)
        {
            spdlog::warn("PathTracing: custom materials {}: cannot create shader cache: {}", materialNames, ec.message());
            return;
        }
        uint32_t functionIndex = 0;
        std::string custom = "void PtCustomMaterial(uint functionId, in PtMaterialInput i, inout PtMaterialOutput o)\n{\n    switch (functionId)\n    {\n";
        for (const auto& [name, source] : functions)
        {
            (void)source;
            ++functionIndex;
            custom += fmt::format("    case {}u: Material_{}(i, o); break; // {}\n", functionIndex, functionIndex, name);
        }
        custom += "    default: break;\n    }\n}\n";
        std::ofstream functionsFile(folder / "pt_material_functions.hlsli", std::ios::binary);
        for (const auto& [name, source] : functions)
        {
            (void)name;
            functionsFile.write(source.data(), static_cast<std::streamsize>(source.size()));
            functionsFile.put('\n');
        }

        for (const EmbeddedShaderSource& source : EmbeddedShaderSources)
        {
            if (std::string_view(source.path) == "pt_material_custom.hlsli")
                continue;
            std::ofstream file(folder / std::filesystem::u8path(source.path), std::ios::binary);
            file.write(reinterpret_cast<const char*>(source.bytes), static_cast<std::streamsize>(source.size));
        }
        const auto materialHeaderPath = folder / "pt_material.hlsli";
        std::ifstream materialHeaderInput(materialHeaderPath, std::ios::binary);
        std::string materialHeader((std::istreambuf_iterator<char>(materialHeaderInput)), {});
        const std::string customInclude = R"(#include "pt_material_custom.hlsli")";
        const size_t customIncludeAt = materialHeader.find(customInclude);
        if (customIncludeAt == std::string::npos)
        {
            spdlog::warn("PathTracing: custom materials {}: embedded material include was not found", materialNames);
            return;
        }
        materialHeader.insert(customIncludeAt, std::string(R"(#include "pt_material_functions.hlsli")") + '\n');
        std::ofstream materialHeaderOutput(materialHeaderPath, std::ios::binary | std::ios::trunc);
        materialHeaderOutput.write(materialHeader.data(), static_cast<std::streamsize>(materialHeader.size()));
        std::ofstream customFile(folder / "pt_material_custom.hlsli", std::ios::binary | std::ios::trunc);
        customFile.write(custom.data(), static_cast<std::streamsize>(custom.size()));
        functionsFile.close();
        materialHeaderOutput.close();
        customFile.close();
        if (!functionsFile || !materialHeaderOutput || !customFile)
        {
            spdlog::warn("PathTracing: custom materials {}: could not write generated HLSL", materialNames);
            return;
        }
        if (generation.load() != runGeneration)
            return;
        const std::filesystem::path dxc = DxcPath();
        if (dxc.empty())
        {
            for (const auto& [name, source] : functions)
            {
                (void)source;
                spdlog::warn("PathTracing: custom material {}: 64-bit dxc.exe was not found", name);
            }
            return;
        }
        std::vector<PtCustomShaderBlob> blobs;
        for (const Pass& pass : Passes)
        {
            std::string error;
            if (!Compile(dxc, folder, pass, error))
            {
                for (const auto& [name, source] : functions)
                {
                    (void)source;
                    spdlog::error("PathTracing: custom material {} dxc {} failed:\n{}", name, pass.source, error);
                }
                return;
            }
            std::ifstream input(folder / (std::string(pass.output) + ".cso"), std::ios::binary);
            PtCustomShaderBlob blob;
            blob.name = pass.output;
            blob.bytes.assign(std::istreambuf_iterator<char>(input), {});
            if (blob.bytes.empty())
            {
                spdlog::warn("PathTracing: custom materials {}: {} produced an empty shader", materialNames, pass.output);
                return;
            }
            blobs.push_back(std::move(blob));
        }
        if (generation.load() == runGeneration)
        {
            std::lock_guard lock(resultMutex);
            ready = std::move(blobs);
            readyHash = hash;
            spdlog::info("PathTracing: custom shaders for {} compiled and cached", materialNames);
        }
    }
}

void pt::bk::PtMaterialRuntimeStart(const std::vector<std::pair<std::string, std::string>>& functions)
{
    const uint32_t current = generation.fetch_add(1) + 1;
    {
        std::lock_guard lock(resultMutex);
        ready.clear();
        readyHash = 0;
    }
    const uint64_t wanted = functions.empty() ? 0u : SetHash(functions);
    wantedSet = wanted;
    if (functions.empty())
        return;
    if (wanted == liveSet.load())
    {
        spdlog::info("PathTracing: custom shaders for the level's materials are live already (set {:016x})", wanted);
        return;
    }
    std::thread([current, functions] { Run(current, functions); }).detach();
}

std::vector<pt::bk::PtCustomShaderBlob> pt::bk::PtMaterialRuntimeTake(uint64_t& setHash)
{
    std::lock_guard lock(resultMutex);
    std::vector<PtCustomShaderBlob> result;
    result.swap(ready);
    setHash = readyHash;
    readyHash = 0;
    return result;
}

std::vector<pt::bk::PtCustomShaderBlob> pt::bk::PtMaterialRuntimeStartupSet(uint64_t& setHash)
{
    setHash = 0;
    std::ifstream input(LastSetFile());
    std::string embeddedText, setText;
    if (!(input >> embeddedText >> setText))
        return {};
    uint64_t embedded = 0, set = 0;
    try
    {
        embedded = std::stoull(embeddedText, nullptr, 16);
        set = std::stoull(setText, nullptr, 16);
    }
    catch (...)
    {
        return {};
    }
    if (embedded != EmbeddedHash())
    {
        spdlog::info("PathTracing: the last custom material set ({:016x}) was compiled from other shaders: the built-in "
            "passes start", set);
        return {};
    }
    const auto folder = MaterialPluginPath() / L"ShaderCache" / fmt::format(L"{:016x}", set);
    std::vector<PtCustomShaderBlob> blobs;
    for (const Pass& pass : Passes)
    {
        std::ifstream file(folder / (std::string(pass.output) + ".cso"), std::ios::binary);
        PtCustomShaderBlob blob;
        blob.name = pass.output;
        blob.bytes.assign(std::istreambuf_iterator<char>(file), {});
        if (blob.bytes.empty())
        {
            spdlog::info("PathTracing: the last custom material set ({:016x}) lacks {}: the built-in passes start", set,
                pass.output);
            return {};
        }
        blobs.push_back(std::move(blob));
    }
    setHash = set;
    return blobs;
}

void pt::bk::PtMaterialRuntimeLive(uint64_t setHash)
{
    liveSet = setHash;
    if (!setHash)
        return;
    std::ofstream output(LastSetFile(), std::ios::trunc);
    output << fmt::format("{:016x} {:016x}\n", EmbeddedHash(), setHash);
}

void pt::bk::PtMaterialRuntimeRemember(uint64_t setHash)
{
    if (!setHash)
        return;
    std::ofstream output(LastSetFile(), std::ios::trunc);
    output << fmt::format("{:016x} {:016x}\n", EmbeddedHash(), setHash);
    spdlog::info("PathTracing: the custom material set {:016x} is made at the next start", setHash);
}

uint64_t pt::bk::PtMaterialRuntimeLiveSet()
{
    return liveSet.load();
}

bool pt::bk::PtMaterialRuntimeFunctionsLive()
{
    const uint64_t wanted = wantedSet.load();
    return wanted != 0u && wanted == liveSet.load();
}

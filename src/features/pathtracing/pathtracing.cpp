#include "stdafx.h"
#include "common.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "pathtracing.hpp"
#include "pt_device.hpp"
#include "pt_scene.hpp"

// The game selects its graphics device at startup. A menu change selects the renderer for the next launch.

static Config::Value bPathTracing("Graphics", "PathTracing", false);

bool PathTracing_Setting()
{
    return bPathTracing != 0;
}

bool PathTracing_Enabled()
{
    return pt::Device::Active() && pt::Backend::Ready();
}

bool PathTracing_Set(bool on)
{
    if (on && !pt::Device::Supported())
        return false;

    auto requested = bPathTracing;
    requested.value = on ? 1.0f : 0.0f;
    if (!Config::Write(requested))
        return false;
    bPathTracing.value = requested.value;
    spdlog::info("PathTracing: {}{}", on ? "on" : "off",
        on != pt::Device::Active() ? ", from the next start of the game" : "");
    return true;
}

bool EditorLaunchRequested();

namespace
{
    // The tracer reads the game's SM3.0 HDR path (its shaders, its FP16 scene target): with path tracing on, Shader
    // Model 3.0 and HDR are set in the game's ini before appInit loads it. The Advanced page locks the Shader Model
    // row while path tracing is checked.
    void ForceShaderModel3Hdr()
    {
        const auto ini = GameIniPath();
        if (ini.empty() || !std::filesystem::exists(ini))
        {
            spdlog::warn("PathTracing: the game's ini was not found, Shader Model 3.0 and HDR not forced");
            return;
        }
        constexpr const wchar_t* Section = L"WinDrv.WindowsClient";
        const struct { const wchar_t* key; const char* name; int value; } forced[]{ { L"ShaderModel", "ShaderModel", 3 }, { L"HDR", "HDR", 1 } };
        for (const auto& [key, name, value] : forced)
        {
            const int was = static_cast<int>(GetPrivateProfileIntW(Section, key, -1, ini.c_str()));
            if (was == value)
                continue;
            if (WritePrivateProfileStringW(Section, key, std::to_wstring(value).c_str(), ini.c_str()))
                spdlog::info("PathTracing: {}={} in the game's ini (was {}), as path tracing needs", name, value, was);
            else
                spdlog::error("PathTracing: could not write {} to the game's ini (error {})", name, GetLastError());
        }
    }
}

FEATURE(PreInit, PathTracing)
{
    // The editor's viewports keep the native D3D9 runtime
    if (EditorLaunchRequested())
    {
        spdlog::info("PathTracing: off under the editor");
        return;
    }

    if (bPathTracing != 0)
        ForceShaderModel3Hdr();
    pt::Device::Install(bPathTracing != 0);
}

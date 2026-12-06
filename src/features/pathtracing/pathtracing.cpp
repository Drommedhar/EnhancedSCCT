#include "stdafx.h"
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

FEATURE(PreInit, PathTracing)
{
    // The editor's viewports keep the native D3D9 runtime
    if (EditorLaunchRequested())
    {
        spdlog::info("PathTracing: off under the editor");
        return;
    }

    pt::Device::Install(bPathTracing != 0);
}

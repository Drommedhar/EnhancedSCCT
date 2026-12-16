#include "stdafx.h"
#include "feature.hpp"
#include "game_ui.hpp"

namespace {
std::array<SafetyHookMid, 3> savingBars;

void SuppressProgressRectangle(SafetyHookContext& ctx)
{
    auto* rectangle = reinterpret_cast<float*>(ctx.esp);
    if (GameUI::ProgressBar(rectangle[2] - rectangle[0])) rectangle[2] = rectangle[0];
}

}

FEATURE(PreInit, GameUiSaving)
{
    // All three paths draw a single tinted rectangle, then continue the blocking save.
    auto game = hook::pattern("FF 92 24 01 00 00 8B 4E 44 8B 51 2C 8B 0A 8B 01 FF 90 84 00 00 00");
    auto device = hook::pattern("FF 92 24 01 00 00 8B 85 CC 4C 00 00 40 89 85 CC 4C 00 00");
    auto present = hook::pattern("FF 90 24 01 00 00 8B 85 3C 4D 00 00 8B 08 50 FF 91 A8 00 00 00");
    const std::array paths{&game, &device, &present};
    if (std::any_of(paths.begin(), paths.end(), [](auto* path) { return path->size() != 1; }))
    {
        spdlog::error("GameUI: saving progress draw sites unavailable");
        return;
    }
    for (size_t i = 0; i < paths.size(); ++i)
        savingBars[i] = safetyhook::create_mid(paths[i]->get_first(0), SuppressProgressRectangle);
}

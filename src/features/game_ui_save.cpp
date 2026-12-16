#include "stdafx.h"
#include "feature.hpp"
#include "game_ui.hpp"

namespace {
std::array<SafetyHookMid, 2> savingBars;

void SuppressProgressRectangle(SafetyHookContext& ctx)
{
    auto* rectangle = reinterpret_cast<float*>(ctx.esp);
    if (GameUI::ProgressBar(rectangle[2] - rectangle[0])) rectangle[2] = rectangle[0];
}

}

FEATURE(PreInit, GameUiSaving)
{
    // The device's warm-up path is already hooked in coop_loading_ready.cpp.
    auto game = hook::pattern("FF 92 24 01 00 00 8B 4E 44 8B 51 2C 8B 0A 8B 01 FF 90 84 00 00 00");
    auto device = hook::pattern("FF 92 24 01 00 00 8B 85 CC 4C 00 00 40 89 85 CC 4C 00 00");
    const std::array paths{&game, &device};
    for (size_t i = 0; i < paths.size(); ++i)
    {
        if (paths[i]->size() == 1)
            savingBars[i] = safetyhook::create_mid(paths[i]->get_first(0), SuppressProgressRectangle);
        if (!savingBars[i])
            spdlog::error("GameUI: saving progress draw site {} unavailable", i);
    }
}

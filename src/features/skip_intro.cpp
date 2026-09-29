#include "stdafx.h"
#include "config.hpp"
#include "feature.hpp"
#include "skip_intro.hpp"

// UGameEngine::Init plays the startup videos unless -nointro or a timedemo argument is given. Removing
// the OR is exactly what -nointro does. When they do play, the logos and ESRB videos are made skippable
// like every other video.

static Config::Value bSkipIntro("General", "SkipIntro", false);

bool SkipIntro_Enabled()
{
    return bSkipIntro;
}

void SkipIntro_Set(bool skip)
{
    bSkipIntro.value = skip ? 1.0f : 0.0f;
    Config::Write(bSkipIntro);
    spdlog::info("SkipIntro: {} from the next start", skip ? "on" : "off");
}

FEATURE(PreInit, SkipIntro)
{
    if (!bSkipIntro)
    {
        // Each begins with PUSH 0, PlayVideo's skippable argument: the logos at +0, the ESRB at +0x25
        auto videos = hook::pattern("6A 00 50 8B CE FF 52 18 A1 ? ? ? ? 85 C0 A1 ? ? ? ? 75 05 B8 ? ? ? ? 8B 16 6A 01 6A 01 6A 00 6A 01 6A 00"); // 10A777DA
        if (videos.size() != 1)
        {
            spdlog::error("SkipIntro: pattern not found, logos and ESRB left unskippable");
            return;
        }

        injector::WriteMemory<uint8_t>(videos.get_first(0x01), 0x01, true);
        injector::WriteMemory<uint8_t>(videos.get_first(0x26), 0x01, true);
        spdlog::info("SkipIntro: logos and ESRB videos skippable");
        return;
    }

    auto armIntro = hook::pattern("83 8B CC 01 00 00 10 8B 0D ? ? ? ? 56 8D 54 24 74 52 BF 01 00 00 00"); // 10A44726
    if (armIntro.size() != 1)
    {
        spdlog::error("SkipIntro: pattern not found, not installed");
        return;
    }

    injector::MakeNOP(armIntro.get_first(0), 7, true);
    spdlog::info("SkipIntro: startup videos skipped, as with -nointro");
}

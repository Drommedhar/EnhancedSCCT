#pragma once

enum class Phase
{
    PreInit,
    PostInit,
};

using FeatureFn = void(*)();

struct Feature
{
    Feature(Phase phase, const char* name, FeatureFn fn);
};

namespace Features
{
    void Start();
}

#define FEATURE(phase, name)                                        \
    static void name();                                             \
    static Feature name##_Feature(Phase::phase, #name, name);       \
    static void name()

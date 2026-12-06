#pragma once

#include <cstdint>

// CPU time of the tracer's work on the render thread (PathTracingTiming = 1), logged with the GPU passes'
// (pt_backend_timing.cpp)
namespace pt::Timing
{
    enum Cpu : uint32_t
    {
        Cpu_Raster,        // the raster layers' redraws of the game's draws
        Cpu_Capture,       // capturing the game's draws for the scene, the dynamic ones' uploads included
        Cpu_Dynamic,       // gathering a dynamic draw's geometry, the two below included
        Cpu_Unwrap,        // asking D3D9On12 for a game buffer's D3D12 resource
        Cpu_Copy,          // copying a game buffer it will not hand over through Lock
        Cpu_Cookies,       // the projected spot lights' textures
        Cpu_Render,        // recording and submitting the traced frame, all of the below included
        Cpu_SlotWait,      // waiting for the frame slot's previous use to finish
        Cpu_Scene,         // the scene's geometry, acceleration structures and lights
        Cpu_Reconstruct,   // the reconstruction helper's handoff
        Cpu_Count
    };

    bool On();

    // Adds the time from construction to destruction to `which`
    class Span
    {
    public:
        explicit Span(Cpu which);
        ~Span();
        Span(const Span&) = delete;
        Span& operator=(const Span&) = delete;

    private:
        Cpu     which;
        int64_t start = 0;
    };
}

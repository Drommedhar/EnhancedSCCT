#include "stdafx.h"
#include "config.hpp"
#include "pt_backend_internal.hpp"
#include "pt_device.hpp"
#include "pt_timing.hpp"

// Time of the tracer's work (PathTracingTiming = 1): on the GPU a timestamp after each pass, read back when the frame's
// slot comes round again; on the CPU the spans of pt_timing.hpp. Averaged per frame and logged every few seconds. Off,
// it records nothing and creates nothing.

namespace
{
    using namespace pt::bk;

    Config::Value bPtTiming("Graphics", "PathTracingTiming", 0);

    constexpr uint32_t LogFrames = 300;
    constexpr double   LogSeconds = 5.0;

    struct Interval
    {
        Stamp from, to;
        const char* name;
    };
    constexpr Interval Intervals[] = {
        { Stamp_Begin, Stamp_Scene, "scene" },
        { Stamp_Scene, Stamp_Primary, "primary" },
        { Stamp_Primary, Stamp_Direct, "direct" },
        { Stamp_Direct, Stamp_IndirectDiffuse, "indirect diffuse" },
        { Stamp_IndirectDiffuse, Stamp_IndirectSpecular, "indirect specular" },
        { Stamp_IndirectSpecular, Stamp_Fog, "fog" },
        { Stamp_Fog, Stamp_CompositeBegin, "reconstruct" },
        { Stamp_CompositeBegin, Stamp_CompositeEnd, "composite" },
        { Stamp_Begin, Stamp_CompositeEnd, "total" },
    };
    constexpr size_t IntervalCount = std::size(Intervals);

    ID3D12QueryHeap* queries = nullptr;
    Buffer readback;
    double ticksToMs = 0.0;
    bool unavailable = false;
    uint32_t written[FramesInFlight] = {};   // bit per stamp recorded in that slot's frame
    bool resolved[FramesInFlight] = {};
    double sums[IntervalCount] = {};
    uint32_t frames = 0;
    LARGE_INTEGER logStart{};

    constexpr const char* CpuNames[pt::Timing::Cpu_Count] = { "raster", "capture", "dynamic", "unwrap", "copy", "cookies", "render", "slot wait", "scene", "reconstruct" };
    int64_t cpuTicks[pt::Timing::Cpu_Count] = {};
    uint32_t cpuFrames = 0;   // traced frames rendered since the last log

    double QpcMs(int64_t ticks)
    {
        static const double perTick = []
        {
            LARGE_INTEGER freq{};
            QueryPerformanceFrequency(&freq);
            return 1000.0 / static_cast<double>(freq.QuadPart);
        }();
        return static_cast<double>(ticks) * perTick;
    }

    bool Ready()
    {
        if (queries)
            return true;
        if (unavailable || bPtTiming == 0)
            return false;
        uint64_t frequency = 0;
        ID3D12CommandQueue* queue = pt::Device::Queue();
        D3D12_QUERY_HEAP_DESC desc{};
        desc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
        desc.Count = Stamp_Count * FramesInFlight;
        if (!queue || FAILED(queue->GetTimestampFrequency(&frequency)) || frequency == 0 ||
            FAILED(Dev()->CreateQueryHeap(&desc, __uuidof(ID3D12QueryHeap), reinterpret_cast<void**>(&queries))) ||
            !CreateBuffer(readback, sizeof(uint64_t) * desc.Count, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_FLAG_NONE,
                "timestamp readback"))
        {
            spdlog::warn("PathTracing: GPU timestamps are not available, timing is off");
            Drop(queries);
            unavailable = true;
            return false;
        }
        ticksToMs = 1000.0 / static_cast<double>(frequency);
        QueryPerformanceCounter(&logStart);
        return true;
    }

    void Log()
    {
        LARGE_INTEGER now{};
        QueryPerformanceCounter(&now);
        const double ms = QpcMs(now.QuadPart - logStart.QuadPart);
        logStart = now;

        const uint32_t traced = std::max(cpuFrames, 1u);
        std::string line = fmt::format("PathTracing: {:.2f} ms a frame ({:.1f} fps); GPU ms", ms / traced, 1000.0 * traced / std::max(ms, 1.0));
        for (size_t i = 0; i < IntervalCount; ++i)
        {
            line += fmt::format(" {} {:.2f}", Intervals[i].name, sums[i] / frames);
            sums[i] = 0.0;
        }
        line += "; CPU ms";
        for (uint32_t i = 0; i < pt::Timing::Cpu_Count; ++i)
        {
            line += fmt::format(" {} {:.2f}", CpuNames[i], QpcMs(cpuTicks[i]) / traced);
            cpuTicks[i] = 0;
        }
        spdlog::info(line);
        frames = 0;
        cpuFrames = 0;
    }
}

void pt::bk::TimeStamp(List* list, Stamp stamp)
{
    if (!Ready())
        return;
    list->EndQuery(queries, D3D12_QUERY_TYPE_TIMESTAMP, Slot() * Stamp_Count + stamp);
    written[Slot()] |= 1u << stamp;
}

void pt::bk::TimingResolve(List* list)
{
    const uint32_t slot = Slot();
    if (!queries || written[slot] == 0)
        return;
    // One stamp at a time: resolving one this frame did not write is undefined
    for (uint32_t s = 0; s < Stamp_Count; ++s)
    {
        const uint32_t index = slot * Stamp_Count + s;
        if (written[slot] & (1u << s))
            list->ResolveQueryData(queries, D3D12_QUERY_TYPE_TIMESTAMP, index, 1, readback.resource, index * sizeof(uint64_t));
    }
    resolved[slot] = true;
}

void pt::bk::TimingCollect()
{
    const uint32_t slot = Slot();
    const uint32_t stamps = written[slot];
    const bool complete = resolved[slot];
    written[slot] = 0;
    resolved[slot] = false;
    if (!queries || !complete)
        return;

    uint64_t ticks[Stamp_Count]{};
    void* mapped = nullptr;
    const D3D12_RANGE range{ slot * Stamp_Count * sizeof(uint64_t), (slot + 1) * Stamp_Count * sizeof(uint64_t) };
    if (FAILED(readback.resource->Map(0, &range, &mapped)) || !mapped)
        return;
    std::memcpy(ticks, static_cast<const uint8_t*>(mapped) + range.Begin, sizeof(ticks));
    const D3D12_RANGE none{ 0, 0 };
    readback.resource->Unmap(0, &none);

    const uint32_t all = (1u << Stamp_Count) - 1u;
    if (stamps != all)
        return;
    for (size_t i = 0; i < IntervalCount; ++i)
    {
        const uint64_t from = ticks[Intervals[i].from], to = ticks[Intervals[i].to];
        sums[i] += to > from ? static_cast<double>(to - from) * ticksToMs : 0.0;
    }
    // Every LogFrames frames, or every LogSeconds when frames are slow
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (++frames >= LogFrames || QpcMs(now.QuadPart - logStart.QuadPart) >= LogSeconds * 1000.0)
        Log();
}

void pt::bk::TimingShutdown()
{
    Drop(queries);
    Release(readback);
    std::fill(std::begin(written), std::end(written), 0u);
    std::fill(std::begin(resolved), std::end(resolved), false);
    frames = 0;
    std::fill(std::begin(sums), std::end(sums), 0.0);
    cpuFrames = 0;
    std::fill(std::begin(cpuTicks), std::end(cpuTicks), 0);
}

bool pt::Timing::On()
{
    return bPtTiming != 0;
}

pt::Timing::Span::Span(Cpu which) : which(which)
{
    if (!On())
        return;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    start = now.QuadPart;
}

pt::Timing::Span::~Span()
{
    if (start == 0)
        return;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    cpuTicks[which] += now.QuadPart - start;
    cpuFrames += which == Cpu_Render;
}

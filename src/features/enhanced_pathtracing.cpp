#include "stdafx.h"
#include "enhanced_pathtracing.hpp"
#include "enhanced_graphics.hpp"
#include "enhanced_page.hpp"
#include "pathtracing/pathtracing.hpp"
#include "pathtracing/pt_device.hpp"

// The Enhanced tab's Path tracing page: the path tracer's options a player sets (docs/PathTracing_Settings_Plan.md).
// Upscaler, quality, ray reconstruction, sharpness, bounces, samples, lighting, exposure, traced light level, relief,
// relief detail and volumetric fog; the rest of [PathTracing] is in the ini only. Its rows take effect on SAVE, as the
// rest of the settings do; LIGHTING, RELIEF and turning TRACED LIGHT LEVEL on are read when the game starts, and show
// RESTART until then (a dropdown in its button's text). The rows are greyed while PATH TRACING is unchecked on the
// Graphics page. With LIGHTING on EMISSIVE, TRACED LIGHT LEVEL shows ON and is greyed: the emissive lighting runs it
// whatever its own setting says (pt_light_level.cpp), which comes back with PLACED. RELIEF DETAIL sets how fine the
// relief chosen is (PathTracing.ReliefStepPixels for ON, ReliefTrianglePixels for TRIANGLES), and is greyed with
// RELIEF off. A slider's positions are whole steps from 0; the page maps them to the setting's values. A dropdown opens
// its list over the page with the page's catch-all behind it, and the catch-all closes it.

using namespace EnhancedPage;

namespace
{
    constexpr uint32_t P_EnhancedPathTracing = Crc32("P_EnhancedPathTracing");

    constexpr const wchar_t* Section = L"PathTracing";

    constexpr const wchar_t* UpscalerKeys[] = { L"UpscalerAuto", L"UpscalerFSR", L"UpscalerDLSS" };
    constexpr const wchar_t* QualityKeys[]  = { L"QualityNative", L"QualityQuality", L"QualityBalanced",
                                                L"QualityPerformance", L"QualityUltra" };
    constexpr const wchar_t* LightingKeys[] = { L"LightingPlaced", L"LightingEmissive" };
    constexpr const wchar_t* ReliefKeys[]   = { L"ReliefOff", L"ReliefOn", L"ReliefTriangles" };

    constexpr Row UpscalerRow     = { Crc32("L_PTUpscaler"), Crc32("B_PTUpscaler"), Crc32("Lst_PTUpscaler"), Section, L"Upscaler" };
    constexpr Row QualityRow      = { Crc32("L_PTQuality"), Crc32("B_PTQuality"), Crc32("Lst_PTQuality"), Section, L"Quality" };
    constexpr Row DenoiserRow     = { Crc32("L_PTDenoiser"), Crc32("B_PTDenoiser"), Crc32("L_PTDenoiserValue"), Section, L"Denoiser" };
    constexpr Row SharpnessRow    = { Crc32("L_PTSharpness"), Crc32("S_PTSharpness"), Crc32("L_PTSharpnessValue"), Section, L"Sharpness" };
    constexpr Row BouncesRow      = { Crc32("L_PTBounces"), Crc32("S_PTBounces"), Crc32("L_PTBouncesValue"), Section, L"Bounces" };
    constexpr Row SamplesRow      = { Crc32("L_PTSamples"), Crc32("S_PTSamples"), Crc32("L_PTSamplesValue"), Section, L"Samples" };
    constexpr Row LightingRow     = { Crc32("L_PTLighting"), Crc32("B_PTLighting"), Crc32("Lst_PTLighting"), Section, L"Lighting" };
    constexpr Row ExposureRow     = { Crc32("L_PTExposure"), Crc32("S_PTExposure"), Crc32("L_PTExposureValue"), Section, L"Exposure" };
    constexpr Row LightLevelRow   = { Crc32("L_PTLightLevel"), Crc32("B_PTLightLevel"), Crc32("L_PTLightLevelValue"), Section, L"LightLevel" };
    constexpr Row ReliefRow       = { Crc32("L_PTRelief"), Crc32("B_PTRelief"), Crc32("Lst_PTRelief"), Section, L"Relief" };
    constexpr Row ReliefDetailRow = { Crc32("L_PTReliefDetail"), Crc32("S_PTReliefDetail"), Crc32("L_PTReliefDetailValue"), Section, L"ReliefDetail" };
    constexpr Row FogRow          = { Crc32("L_PTFog"), Crc32("B_PTFog"), Crc32("L_PTFogValue"), Section, L"Fog" };

    constexpr const Row* Rows[] = { &UpscalerRow, &QualityRow, &DenoiserRow, &SharpnessRow, &BouncesRow, &SamplesRow, &LightingRow,
                                    &ExposureRow, &LightLevelRow, &ReliefRow, &ReliefDetailRow, &FogRow };
    constexpr const Row* DropdownRows[] = { &UpscalerRow, &QualityRow, &LightingRow, &ReliefRow };
    constexpr const Row* SliderRows[]   = { &SharpnessRow, &BouncesRow, &SamplesRow, &ExposureRow, &ReliefDetailRow };

    // The sliders' last positions (options_PC.mgm RANGEMAX; their range starts at 0)
    constexpr int SharpnessLast = 20;   // 0..100 % in steps of 5
    constexpr int BouncesLast   = 3;    // 1..4
    constexpr int SamplesLast   = 7;    // 1..8
    constexpr int ExposureLast  = 35;   // 0.25..2.00 in steps of 0.05
    constexpr int DetailLast    = 14;   // relief cells 4..0.5 pixels in steps of 0.25, triangles 8..1 in steps of 0.5

    // Positions and values. Relief detail goes from coarse (left) to fine (right)
    float SharpnessAt(int p) { return static_cast<float>(p * 5) / 100.0f; }
    float ExposureAt(int p)  { return static_cast<float>(25 + p * 5) / 100.0f; }
    float StepAt(int p)      { return static_cast<float>(16 - p) / 4.0f; }
    float TriangleAt(int p)  { return static_cast<float>(16 - p) / 2.0f; }

    int Position(float steps, int last)
    {
        return std::clamp(static_cast<int>(std::lround(steps)), 0, last);
    }

    // What the page shows; saved on SAVE. Sliders as their positions, dropdowns as their items
    struct Values
    {
        int  upscaler = 0;
        int  quality = 1;
        bool denoiser = true;
        int  sharpness = 5;        // 25 %
        int  bounces = 1;          // 2
        int  samples = 0;          // 1
        int  lighting = 0;         // placed
        int  exposure = 15;        // 1.00
        bool lightLevel = false;
        int  relief = 0;           // off
        int  reliefStep = 12;      // 1 pixel
        int  reliefTriangle = 12;  // 2 pixels
        bool fog = true;

        bool operator==(const Values&) const = default;
    };
    constexpr Values Defaults_{};   // the defaults in EnhancedSCCT.ini
    Values    g_shown;
    uint8_t*  g_handler = nullptr;  // the page's handler, as of its last Bind
    bool      g_tracerShown = false; // PATH TRACING on the Graphics page, as the rows were last greyed for
    Dropdowns g_dropdowns{ DropdownRows };

    uintptr_t g_baseOnEvent = 0;
    uintptr_t g_baseLocalize = 0;

    using OnEvent_t = bool(__thiscall*)(void* self, void* event);
    using Action_t  = void(__thiscall*)(void* self);

    Values Saved()
    {
        Values v;
        v.upscaler       = static_cast<int>(std::min<uint32_t>(PathTracing_Upscaler(), static_cast<uint32_t>(std::size(UpscalerKeys) - 1)));
        v.quality        = static_cast<int>(std::min<uint32_t>(PathTracing_UpscaleQuality(), static_cast<uint32_t>(std::size(QualityKeys) - 1)));
        v.denoiser       = PathTracing_Denoiser();
        v.sharpness      = Position(PathTracing_Sharpness() * 20.0f, SharpnessLast);
        v.bounces        = Position(static_cast<float>(PathTracing_Bounces()) - 1.0f, BouncesLast);
        v.samples        = Position(static_cast<float>(PathTracing_Samples()) - 1.0f, SamplesLast);
        v.lighting       = PathTracing_LightingEmissive() ? 1 : 0;
        v.exposure       = Position((PathTracing_Exposure() - 0.25f) * 20.0f, ExposureLast);
        v.lightLevel     = PathTracing_LightLevel();
        v.relief         = static_cast<int>(std::min<uint32_t>(PathTracing_Relief(), 2));
        v.reliefStep     = Position(16.0f - PathTracing_ReliefStepPixels() * 4.0f, DetailLast);
        v.reliefTriangle = Position(16.0f - PathTracing_ReliefTrianglePixels() * 2.0f, DetailLast);
        v.fog            = PathTracing_Fog();
        return v;
    }

    std::vector<std::wstring> Items(const Row* row)
    {
        std::span<const wchar_t* const> keys = row == &UpscalerRow ? std::span<const wchar_t* const>(UpscalerKeys)
                                             : row == &QualityRow  ? std::span<const wchar_t* const>(QualityKeys)
                                             : row == &LightingRow ? std::span<const wchar_t* const>(LightingKeys)
                                                                   : std::span<const wchar_t* const>(ReliefKeys);
        std::vector<std::wstring> items;
        for (auto key : keys)
            items.push_back(Text(Section, key));
        return items;
    }

    int& Picked(const Row* row, Values& v)
    {
        return row == &UpscalerRow ? v.upscaler : row == &QualityRow ? v.quality : row == &LightingRow ? v.lighting : v.relief;
    }

    // The relief detail slider sets the relief chosen: its cells, or with TRIANGLES its triangles
    int& Detail(Values& v)
    {
        return v.relief == 2 ? v.reliefTriangle : v.reliefStep;
    }

    int& SliderPosition(const Row* row, Values& v)
    {
        return row == &SharpnessRow ? v.sharpness : row == &BouncesRow ? v.bounces : row == &SamplesRow ? v.samples
             : row == &ExposureRow  ? v.exposure  : Detail(v);
    }

    int SliderLast(const Row* row)
    {
        return row == &SharpnessRow ? SharpnessLast : row == &BouncesRow ? BouncesLast : row == &SamplesRow ? SamplesLast
             : row == &ExposureRow  ? ExposureLast  : DetailLast;
    }

    std::wstring SliderText(const Row* row, const Values& v)
    {
        if (row == &SharpnessRow)
            return std::format(L"{}%", v.sharpness * 5);
        if (row == &BouncesRow)
            return std::to_wstring(v.bounces + 1);
        if (row == &SamplesRow)
            return std::to_wstring(v.samples + 1);
        if (row == &ExposureRow)
            return std::format(L"{:.2f}", ExposureAt(v.exposure));
        const float pixels = v.relief == 2 ? TriangleAt(v.reliefTriangle) : StepAt(v.reliefStep);
        return std::format(L"{} {}", pixels, Text(Section, L"Pixels"));
    }

    // The light level as it runs after a SAVE now: its hooks are in from the start of the game or not at all, and the
    // emissive lighting the game started with keeps it on
    bool LightLevelAfterSave(const Values& v)
    {
        return PathTracing_LightLevelRunning() && (v.lightLevel || PathTracing_LightingEmissiveAtStart());
    }

    void ShowAll(uint8_t* handler)
    {
        const bool active = pt::Device::Active();
        const std::wstring restart = L" (" + Text(Section, L"Restart") + L")";

        for (auto row : DropdownRows)
        {
            const int picked = Picked(row, g_shown);
            const auto items = Items(row);
            if (picked < 0 || picked >= static_cast<int>(items.size()))
                continue;
            bool restarts = false;
            if (row == &LightingRow)
                restarts = active && (g_shown.lighting == 1) != (PathTracing_LightingEmissiveAtStart() && PathTracing_LightLevelRunning());
            else if (row == &ReliefRow)
                restarts = active && static_cast<uint32_t>(g_shown.relief) != PathTracing_ReliefRunning();
            SetLabel(handler, row->control, restarts ? items[picked] + restart : items[picked]);
            SelectItem(handler, row->other, picked);
        }

        for (auto row : SliderRows)
        {
            SetSlider(handler, row->control, SliderPosition(row, g_shown));
            SetText(handler, row->other, SliderText(row, g_shown));
        }

        auto check = [handler](const Row& row, bool checked, bool restarts) {
            SetChecked(handler, row.control, checked);
            SetText(handler, row.other, restarts ? Text(Section, L"Restart") : OnOff(checked));
        };
        check(DenoiserRow, g_shown.denoiser, false);
        check(FogRow, g_shown.fog, false);
        // Emissive runs the light level whatever the row says: it shows ON
        const bool emissive = g_shown.lighting == 1;
        const bool lightLevel = g_shown.lightLevel || emissive;
        check(LightLevelRow, lightLevel, active && lightLevel != LightLevelAfterSave(g_shown));

        g_tracerShown = EnhancedGraphics_PathTracingShown();
        for (auto row : Rows)
            Enable(handler, row->control, g_tracerShown);
        Enable(handler, LightLevelRow.control, g_tracerShown && !emissive);
        Enable(handler, ReliefDetailRow.control, g_tracerShown && g_shown.relief != 0);
    }

    void Changed(uint8_t* handler)
    {
        ShowAll(handler);
        SetModified(handler, !(g_shown == Saved()));
    }

    bool __fastcall OnBind(uint8_t* self, void*)
    {
        g_handler = self;
        return EnhancedPage::Bind(self, P_EnhancedPathTracing);
    }

    void __fastcall OnLocalize(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_baseLocalize)(self);
        for (auto row : Rows)
            EnhancedPage::Localize(self, row->label, row->section, row->key);
        LocalizeBar(self);
    }

    void __fastcall Refresh(uint8_t* self, void*)
    {
        g_dropdowns.Close(self);
        for (auto row : DropdownRows)
            FillList(self, row->other, Items(row));
        g_shown = Saved();
        ShowAll(self);
        SetModified(self, false);
    }

    void __fastcall Apply(uint8_t* self, void*)
    {
        // Only what the page changed: a value set in the ini between the sliders' steps stays as it is
        const Values saved = Saved();
        const Values& v = g_shown;
        if (v.upscaler != saved.upscaler)
            PathTracing_SetUpscaler(static_cast<uint32_t>(v.upscaler));
        if (v.quality != saved.quality)
            PathTracing_SetUpscaleQuality(static_cast<uint32_t>(v.quality));
        if (v.denoiser != saved.denoiser)
            PathTracing_SetDenoiser(v.denoiser);
        if (v.sharpness != saved.sharpness)
            PathTracing_SetSharpness(SharpnessAt(v.sharpness));
        if (v.bounces != saved.bounces)
            PathTracing_SetBounces(static_cast<uint32_t>(v.bounces + 1));
        if (v.samples != saved.samples)
            PathTracing_SetSamples(static_cast<uint32_t>(v.samples + 1));
        if (v.lighting != saved.lighting)
            PathTracing_SetLightingEmissive(v.lighting == 1);
        if (v.exposure != saved.exposure)
            PathTracing_SetExposure(ExposureAt(v.exposure));
        if (v.lightLevel != saved.lightLevel)
            PathTracing_SetLightLevel(v.lightLevel);
        if (v.relief != saved.relief)
            PathTracing_SetRelief(static_cast<uint32_t>(v.relief));
        if (v.reliefStep != saved.reliefStep)
            PathTracing_SetReliefStepPixels(StepAt(v.reliefStep));
        if (v.reliefTriangle != saved.reliefTriangle)
            PathTracing_SetReliefTrianglePixels(TriangleAt(v.reliefTriangle));
        if (v.fog != saved.fog)
            PathTracing_SetFog(v.fog);

        // A setter that refused leaves its row as it is in effect
        g_shown = Saved();
        ShowAll(self);
        SetModified(self, false);
    }

    void __fastcall Defaults(uint8_t* self, void*)
    {
        g_dropdowns.Close(self);
        g_shown = Defaults_;
        Changed(self);
    }

    bool __fastcall OnEvent(uint8_t* self, void*, uint8_t* event)
    {
        const uint32_t id = Field<uint32_t>(event, Event_Id);

        const Row* picked = nullptr;
        int index = -1;
        if (g_dropdowns.OnEvent(self, id, UpscalerRow.control, picked, index))
        {
            if (picked && index >= 0 && index < static_cast<int>(Items(picked).size()))
            {
                Picked(picked, g_shown) = index;
                Changed(self);
            }
            return true;
        }

        for (auto row : SliderRows)
        {
            if (id != row->control)
                continue;
            if (Child(self, id))
            {
                SliderPosition(row, g_shown) = std::clamp(EnhancedPage::SliderPosition(self, id), 0, SliderLast(row));
                Changed(self);
            }
            Handled(self);
            return true;
        }

        for (auto [row, value] : { std::pair{ &DenoiserRow, &g_shown.denoiser }, std::pair{ &FogRow, &g_shown.fog },
                                   std::pair{ &LightLevelRow, &g_shown.lightLevel } })
        {
            if (id != row->control)
                continue;
            if (Child(self, id))
            {
                *value = Checked(self, id);
                Changed(self);
            }
            Handled(self);
            return true;
        }

        return reinterpret_cast<OnEvent_t>(g_baseOnEvent)(self, event);
    }
}

uint32_t EnhancedPathTracing_PageId()
{
    return P_EnhancedPathTracing;
}

bool EnhancedPathTracing_FillVTable(uintptr_t* vtable)
{
    if (!EnhancedPage::Resolve())
        return false;

    g_baseOnEvent  = vtable[Slot_OnEvent];
    g_baseLocalize = vtable[Slot_Localize];
    vtable[Slot_OnEvent]  = reinterpret_cast<uintptr_t>(&OnEvent);
    vtable[Slot_Bind]     = reinterpret_cast<uintptr_t>(&OnBind);
    vtable[Slot_Localize] = reinterpret_cast<uintptr_t>(&OnLocalize);
    vtable[Slot_Apply]    = reinterpret_cast<uintptr_t>(&Apply);
    vtable[Slot_Refresh]  = reinterpret_cast<uintptr_t>(&Refresh);
    vtable[Slot_Defaults] = reinterpret_cast<uintptr_t>(&Defaults);
    return true;
}

void EnhancedPathTracing_Shown(uint8_t* page)
{
    auto self = g_handler;
    if (!self || Field<uint8_t*>(self, Handler_Page) != page)
        return;

    // PATH TRACING checked or unchecked on the Graphics page since: the rows are greyed again
    if (EnhancedGraphics_PathTracingShown() != g_tracerShown)
        ShowAll(self);
}

#include "stdafx.h"
#include "enhanced_hdr.hpp"
#include "enhanced_page.hpp"
#include "pathtracing/pathtracing.hpp"

// The Enhanced tab's HDR page: HDR on or off, the peak, the scene's and the HUD's brightness and the highlights of the
// path tracer's HDR output (pt_hdr_output.cpp). Its rows take effect on SAVE, as the rest of the settings do; while the
// page is on top the output shows them already, saved or not, with a box to set the peak by: a symbol at the signal's
// most on a field at the peak setting, which the display shows apart only while the setting is below what it can show.
// A line under the rows tells why HDR does not show (path tracing off, the game in full screen, Windows' HDR off for the
// display). The brightness rows are sliders whose first position is automatic (peak, scene: what the display reports;
// HUD: the scene's); a slider's positions are whole steps from 0, which the page maps to nits.

using namespace EnhancedPage;

namespace
{
    constexpr uint32_t P_EnhancedHdr = Crc32("P_EnhancedHdr");
    constexpr uint32_t L_Status      = Crc32("L_HdrStatus");
    constexpr uint32_t L_Calibration = Crc32("L_HdrCalibration");

    constexpr const wchar_t* Section = L"Hdr";

    // The calibration box in the page's 640 x 480 units, under the text that explains it
    constexpr float CalibrationBox[4] = { 262.0f, 284.0f, 378.0f, 394.0f };

    constexpr Row OutputRow     = { Crc32("L_HdrOutput"), Crc32("B_HdrOutput"), Crc32("L_HdrOutputValue"), Section, L"Label" };
    constexpr Row PeakRow       = { Crc32("L_HdrPeak"), Crc32("S_HdrPeak"), Crc32("L_HdrPeakValue"), Section, L"Peak" };
    constexpr Row PaperRow      = { Crc32("L_HdrPaper"), Crc32("S_HdrPaper"), Crc32("L_HdrPaperValue"), Section, L"Paper" };
    constexpr Row UiRow         = { Crc32("L_HdrUi"), Crc32("S_HdrUi"), Crc32("L_HdrUiValue"), Section, L"Ui" };
    constexpr Row HighlightsRow = { Crc32("L_HdrHighlights"), Crc32("S_HdrHighlights"), Crc32("L_HdrHighlightsValue"), Section, L"Highlights" };

    constexpr const Row* Rows[]       = { &OutputRow, &PeakRow, &PaperRow, &UiRow, &HighlightsRow };
    constexpr const Row* SliderRows[] = { &PeakRow, &PaperRow, &UiRow, &HighlightsRow };

    // The sliders' last positions (options_PC.mgm RANGEMAX; their range starts at 0). Position 0 is automatic (peak,
    // paper) or the scene's (HUD), and highlights off
    constexpr int PeakLast       = 17;   // 400..2000 nits in steps of 100
    constexpr int PaperLast      = 33;   // 80..400 nits in steps of 10
    constexpr int HighlightsLast = 40;   // 0..200 % in steps of 5

    float PeakAt(int p)       { return p > 0 ? static_cast<float>(300 + p * 100) : 0.0f; }
    float PaperAt(int p)      { return p > 0 ? static_cast<float>(70 + p * 10) : 0.0f; }
    float HighlightsAt(int p) { return static_cast<float>(p * 5) / 100.0f; }

    int PeakPosition(float nits)  { return nits > 0.0f ? std::clamp(static_cast<int>(std::lround((nits - 300.0f) / 100.0f)), 1, PeakLast) : 0; }
    int PaperPosition(float nits) { return nits > 0.0f ? std::clamp(static_cast<int>(std::lround((nits - 70.0f) / 10.0f)), 1, PaperLast) : 0; }
    int HighlightsPosition(float h) { return std::clamp(static_cast<int>(std::lround(h * 20.0f)), 0, HighlightsLast); }

    uintptr_t g_baseOnEvent = 0;
    uintptr_t g_baseLocalize = 0;

    using OnEvent_t = bool(__thiscall*)(void* self, void* event);
    using Action_t  = void(__thiscall*)(void* self);

    uint8_t* g_handler = nullptr;   // the page's handler, as of its last Bind

    // What the page shows; saved on SAVE. Slider positions
    struct Values
    {
        bool on = false;
        int  peak = 0;
        int  paper = 0;
        int  ui = 0;
        int  highlights = 20;   // 100%

        bool operator==(const Values&) const = default;
    };
    constexpr Values Defaults_{};   // the defaults in EnhancedSCCT.ini
    Values g_shown;
    float  g_peakShown = -1.0f;   // the display's peak, as last shown in the AUTO text
    std::wstring g_statusShown, g_calibrationShown;

    Values FromLook(const PathTracingHdrLook& look)
    {
        Values v;
        v.on = look.on;
        v.peak = PeakPosition(look.peak);
        v.paper = PaperPosition(look.paper);
        v.ui = PaperPosition(look.ui);
        v.highlights = HighlightsPosition(look.highlights);
        return v;
    }

    PathTracingHdrLook ToLook(const Values& v)
    {
        PathTracingHdrLook look;
        look.on = v.on;
        look.peak = PeakAt(v.peak);
        look.paper = PaperAt(v.paper);
        look.ui = PaperAt(v.ui);
        look.highlights = HighlightsAt(v.highlights);
        return look;
    }

    Values Saved()
    {
        return FromLook(PathTracing_HdrSaved());
    }

    int& Position(const Row* row, Values& v)
    {
        return row == &PeakRow ? v.peak : row == &PaperRow ? v.paper : row == &UiRow ? v.ui : v.highlights;
    }

    int Last(const Row* row)
    {
        return row == &PeakRow ? PeakLast : row == &HighlightsRow ? HighlightsLast : PaperLast;
    }

    std::wstring NitsText(float nits)
    {
        return std::format(L"{} {}", static_cast<int>(nits), Text(Section, L"Nits"));
    }

    std::wstring AutoText(float display)
    {
        return display > 0.0f ? std::format(L"{} ({})", Text(Section, L"Auto"), static_cast<int>(std::lround(display))) : Text(Section, L"Auto");
    }

    std::wstring ValueText(const Row* row, const Values& v)
    {
        if (row == &HighlightsRow)
            return v.highlights == 0 ? Text(Section, L"Off") : std::format(L"{}%", v.highlights * 5);
        if (row == &PeakRow)
            return v.peak > 0 ? NitsText(PeakAt(v.peak)) : AutoText(PathTracing_HdrDisplayPeak());
        const int p = row == &PaperRow ? v.paper : v.ui;
        if (p > 0)
            return NitsText(PaperAt(p));
        return row == &UiRow ? Text(Section, L"Same") : AutoText(PathTracing_HdrDisplayWhite());
    }

    void ShowAll(uint8_t* handler)
    {
        g_peakShown = PathTracing_HdrDisplayPeak();
        SetChecked(handler, OutputRow.control, g_shown.on);
        SetText(handler, OutputRow.other, OnOff(g_shown.on));
        for (auto row : SliderRows)
        {
            SetSlider(handler, row->control, Position(row, g_shown));
            SetText(handler, row->other, ValueText(row, g_shown));
        }
    }

    void Changed(uint8_t* handler)
    {
        ShowAll(handler);
        SetModified(handler, !(g_shown == Saved()));
    }

    void SetLine(uint8_t* handler, uint32_t id, const std::wstring& text, std::wstring& shown)
    {
        if (text == shown || !Child(handler, id))
            return;
        SetText(handler, id, text);
        shown = text;
    }

    bool __fastcall OnBind(uint8_t* self, void*)
    {
        g_handler = self;
        return EnhancedPage::Bind(self, P_EnhancedHdr);
    }

    void __fastcall OnLocalize(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_baseLocalize)(self);
        for (auto row : Rows)
            EnhancedPage::Localize(self, row->label, row->section, row->key);
        LocalizeBar(self);
        g_statusShown.clear();
        g_calibrationShown.clear();
    }

    void __fastcall Refresh(uint8_t* self, void*)
    {
        g_shown = Saved();
        ShowAll(self);
        SetModified(self, false);
    }

    void __fastcall Apply(uint8_t* self, void*)
    {
        const Values saved = Saved();
        const Values& v = g_shown;
        if (!(v == saved))
        {
            // Only what the page changed: a value set in the ini between the sliders' steps stays as it is
            PathTracingHdrLook look = PathTracing_HdrSaved();
            look.on = v.on;
            if (v.peak != saved.peak)
                look.peak = PeakAt(v.peak);
            if (v.paper != saved.paper)
                look.paper = PaperAt(v.paper);
            if (v.ui != saved.ui)
                look.ui = PaperAt(v.ui);
            if (v.highlights != saved.highlights)
                look.highlights = HighlightsAt(v.highlights);
            PathTracing_SetHdrLook(look);
        }
        // A setting that was not written stays as it is in effect
        g_shown = Saved();
        ShowAll(self);
        SetModified(self, false);
    }

    void __fastcall Defaults(uint8_t* self, void*)
    {
        g_shown = Defaults_;
        Changed(self);
    }

    bool __fastcall OnEvent(uint8_t* self, void*, uint8_t* event)
    {
        const uint32_t id = Field<uint32_t>(event, Event_Id);

        for (auto row : SliderRows)
        {
            if (id != row->control)
                continue;
            if (Child(self, id))
            {
                Position(row, g_shown) = std::clamp(SliderPosition(self, id), 0, Last(row));
                Changed(self);
            }
            Handled(self);
            return true;
        }

        if (id == OutputRow.control)
        {
            if (Child(self, id))
            {
                g_shown.on = Checked(self, id);
                Changed(self);
            }
            Handled(self);
            return true;
        }

        return reinterpret_cast<OnEvent_t>(g_baseOnEvent)(self, event);
    }
}

uint32_t EnhancedHdr_PageId()
{
    return P_EnhancedHdr;
}

bool EnhancedHdr_FillVTable(uintptr_t* vtable)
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

void EnhancedHdr_Shown(uint8_t* page)
{
    auto self = g_handler;
    if (!self || Field<uint8_t*>(self, Handler_Page) != page)
        return;

    // The display's peak became known (it is read while HDR runs or this page is on top): the AUTO text shows it
    if (PathTracing_HdrDisplayPeak() != g_peakShown)
        ShowAll(self);

    const auto state = PathTracing_HdrState();
    PathTracingHdrLook look = ToLook(g_shown);
    look.calibrate = g_shown.on && state == PathTracingHdrState::Ready;
    std::copy_n(CalibrationBox, 4, look.calRect);
    PathTracing_HdrPreview(look);

    const wchar_t* statusKey = state == PathTracingHdrState::NoPathTracing ? L"StatusNoPathTracing"
                             : state == PathTracingHdrState::FullScreen    ? L"StatusFullScreen"
                             : state == PathTracingHdrState::DisplayNotHdr ? L"StatusDisplay"
                             : state == PathTracingHdrState::Failed        ? L"StatusFailed" : nullptr;
    SetLine(self, L_Status, statusKey ? Text(Section, statusKey) : std::wstring(), g_statusShown);
    SetLine(self, L_Calibration, look.calibrate ? Text(Section, L"Calibration") : std::wstring(), g_calibrationShown);
}

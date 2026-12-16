#include "stdafx.h"
#include "game_ui.hpp"
#include "enhanced_graphics.hpp"
#include "enhanced_page.hpp"
#include "config.hpp"
#include "pathtracing/pathtracing.hpp"
#include "pathtracing/pt_device.hpp"
#include "pathtracing/pt_runtime_files.hpp"
#include "smaa.hpp"
#include "turn_off_distance.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_graphics.hpp"

// The Enhanced tab's Graphics page: PATH TRACING, SMAA and SHADOW DISTANCE. Path tracing's own options are on the Path
// tracing page (enhanced_pathtracing.cpp), HDR's on the HDR page (enhanced_hdr.cpp); the bar at the bottom leads to them.
// Its rows take effect on SAVE, as the rest of the settings do. PATH TRACING is read when the game starts: its value
// shows RESTART until then. With PATH TRACING checked, SMAA and SHADOW DISTANCE are greyed (the traced image has
// neither); with it unchecked, the Path tracing page's rows are. A dropdown opens its list over the page with the page's
// catch-all behind it, and the catch-all closes it.
// The first time PATH TRACING is checked, a YES / NO box says it is still a work in progress; NO unchecks it, YES
// keeps it checked and the box is not shown again (PathTracing.NoticeAccepted).
// Path tracing's upscaler files may not ship with the mod: with PATH TRACING checked and them missing, a box offers to
// download them from AMD's or NVIDIA's own release (pt_runtime_files.cpp); the label shows the progress, and once they
// are in place a box offers to restart the game. Boxes open from the page's tick, never from inside another box.

using namespace EnhancedPage;

namespace
{
    constexpr uint32_t P_EnhancedGraphics = Crc32("P_EnhancedGraphics");

    constexpr const wchar_t* PtSection = L"PathTracing";

    constexpr float Distances[] = { 1.0f, 2.0f, 4.0f, 8.0f };   // TurnOffDistanceScale

    constexpr Row PathTracingRow = { Crc32("L_PathTracing"), Crc32("B_PathTracing"), Crc32("L_PathTracingValue"), PtSection, L"Label" };
    constexpr Row SmaaRow        = { Crc32("L_SMAA"), Crc32("B_SMAA"), Crc32("L_SMAAValue"), L"SMAA", L"Label" };
    constexpr Row DistanceRow    = { Crc32("L_ShadowDistance"), Crc32("B_ShadowDistance"), Crc32("Lst_ShadowDistance"), L"ShadowDistance", L"Label" };

    constexpr const Row* Rows[]       = { &PathTracingRow, &SmaaRow, &DistanceRow };
    constexpr const Row* DropdownRows[] = { &DistanceRow };
    constexpr const Row* RasterRows[] = { &SmaaRow, &DistanceRow };

    // The settings handler's message box listener, thiscall(box id), RET 4: slot 0 for YES, slot 1 for NO
    constexpr ptrdiff_t Handler_BoxListener = 0x10;
    constexpr size_t    ListenerSlots = 3;
    constexpr int       Box_Warning = 0x7E01;   // ours; the stock pages' boxes are 0x12D and the like
    constexpr int       Box_Download = 0x7E02;
    constexpr int       Box_Restart = 0x7E03;
    constexpr int       Box_YesNo   = 8;

    struct BoxText
    {
        const wchar_t* data;
        int            count;   // with the terminator
        int            capacity;
    };
    using MsgBox_t = char(__thiscall*)(void* menus, int id, const BoxText* title, const BoxText* message, int flags, int unknown,
                                       void* listener, const BoxText* accept, const BoxText* cancel, int, int, int);

    Config::Value bPtWarned("PathTracing", "NoticeAccepted", 0);

    int          g_pendingBox = 0;          // opened at the page's next tick
    bool         g_restartOffered = false;
    uint8_t*     g_handler = nullptr;       // the page's handler, as of its last Bind
    std::wstring g_labelShown;              // the PATH TRACING label as last set

    uintptr_t g_listenerVTable[ListenerSlots]{};
    uintptr_t g_baseListener[ListenerSlots]{};
    uintptr_t g_baseOnEvent = 0;
    uintptr_t g_baseLocalize = 0;
    MsgBox_t  g_msgBox = nullptr;

    using OnEvent_t = bool(__thiscall*)(void* self, void* event);
    using Action_t  = void(__thiscall*)(void* self);

    // What the page shows; saved on SAVE
    struct Values
    {
        bool pathTracing = false;
        bool smaa = false;
        int  distance = 0;    // index into Distances

        bool operator==(const Values&) const = default;
    };
    constexpr Values Defaults_{};   // the defaults in EnhancedSCCT.ini
    Values g_shown;
    bool   g_bound = false;        // g_shown is the page's (Refresh has run)
    Dropdowns g_dropdowns{ DropdownRows };

    int Nearest(float value)
    {
        int best = 0;
        for (int i = 1; i < static_cast<int>(std::size(Distances)); ++i)
            if (std::abs(Distances[i] - value) < std::abs(Distances[best] - value))
                best = i;
        return best;
    }

    Values Saved()
    {
        Values v;
        v.pathTracing = PathTracing_Setting() && pt::Device::Supported();
        v.smaa        = Smaa_Enabled();
        v.distance    = Nearest(TurnOffDistance_Scale());
        return v;
    }

    std::vector<std::wstring> DistanceItems()
    {
        std::vector<std::wstring> items;
        for (float d : Distances)
            items.push_back(std::format(L"{}X", d));
        return items;
    }

    void ShowCheck(uint8_t* handler, const Row& row, bool checked, bool restart = false)
    {
        SetChecked(handler, row.control, checked);
        SetText(handler, row.other, restart ? Text(PtSection, L"Restart") : OnOff(checked));
    }

    void ShowAll(uint8_t* handler)
    {
        const bool supported = pt::Device::Supported();
        if (!supported)
            g_shown.pathTracing = false;

        const bool filesNew = PtFiles_Status().state == PtFilesState::Done;
        ShowCheck(handler, PathTracingRow, g_shown.pathTracing,
            g_shown.pathTracing != pt::Device::Active() || (g_shown.pathTracing && filesNew));
        ShowCheck(handler, SmaaRow, g_shown.smaa);
        const auto items = DistanceItems();
        SetLabel(handler, DistanceRow.control, items[g_shown.distance]);
        SelectItem(handler, DistanceRow.other, g_shown.distance);

        Enable(handler, PathTracingRow.control, supported);
        for (auto row : RasterRows)
            Enable(handler, row->control, !g_shown.pathTracing);
    }

    void Changed(uint8_t* handler)
    {
        ShowAll(handler);
        SetModified(handler, !(g_shown == Saved()));
    }

    bool FilesMissing()
    {
        const auto state = PtFiles_Status().state;
        return state == PtFilesState::Missing || state == PtFilesState::Failed;
    }

    // What checking PATH TRACING asks next: the work-in-progress notice once, then the download if the files are missing
    void AskNext()
    {
        if (bPtWarned == 0)
            g_pendingBox = Box_Warning;
        else if (FilesMissing())
            g_pendingBox = Box_Download;
    }

    void Replace(std::wstring& text, std::wstring_view token, std::wstring_view value)
    {
        for (size_t at = text.find(token); at != std::wstring::npos; at = text.find(token, at + value.size()))
            text.replace(at, token.size(), value);
    }

    std::array<std::wstring, 4> BoxLabels(int box)
    {
        const wchar_t* titleKey = box == Box_Warning ? L"WarnTitle" : box == Box_Download ? L"DownloadTitle" : L"RestartTitle";
        const wchar_t* textKey = box == Box_Warning ? L"WarnText" : box == Box_Download ? L"DownloadText" : L"RestartText";
        auto message = Text(PtSection, textKey);
        if (box == Box_Download)
        {
            const std::wstring_view vendor = PtFiles_Vendor();
            Replace(message, L"%VENDOR%", vendor);
            Replace(message, L"%MB%", std::to_wstring(PtFiles_DownloadMB()));
            Replace(message, L"%SOURCE%", vendor == L"NVIDIA" ? L"github.com/NVIDIA-RTX/Streamline" :
                L"github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK");
        }
        return {Text(PtSection, titleKey), std::move(message), Text(L"MESSAGEBOX", L"Yes", L"Localization\\System"),
            Text(L"MESSAGEBOX", L"No", L"Localization\\System")};
    }

    bool OpenBox(uint8_t* self, int box)
    {
        if (!g_msgBox)
            return false;

        const auto labels = BoxLabels(box);
        BoxText texts[4];
        std::transform(labels.begin(), labels.end(), texts, [](const auto& text) {
            const int count = static_cast<int>(text.size()) + 1;
            return BoxText{text.c_str(), count, count};
        });
        return g_msgBox(Field<void*>(self, Handler_Menus), box, &texts[0], &texts[1], Box_YesNo, 1,
            self + Handler_BoxListener, &texts[2], &texts[3], 0, 0, 0) != 0;
    }

    void __fastcall Apply(uint8_t* self, void*);

    // YES / NO on one of the page's boxes; the listener sits inside the handler
    void Answer(uint8_t* listener, int box, bool yes)
    {
        auto self = listener - Handler_BoxListener;
        if (box != Box_Warning && box != Box_Download && box != Box_Restart)
        {
            reinterpret_cast<void(__thiscall*)(void*, int)>(g_baseListener[yes ? 0 : 1])(listener, box);
            return;
        }

        if (box == Box_Restart)
        {
            if (yes)
            {
                Apply(self, nullptr);
                PtFiles_Restart();
            }
            return;
        }

        if (!yes)
            g_shown.pathTracing = false;
        else if (box == Box_Warning)
        {
            if (EnhancedGraphics_AcceptTracingNotice()) AskNext();
            else g_shown.pathTracing = false;
        }
        else
            PtFiles_StartDownload();

        Changed(self);
        Focus(self, PathTracingRow.control);
    }

    void __fastcall AnswerYes(uint8_t* listener, void*, int box) { Answer(listener, box, true); }
    void __fastcall AnswerNo(uint8_t* listener, void*, int box) { Answer(listener, box, false); }

    // The PATH TRACING label tells how its files stand
    void ShowFiles(uint8_t* handler)
    {
        const auto files = PtFiles_Status();
        std::wstring label = Text(PtSection, L"Label");
        if (files.state == PtFilesState::Downloading)
            label += std::format(L" ({} {}%)", Text(PtSection, L"Downloading"), files.percent);
        else if (files.state == PtFilesState::Failed)
            label += L" (" + Text(PtSection, L"DownloadFailed") + L")";
        else if (files.state == PtFilesState::Missing && g_shown.pathTracing)
            label += L" (" + Text(PtSection, L"FilesMissing") + L")";
        if (label == g_labelShown || !Child(handler, PathTracingRow.label))
            return;
        SetText(handler, PathTracingRow.label, label);
        g_labelShown = label;
    }

    void BindListener(uint8_t* self)
    {
        auto& listener = Field<uintptr_t*>(self, Handler_BoxListener);
        if (listener && listener != g_listenerVTable)
        {
            std::copy_n(listener, ListenerSlots, g_baseListener);
            std::copy_n(listener, ListenerSlots, g_listenerVTable);
            g_listenerVTable[0] = reinterpret_cast<uintptr_t>(&AnswerYes);
            g_listenerVTable[1] = reinterpret_cast<uintptr_t>(&AnswerNo);
            listener = g_listenerVTable;
        }
    }

    bool __fastcall OnBind(uint8_t* self, void*)
    {
        g_handler = self;
        BindListener(self);
        return EnhancedPage::Bind(self, P_EnhancedGraphics);
    }

    void __fastcall OnLocalize(uint8_t* self, void*)
    {
        reinterpret_cast<Action_t>(g_baseLocalize)(self);
        for (auto row : Rows)
            EnhancedPage::Localize(self, row->label, row->section, row->key);
        LocalizeBar(self);
        g_labelShown.clear();
    }

    void __fastcall Refresh(uint8_t* self, void*)
    {
        g_dropdowns.Close(self);
        FillList(self, DistanceRow.other, DistanceItems());
        g_shown = Saved();
        g_bound = true;
        ShowAll(self);
        SetModified(self, false);

        // Path tracing on without its files: the download is offered when the page shows
        if (g_shown.pathTracing && FilesMissing())
            AskNext();
    }

    void __fastcall Apply(uint8_t* self, void*)
    {
        const Values saved = Saved();
        const Values& v = g_shown;
        if (v.pathTracing != saved.pathTracing)
            PathTracing_Set(v.pathTracing);
        if (v.smaa != saved.smaa)
            Smaa_Set(v.smaa);
        if (v.distance != saved.distance)
            TurnOffDistance_Set(Distances[v.distance]);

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
        if (g_dropdowns.OnEvent(self, id, PathTracingRow.control, picked, index))
        {
            if (picked == &DistanceRow && index >= 0 && index < static_cast<int>(std::size(Distances)))
            {
                g_shown.distance = index;
                Changed(self);
            }
            return true;
        }

        for (auto [row, value] : { std::pair{ &PathTracingRow, &g_shown.pathTracing }, std::pair{ &SmaaRow, &g_shown.smaa } })
        {
            if (id != row->control)
                continue;
            if (Child(self, id))
            {
                *value = Checked(self, id);
                Changed(self);
                if (row == &PathTracingRow && *value)
                    AskNext();
            }
            Handled(self);
            return true;
        }

        return reinterpret_cast<OnEvent_t>(g_baseOnEvent)(self, event);
    }
}

uint32_t EnhancedGraphics_PageId()
{
    return P_EnhancedGraphics;
}

bool EnhancedGraphics_PathTracingShown()
{
    return g_bound ? g_shown.pathTracing : Saved().pathTracing;
}

bool EnhancedGraphics_FillVTable(uintptr_t* vtable)
{
    if (!EnhancedPage::Resolve())
        return false;

    auto msgBox = hook::pattern("8B 44 24 2C 8B 54 24 28 50 8B 44 24 28");
    if (msgBox.size() == 1)
        g_msgBox = reinterpret_cast<MsgBox_t>(msgBox.get_first(0));
    else
        spdlog::error("EnhancedGraphics: message box not found ({}), PATH TRACING is checked without the warning", msgBox.size());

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

void EnhancedGraphics_Shown(uint8_t* page)
{
    if (GameUI::GraphicsActive()) return;
    auto self = g_handler;
    if (!self || Field<uint8_t*>(self, Handler_Page) != page)
        return;

    ShowFiles(self);

    // The download's end is shown once: a restart loads the files
    static PtFilesState last = PtFilesState::Missing;
    const auto state = PtFiles_Status().state;
    if (state != last)
    {
        last = state;
        ShowAll(self);
        if (state == PtFilesState::Done && !g_restartOffered)
        {
            g_restartOffered = true;
            g_pendingBox = Box_Restart;
        }
    }

    if (g_pendingBox)
        OpenBox(self, std::exchange(g_pendingBox, 0));
}

bool EnhancedGraphics_TracingNoticeAccepted()
{
    return bPtWarned != 0;
}

bool EnhancedGraphics_AcceptTracingNotice()
{
    auto warned = bPtWarned;
    warned.value = 1.0f;
    if (!Config::Write(warned))
    {
        spdlog::warn("PathTracing: could not save NoticeAccepted to EnhancedSCCT.ini");
        return false;
    }
    bPtWarned.value = warned.value;
    return true;
}

// The Graphics page's prompts in the presenter (game_ui_graphics.cpp). The modal's fields are short: the presenter's
// own texts (Modal*) fit them, and a text that does not fit or is missing falls back to English.
void EnhancedGraphics_TracingModal(ee::gameui::graphics::TracingPrompt prompt, ee::gameui::graphics::TracingModal& view)
{
    using ee::gameui::graphics::TracingPrompt;
    auto copy = []<size_t N>(char (&out)[N], const std::wstring& text, const char* fallback) {
        if (text.empty() || text.starts_with(L"<?") || !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.c_str(), -1,
            out, static_cast<int>(N), nullptr, nullptr))
            strcpy_s(out, N, fallback);
    };
    const std::wstring vendor = PtFiles_Vendor();
    const std::string vendorUtf8 = vendor == L"NVIDIA" ? "NVIDIA" : "AMD";
    const auto files = PtFiles_Status();
    auto text = [&](const wchar_t* key) {
        auto message = Text(PtSection, key);
        Replace(message, L"%VENDOR%", vendor);
        Replace(message, L"%MB%", std::to_wstring(PtFiles_DownloadMB()));
        Replace(message, L"%PERCENT%", std::to_wstring(files.percent));
        return message;
    };
    const auto yes = Text(L"MESSAGEBOX", L"Yes", L"Localization\\System");
    const auto no = Text(L"MESSAGEBOX", L"No", L"Localization\\System");
    copy(view.yes, yes, "YES");
    copy(view.no, no, "NO");
    switch (prompt)
    {
    case TracingPrompt::Notice:
        copy(view.title, Text(PtSection, L"WarnTitle"), "WORK IN PROGRESS");
        copy(view.body, text(L"WarnText"),
            "Path tracing is still a work in progress. Some scenes may look wrong or run slowly. Enable it anyway?");
        break;
    case TracingPrompt::Download:
        copy(view.title, Text(PtSection, L"DownloadTitle"), "DOWNLOAD");
        copy(view.body, text(L"ModalDownload"), std::format("Path tracing needs {0}'s upscaler files ({1} MB) from {0}'s own "
            "GitHub release, under {0}'s licence (saved with them). Download them now?", vendorUtf8, PtFiles_DownloadMB()).c_str());
        break;
    case TracingPrompt::Downloading:
        copy(view.title, Text(PtSection, L"Downloading"), "DOWNLOADING");
        copy(view.body, text(L"ModalDownloading"), std::format("Downloading {}'s upscaler files: {}%. The game offers to "
            "restart when they are in place.", vendorUtf8, files.percent).c_str());
        copy(view.yes, Text(L"MESSAGEBOX", L"DefaultAccept", L"Localization\\System"), "OK");
        view.no[0] = '\0';
        break;
    case TracingPrompt::Failed:
        copy(view.title, Text(PtSection, L"DownloadFailed"), "DOWNLOAD FAILED");
        copy(view.body, text(L"ModalFailed"), "The download did not finish. Check the internet connection. Try again?");
        break;
    case TracingPrompt::Restart:
        copy(view.title, Text(PtSection, L"RestartTitle"), "RESTART");
        if (files.state == PtFilesState::Done)
            copy(view.body, text(L"ModalRestart"),
                "The files are in place. Restart the game now to use them? Progress since the last save is lost.");
        else
            copy(view.body, text(L"ModalApply"),
                "Path tracing changes when the game starts again. Restart the game now? Progress since the last save is lost.");
        break;
    default:
        break;
    }
}

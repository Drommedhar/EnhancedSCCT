#pragma once
#include "ee_scctedit_transport.hpp"
#include <map>
#include <set>

namespace EditorDialogs
{
    using ee::sced::copyText;

    // Some SCCTEd OK buttons use IDCANCEL as their control ID. Relay the
    // action by caption and retain the actual control for BM_CLICK.
    inline unsigned Action(HWND button)
    {
        static constexpr const wchar_t* labels[] = {L"", L"OK", L"Cancel", L"Abort", L"Retry", L"Ignore",
            L"Yes", L"No", L"", L"Help", L"Try Again", L"Continue"};
        wchar_t text[64]{};
        GetWindowTextW(button, text, 64);
        std::wstring caption(text);
        std::erase(caption, L'&');
        if (caption.empty()) return 0;
        for (unsigned i = 1; i < std::size(labels); ++i)
            if (!_wcsicmp(caption.c_str(), labels[i])) return i;
        return 0;
    }

    // A message box: a dialog with only static text, an icon and the standard buttons
    inline bool IsMessageBox(HWND window)
    {
        wchar_t cls[64]{};
        GetClassNameW(window, cls, 64);
        if (wcscmp(cls, L"#32770") != 0)
            return false;
        struct Probe { bool onlyBoxParts = true; int buttons = 0, children = 0; } probe;
        EnumChildWindows(window, [](HWND child, LPARAM data) -> BOOL {
            auto& p = *reinterpret_cast<Probe*>(data);
            wchar_t k[64]{};
            GetClassNameW(child, k, 64);
            ++p.children;
            if (!wcscmp(k, L"Button"))
            {
                ++p.buttons;
                p.onlyBoxParts &= Action(child) != 0;
            }
            else if (wcscmp(k, L"Static") != 0)
                p.onlyBoxParts = false;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&probe));
        return probe.onlyBoxParts && probe.buttons > 0 && probe.children <= 8;
    }

    inline std::wstring DialogText(HWND window)
    {
        wchar_t title[256]{};
        GetWindowTextW(window, title, 256);
        std::wstring text = title;
        EnumChildWindows(window, [](HWND child, LPARAM data) -> BOOL {
            wchar_t kind[32]{};
            GetClassNameW(child, kind, 32);
            if (wcscmp(kind, L"Static")) return TRUE;
            wchar_t t[8192]{};
            GetWindowTextW(child, t, 8192);
            if (t[0])
                *reinterpret_cast<std::wstring*>(data) += std::wstring(L"\n") + t;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&text));
        return text;
    }

    struct Dialog
    {
        uint64_t token;
        uint32_t buttons;
        std::wstring text;
        HWND controls[IDCONTINUE+1]{};
    };
    struct Dialogs
    {
        std::map<HWND, Dialog> g_dialogs;
        bool g_extracted = false;
        using Sender = void(*)(ee_sced_dialog, uint16_t);
        Sender Post;
        std::string (*Utf8)(const std::wstring&);

        void Announce(HWND window);
        void Answer(const ee_sced_dialog& answer);
        void Scan();
    };

    inline void Dialogs::Announce(HWND window)
    {
        static uint64_t next = 1;
        Dialog box{next++, 0, DialogText(window)};
        for (HWND button = nullptr; (button = FindWindowExW(window, button, L"Button", nullptr));)
        {
            if (auto id = Action(button); id && IsWindowVisible(button) && IsWindowEnabled(button))
            {
                box.buttons |= 1u << id;
                box.controls[id] = button;
            }
        }
        if (!box.buttons) return;
        auto message = Utf8(box.text);
        spdlog::info("EditorLink: dialog {} waits: {}", box.token, message);
        ee_sced_dialog d{};
        d.hwnd = box.token;
        d.buttons = box.buttons;
        std::string_view rest(message);
        do
        {
            d.open = rest.size() >= sizeof d.text ? 2 : 1;
            copyText(d.text, rest);
            Post(d, EE_SCED_DIALOG);
            if (d.open == 1) break;
            rest.remove_prefix(sizeof d.text - 1);
        } while (!rest.empty());
        g_dialogs.emplace(window, std::move(box));
    }

    inline void Dialogs::Answer(const ee_sced_dialog& answer)
    {
        if (answer.buttons > IDCONTINUE) return;
        for (auto& [window, box] : g_dialogs)
        {
            if (box.token != answer.hwnd || !(box.buttons & (1u << answer.buttons))) continue;
            auto button = box.controls[answer.buttons];
            if (GetParent(button) != window || Action(button) != answer.buttons) return;
            if (!button || !IsWindowEnabled(button) || !IsMessageBox(window) || DialogText(window) != box.text) return;
            if (!PostMessageW(button, BM_CLICK, 0, 0)) return;
            spdlog::info("EditorLink: editor answered {} with {}", box.token, answer.buttons);
            if (answer.buttons == IDOK && box.text.find(L"Extraction complete") != std::wstring::npos)
                g_extracted = true;
            return;
        }
    }

    inline void Dialogs::Scan()
    {
        struct Search { DWORD pid; std::vector<HWND> found; } search{GetCurrentProcessId(), {}};
        EnumWindows([](HWND window, LPARAM data) -> BOOL {
            auto& s = *reinterpret_cast<Search*>(data);
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            if (pid == s.pid && IsWindowVisible(window) && IsMessageBox(window))
                s.found.push_back(window);
            return TRUE;
        }, reinterpret_cast<LPARAM>(&search));
        for (auto it = g_dialogs.begin(); it != g_dialogs.end();)
        {
            if (std::ranges::find(search.found, it->first) != search.found.end() && DialogText(it->first) == it->second.text)
            {
                ++it;
                continue;
            }
            ee_sced_dialog closed{};
            closed.hwnd = it->second.token;
            Post(closed, EE_SCED_DIALOG);
            it = g_dialogs.erase(it);
        }
        for (auto window : search.found)
            if (!g_dialogs.contains(window)) Announce(window);
        if (g_extracted && search.found.empty())
        {
            Sleep(2000);
            TerminateProcess(GetCurrentProcess(), EE_SCED_EXIT_RESTART);
        }
    }
}

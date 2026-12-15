#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// What the Enhanced tab's own pages share (enhanced_graphics.cpp, enhanced_pathtracing.cpp, enhanced_hdr.cpp): the
// menus' functions they call, the settings handler's fields, and their rows: checkboxes, dropdowns and sliders. Each
// page's handler is made from the stock settings class (enhanced_settings.cpp).
namespace EnhancedPage
{
    // Magma names every element by the CRC-32 of its name in the .mgm
    constexpr uint32_t Crc32(std::string_view text)
    {
        uint32_t crc = 0xFFFFFFFF;
        for (char c : text)
        {
            crc ^= static_cast<uint8_t>(c);
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
        }
        return ~crc;
    }

    // The settings class's vtable slots a page fills
    constexpr size_t Slot_OnEvent  = 3;
    constexpr size_t Slot_Bind     = 17;
    constexpr size_t Slot_Localize = 18;
    constexpr size_t Slot_Apply    = 20;
    constexpr size_t Slot_Refresh  = 21;
    constexpr size_t Slot_Defaults = 22;

    constexpr ptrdiff_t Handler_Menus    = 0x14;
    constexpr ptrdiff_t Handler_Package  = 0x34;
    constexpr ptrdiff_t Handler_Page     = 0x38;
    constexpr ptrdiff_t Handler_Modified = 0x40;   // bool
    constexpr ptrdiff_t Event_Id         = 0x04;

    constexpr const wchar_t* Package = L"Localization\\Enhanced";

    // The pages' bottom bar: each of the Graphics, Path tracing and HDR pages leads to the other three
    constexpr uint32_t B_EnhancedGeneral     = Crc32("B_EnhancedGeneral");
    constexpr uint32_t B_EnhancedGraphics    = Crc32("B_EnhancedGraphics");
    constexpr uint32_t B_EnhancedPathTracing = Crc32("B_EnhancedPathTracing");
    constexpr uint32_t B_EnhancedHdr         = Crc32("B_EnhancedHdr");
    // A page's invisible full-page button, shown behind an open list: a click on it closes the list
    constexpr uint32_t B_CatchAll            = Crc32("B_PTCatchAll");

    // A row: its label, its control (checkbox, dropdown button or slider) and its value text (a checkbox's, a slider's) or
    // list (a dropdown's)
    struct Row
    {
        uint32_t       label, control, other;
        const wchar_t* section;
        const wchar_t* key;
    };

    // Finds the menus' functions, once; false if one is missing (the pages then get no handler)
    bool Resolve();

    template <typename T>
    T& Field(uint8_t* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<T*>(object + offset);
    }

    // Bind: the handler's page, found in its package by id
    bool Bind(uint8_t* handler, uint32_t pageId);
    uint8_t* Child(uint8_t* handler, uint32_t id);
    void Handled(uint8_t* handler);
    void SetModified(uint8_t* handler, bool modified);
    bool FocusTab(uint8_t* page, uint32_t id);
    void Focus(uint8_t* handler, uint32_t id);
    bool Visible(uint8_t* handler, uint32_t id);
    void Show(uint8_t* handler, uint32_t id, bool visible);
    void Enable(uint8_t* handler, uint32_t id, bool enabled);

    // Localized text: the Enhanced package's by default
    std::wstring Text(const wchar_t* section, const wchar_t* key, const wchar_t* package = Package);
    // The game's ON / OFF
    std::wstring OnOff(bool on);
    void SetText(uint8_t* handler, uint32_t id, const std::wstring& text);
    void Localize(uint8_t* handler, uint32_t id, const wchar_t* section, const wchar_t* key);
    // The Graphics, Path tracing and HDR pages' bar
    void LocalizeBar(uint8_t* handler);

    bool Checked(uint8_t* handler, uint32_t id);
    void SetChecked(uint8_t* handler, uint32_t id, bool checked);

    // A dropdown: the text on its button, its list's items and the one picked
    void SetLabel(uint8_t* handler, uint32_t button, const std::wstring& text);
    void FillList(uint8_t* handler, uint32_t list, const std::vector<std::wstring>& items);
    bool FocusListItem(uint8_t* page, uint32_t id, int index);
    void SelectItem(uint8_t* handler, uint32_t list, int index);
    int  SelectedItem(uint8_t* handler, uint32_t list);

    // A slider (<SLIDER> in the .mgm, its range 0..its last position, snapping to whole positions)
    void SetSlider(uint8_t* handler, uint32_t id, int position);
    int  SliderPosition(uint8_t* handler, uint32_t id);

    // A page's dropdowns: one list open at most, over the page's catch-all
    class Dropdowns
    {
    public:
        explicit Dropdowns(std::span<const Row* const> rows) : rows(rows) {}

        void Close(uint8_t* handler);
        bool Open() const { return open != 0; }

        // An event of a dropdown's button, of its list or of the catch-all: true if it was one (and then it is handled).
        // An item picked in a list: picked and index say which.
        bool OnEvent(uint8_t* handler, uint32_t id, uint32_t fallbackFocus, const Row*& picked, int& index);

    private:
        std::span<const Row* const> rows;
        uint32_t open = 0;   // the button whose list is open
    };
}

#define NOMINMAX
#include <windows.h>
#include <array>
#include <cassert>
#include <string>
#include "../src/features/enhanced_page.hpp"
#include "../src/vendor/enhanced_engine/protocol/ee_gameui_hud.hpp"

namespace GameUI {
bool HudSnapshot(ee_ui_layer&, uint8_t*, uint8_t*, uint8_t*);
}

namespace scct {
// The production objects register engine globals on startup. The stand-in
// has no engine and the HUD reader needs none of those globals.
uintptr_t ResolveData(const char*, const char*, ptrdiff_t, uintptr_t) {
    alignas(16) static uint8_t empty[256]{};
    return uintptr_t(empty);
}
uintptr_t ResolveCode(const char*, const char*, ptrdiff_t, uintptr_t) { return 0; }

// The stand-in owns its entire fixture in committed, read-write pages.
bool IsReadable(const void* ptr, size_t size) {
    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(ptr, &memory, sizeof memory) || memory.State != MEM_COMMIT ||
        memory.Protect != PAGE_READWRITE) return false;
    auto offset = uintptr_t(ptr) - uintptr_t(memory.BaseAddress);
    return offset <= memory.RegionSize && size <= memory.RegionSize - offset;
}
}

namespace {
using namespace ee::gameui::hud;
using EnhancedPage::Crc32;
using Bytes = std::array<uint8_t, 0xb0>;
using Row = std::array<uint8_t, 0x3c>;
struct Column {
    uint32_t id{};
    std::wstring label;
    uint32_t flags{};
};
static_assert(sizeof(Column) == 0x20);

template<class T, size_t N>
void put(std::array<uint8_t, N>& bytes, size_t offset, T value) {
    assert(offset + sizeof(value) <= N);
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

struct Fixture {
    Bytes page{}, child{}, list{};
    std::array<Column, 13> columns;
    std::array<Row, 13> rows{};
    uint8_t* element = child.data();
    ee_ui_layer frame{};

    explicit Fixture(int count) {
        frame.page = Crc32("P_hud");
        put(page, 8, &element);
        put(page, 12, &element + 1);
        put(child, 4, Crc32("List_interaction"));
        put(child, 8, list.data());
        put(child, 0x18, uint8_t(1));
        put(list, 0x6c, rows.data());
        put(list, 0x70, rows.data() + count);
        for (int i = 0; i < count; ++i) {
            columns[i].label = L"Option " + std::to_wstring(i);
            put(rows[i], 0x24, &columns[i]);
            put(rows[i], 0x28, &columns[i] + 1);
        }
    }

    bool snapshot() {
        return GameUI::HudSnapshot(frame, nullptr, page.data(), page.data());
    }

    void verify(int count, int selected) {
        assert(snapshot());
        Header header;
        int i = 0;
        assert(read(frame, header, [&](Field field, std::string_view text) {
            assert(field == (i == selected ? Field::Selected : Field::Row));
            assert(text == "Option " + std::to_string(i));
            ++i;
        }));
        assert(i == count);
    }
};
}

int main() {
    Fixture fixture(12);
    put(fixture.list, 0xa8, int16_t(9));
    fixture.verify(12, -1);
    put(fixture.rows[9], 0x30, 3000u);
    fixture.verify(12, 9);
    put(fixture.rows[9], 0x30, 0u);
    put(fixture.list, 0xa8, int16_t(0));
    put(fixture.rows[0], 0x30, 3000u);
    fixture.verify(12, 0);
    put(fixture.child, 0x18, uint8_t(0));
    fixture.verify(0, -1);
    put(fixture.child, 0x18, uint8_t(1));
    fixture.columns[1].label.clear();
    assert(!fixture.snapshot());
    fixture.columns[1].label.assign(256, L'x');
    assert(!fixture.snapshot());
    for (auto& column : fixture.columns) column.label.assign(40, L'x');
    assert(!fixture.snapshot());
    assert(!Fixture(13).snapshot());
    Fixture missing(1);
    put(missing.rows[0], 0x24, uintptr_t(0));
    assert(!missing.snapshot());
    for (auto id : { Crc32("P_QuickInventory_pc"), Crc32("P_QuickInventory_New") }) {
        Fixture inventory(0);
        inventory.frame.page = id;
        assert(!inventory.snapshot());
    }
}

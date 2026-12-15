#pragma once
#include <cstdint>
#include <cstring>

namespace ee::gameui::menu {
enum class Kind : uint8_t { Text, Button, Item, Check, Slider, Edit };
struct Control {
    uint32_t id;
    Kind kind;
    uint8_t focused, enabled, checked;
    int32_t value;
    char text[244];
};
struct Page {
    uint32_t count;
    char name[60];
    Control controls[128];
};
static_assert(sizeof(Control)==256 && sizeof(Page)==32832);
inline bool valid(const Page& page){
    if(page.count>128 || page.name[59]) return false;
    for(unsigned i=0;i<page.count;i++){
        auto& control=page.controls[i];
        if(control.kind>Kind::Edit || control.text[243]) return false;
    }
    return true;
}
}

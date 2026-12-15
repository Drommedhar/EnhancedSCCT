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
struct Layout {
    unsigned first, last;
    float width;
    explicit Layout(const Page& page){
        unsigned focus=0;
        for(unsigned i=0;i<page.count;i++) if(page.controls[i].focused) focus=i;
        unsigned columns=page.count>12?2:1, capacity=12*columns;
        first=focus/capacity*capacity;
        last=page.count<first+capacity?page.count:first+capacity;
        width=466.f/columns;
    }
    float left(unsigned i) const {return 87+width*((i-first)/12);}
    float top(unsigned i) const {return 112+24.f*((i-first)%12);}
    int hit(int x,int y) const {
        for(unsigned i=first;i<last;i++){
            if(x>=left(i) && x<left(i)+width-4 && y>=top(i) && y<top(i)+23) return int(i);
        }
        return -1;
    }
};
}

#pragma once
#include <cstdint>
#include <cstring>

namespace ee::gameui::menu {
enum class Kind : uint8_t { Text, Button, Item, Check, Slider, Edit };
enum class Role : uint8_t {
    Generic, Tab, Heading, Action, Primary, Secondary, Third, SaveName, SaveTime, NameHeader, TimeHeader
};
constexpr int visibleRows(Role role){
    if(role==Role::Generic) return 12;
    if(role==Role::SaveName) return 10;
    // The final keyboard action can have its bindings on the next native line.
    return role>=Role::Primary && role<=Role::Third?18:17;
}
struct Control {
    uint32_t id;
    Kind kind;
    uint8_t focused, enabled, checked;
    int32_t value;
    char text[243];
    Role role;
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
        if(control.role>=Role::Heading && control.role<=Role::SaveTime && (control.value<0 || control.value>=4096)) return false;
        if(control.kind>Kind::Edit || control.text[242] || control.role>Role::TimeHeader) return false;
    }
    return true;
}
struct Cell {
    float x,y,width,height;
};
struct Layout {
    unsigned first=0, last=0;
    bool bindings=false, saves=false;
    Cell cells[128]{};
    explicit Layout(const Page& page,bool joystick=false){
        unsigned focus=0;
        int base=4096;
        for(unsigned i=0;i<page.count;i++){
            auto& c=page.controls[i];
            if(c.focused) focus=i;
            bindings|=c.role>=Role::Heading && c.role<=Role::Third;
            saves|=c.role>=Role::SaveName;
            if(c.role>=Role::Heading && c.role<=Role::SaveTime && c.value<base) base=c.value;
        }
        if(bindings || saves){
            table(page,base,joystick);
            return;
        }
        unsigned columns=page.count>12?2:1, capacity=12*columns;
        first=focus/capacity*capacity;
        last=page.count<first+capacity?page.count:first+capacity;
        float width=466.f/columns;
        for(unsigned i=first;i<last;i++)
            cells[i]={87+width*((i-first)/12),112+24.f*((i-first)%12),width-4,23};
    }
    // The keyboard page interleaves action labels and their key slots on adjacent native lines.
    // Keep the original value for clicks, and anchor a slot to its label even with empty columns.
    int bindingRow(const Page& page,const Control& item) const {
        int position=-1;
        bool matched=false;
        for(unsigned i=0;i<page.count;i++){
            auto& label=page.controls[i];
            if(label.role!=Role::Heading && label.role!=Role::Action) continue;
            if(label.value<=item.value) ++position;
            if(label.value==item.value || (label.role==Role::Action && item.value==label.value+1)) matched=true;
        }
        return matched?position:-1;
    }
    void table(const Page& page,int base,bool joystick){
        last=page.count;
        unsigned tab=0,footer=0;
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            float y=136.f+(float(c.value)-base)*18;
            if(c.role>=Role::Heading && c.role<=Role::Third){
                int row=bindingRow(page,c);
                if(row<0 || row>=10) continue;
                y=154.f+row*18;
            }
            switch(c.role){
            case Role::Tab: cells[i]={87+116.f*tab++,106,112,21}; break;
            case Role::Heading: cells[i]={87,y,462,17}; break;
            case Role::Action: cells[i]={87,y,joystick?309.f:183.f,17}; break;
            case Role::Primary: cells[i]=joystick?Cell{398,y,151,17}:Cell{272,y,91,17}; break;
            case Role::Secondary: cells[i]={365,y,91,17}; break;
            case Role::Third: cells[i]={458,y,91,17}; break;
            case Role::NameHeader: cells[i]={87,110,263,22}; break;
            case Role::TimeHeader: cells[i]={352,110,197,22}; break;
            case Role::SaveName: cells[i]={87,y,263,17}; break;
            case Role::SaveTime: cells[i]={352,y,197,17}; break;
            default:
                if(joystick) cells[i]={87+233.f*(footer%2),338+22.f*(footer/2),229,21};
                else if(bindings && footer>=4)
                    cells[i]={87+154.f*((footer-4)%3),360+22.f*((footer-4)/3),150,21};
                else cells[i]={87+116.f*(footer%4),338+22.f*(footer/4),112,21};
                ++footer;
            }
        }
    }
    int hit(int x,int y) const {
        for(unsigned i=first;i<last;i++){
            auto& box=cells[i];
            if(x>=box.x && x<box.x+box.width && y>=box.y && y<box.y+box.height) return int(i);
        }
        return -1;
    }
};
}

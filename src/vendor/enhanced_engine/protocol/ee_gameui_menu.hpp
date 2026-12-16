#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace ee::gameui::menu {
constexpr int16_t hiddenCursor=-1;
constexpr int16_t encodeCursorX(int16_t x){return x==hiddenCursor?-2:x;}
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
constexpr uint32_t controlId(const char* name){
    uint32_t crc=~0u;
    for(;*name;++name){
        crc^=static_cast<uint8_t>(*name);
        for(int i=0;i<8;i++) crc=(crc>>1)^(0xedb88320u&(0u-(crc&1)));
    }
    return ~crc;
}
constexpr bool commandId(uint32_t id){
    switch(id){
    case controlId("B_Back"): case controlId("B_Exit"): case controlId("B_Save"):
    case controlId("B_Reset"): case controlId("B_Accept"): case controlId("B_Cancel"):
    case controlId("B_Next"): case controlId("B_Select"): case controlId("B_Create"):
    case controlId("B_Delete"): case controlId("B_Load"): case controlId("B_Continue"):
    case controlId("B_LoadMission"): case controlId("B_LoadSave"): return true;
    default: return false;
    }
}
constexpr bool mainPage(uint32_t page){
    return page==controlId("P_MenuGameType") || page==controlId("P_MenuSolo") || page==controlId("P_Pause");
}
inline bool valid(const Page& page){
    if(page.count>128 || page.name[59]) return false;
    for(unsigned i=0;i<page.count;i++){
        auto& control=page.controls[i];
        if(control.role>=Role::Heading && control.role<=Role::SaveTime && (control.value<0 || control.value>=4096)) return false;
        if(control.kind>Kind::Edit || control.text[242] || control.role>Role::TimeHeader) return false;
        if(control.kind==Kind::Item && commandId(control.id)) return false;
    }
    return true;
}
struct Cell {
    float x,y,width,height;
};
constexpr Cell previewBounds{59,69,529,162};
constexpr bool savePage(uint32_t page){
    return page==controlId("P_MenuSaveGame") || page==controlId("P_CoopSaveGame");
}
constexpr bool nativePreview(uint32_t page){
    return page==controlId("P_MenuLoadGame") || page==controlId("P_MenuLoadLevel") ||
        page==controlId("P_CoopLoadGame") || savePage(page);
}
constexpr int sliderStepWidth=40;
constexpr int tabColumn(uint32_t id){
    switch(id){
    case controlId("B_Controls"): return 1;
    case controlId("B_Sounds"): return 2;
    case controlId("B_Enhanced"): return 3;
    default: return 0;
    }
}
constexpr bool isAction(const Control& control,bool listPage){
    return control.kind==Kind::Button && control.role!=Role::Tab &&
        (listPage || !control.id || commandId(control.id));
}
struct Layout {
    unsigned last=0;
    bool bindings=false, saves=false;
    Cell cells[128]{};
    explicit Layout(const Page& page,bool joystick=false,uint32_t id=0){
        saves=savePage(id);
        int base=4096;
        for(unsigned i=0;i<page.count;i++){
            auto& c=page.controls[i];
            bindings|=c.role>=Role::Heading && c.role<=Role::Third;
            saves|=c.role>=Role::SaveName;
            if(c.role>=Role::Heading && c.role<=Role::SaveTime && c.value<base) base=c.value;
        }
        if(bindings || saves){
            table(page,base,joystick,id);
            return;
        }
        regular(page,mainPage(id),nativePreview(id));
    }
    void regular(const Page& page,bool main,bool preview){
        unsigned rows=0, actions=0, tabs=0, edits=0, focus=0;
        last=page.count;
        auto end=page.controls+last;
        bool listPage=std::any_of(page.controls,end,[](auto& c){return c.kind==Kind::Item;}) &&
            std::none_of(page.controls,end,[](auto& c){return c.kind==Kind::Slider || c.kind==Kind::Check;});
        for(unsigned i=0;i<last;i++){
            auto& control=page.controls[i];
            if(main && control.kind==Kind::Text) continue;
            if(preview && control.id==controlId("L_Level")) continue;
            if(control.role==Role::Tab) ++tabs;
            else if(isAction(control,listPage)) ++actions;
            else if(listPage && control.kind==Kind::Edit) ++edits;
            else{
                if(control.focused) focus=rows;
                ++rows;
            }
        }
        unsigned actionColumns=main?6:4, actionLines=(actions+actionColumns-1)/actionColumns;
        unsigned perColumn=main?9:preview?6:std::max(1,12-int(actionLines+edits)-(tabs!=0));
        unsigned columns=main || preview || rows<=perColumn?1:2;
        unsigned capacity=perColumn*columns, start=focus/capacity*capacity;
        float width=(main?296.f:466.f)/columns;
        float buttonWidth=(main?534.f:466.f)/actionColumns;
        unsigned row=0, action=0, info=0, edit=0;
        for(unsigned i=0;i<last;i++){
            if(preview && page.controls[i].id==controlId("L_Level")){
                cells[i]={87,239,462,22};
                continue;
            }
            if(main && page.controls[i].kind==Kind::Text){
                cells[i]={291,155+17.f*info++,292,17};
                continue;
            }
            if(page.controls[i].role==Role::Tab){
                cells[i]={87+116.f*tabColumn(page.controls[i].id),106,112,21};
                continue;
            }
            if(isAction(page.controls[i],listPage)){
                cells[i]={(main?53.f:87.f)+buttonWidth*(action%actionColumns),
                    (main?429.f:412.f)-24.f*(actionLines-1-action/actionColumns),buttonWidth-4,22};
                ++action;
                continue;
            }
            if(listPage && page.controls[i].kind==Kind::Edit){
                cells[i]={87,412-24.f*(actionLines+edits-edit++-1),462,22};
                continue;
            }
            if(row>=start && row<start+capacity){
                unsigned index=row-start;
                cells[i]={(main?291.f:87.f)+width*(index/perColumn),
                    (main?225.f:preview?266.f:tabs?132.f:112.f)+(main?19.f:preview?18.f:24.f)*(index%perColumn),
                    width-4,main?18.f:preview?17.f:23.f};
            }
            ++row;
        }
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
    void table(const Page& page,int base,bool joystick,uint32_t id){
        last=page.count;
        bool preview=nativePreview(id), saveEditor=savePage(id);
        unsigned footer=0;
        for(unsigned i=0;i<last;i++){
            auto& c=page.controls[i];
            if(saveEditor && c.kind==Kind::Edit){
                cells[i]={87,374,462,22};
                continue;
            }
            float y=(preview?266.f:136.f)+(float(c.value)-base)*18;
            if(preview && c.role>=Role::SaveName && c.role<=Role::SaveTime && y>=374) continue;
            if(c.role>=Role::Heading && c.role<=Role::Third){
                int row=bindingRow(page,c);
                if(row<0 || row>=10) continue;
                y=154.f+row*18;
            }
            switch(c.role){
            case Role::Tab: cells[i]={87+116.f*tabColumn(c.id),106,112,21}; break;
            case Role::Heading: cells[i]={87,y,462,17}; break;
            case Role::Action: cells[i]={87,y,joystick?309.f:183.f,17}; break;
            case Role::Primary: cells[i]=joystick?Cell{398,y,151,17}:Cell{272,y,91,17}; break;
            case Role::Secondary: cells[i]={365,y,91,17}; break;
            case Role::Third: cells[i]={458,y,91,17}; break;
            case Role::NameHeader: cells[i]={87,preview?239.f:110.f,263,22}; break;
            case Role::TimeHeader: cells[i]={352,preview?239.f:110.f,197,22}; break;
            case Role::SaveName: cells[i]={87,y,263,17}; break;
            case Role::SaveTime: cells[i]={352,y,197,17}; break;
            default:
                if(preview) cells[i]={87+116.f*(footer%4),(saveEditor?400.f:378.f)+22.f*(footer/4),112,21};
                else if(joystick) cells[i]={87+233.f*(footer%2),338+22.f*(footer/2),229,21};
                else if(bindings && footer>=4)
                    cells[i]={87+154.f*((footer-4)%3),360+22.f*((footer-4)/3),150,21};
                else cells[i]={87+116.f*(footer%4),338+22.f*(footer/4),112,21};
                ++footer;
            }
        }
    }
    int hit(int x,int y) const {
        for(unsigned i=0;i<last;i++){
            auto& box=cells[i];
            if(x>=box.x && x<box.x+box.width && y>=box.y && y<box.y+box.height) return int(i);
        }
        return -1;
    }
};
}

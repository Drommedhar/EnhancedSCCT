#pragma once
#include "ee_gameui_menu.hpp"

namespace ee::gameui::opsat {
using menu::controlId;
constexpr auto keypad=controlId("P_KeyPad"), hack=controlId("EHackingGameplay");
constexpr bool handles(uint32_t page){
    switch(page){
    case controlId("P_Opsat"): case controlId("P_Goals"): case controlId("P_Goals_details"):
    case controlId("P_Notes"): case controlId("P_Datas"): case controlId("P_Map"): case controlId("P_map"):
    case controlId("P_Equipment"): case controlId("P_Email"): case controlId("P_Image"):
    case controlId("P_Sound"): case controlId("P_Computer"): case keypad: case hack: return true;
    default: return false;
    }
}
constexpr bool body(uint32_t id){
    return id==controlId("L_infos") || id==controlId("T_datatext") || id==controlId("T_audio") ||
        id==controlId("L_GoalDetails");
}
constexpr int rows=12;
constexpr uint32_t key=controlId("KeyButtons"), candidate=controlId("HackingPassBits"),bit=controlId("BitSet");
constexpr uint32_t content(uint32_t page){
    switch(page){
    case controlId("P_Map"): case controlId("P_map"): return controlId("P_map");
    case controlId("P_Image"): return controlId("I_image");
    case controlId("P_Equipment"): return controlId("I_icon");
    default: return 0;
    }
}
constexpr bool mapPage(uint32_t page){return page==controlId("P_Map") || page==controlId("P_map");}
constexpr int zoom(uint32_t id){
    return id==controlId("B_View1")?1:id==controlId("B_View2")?2:id==controlId("B_View3")?3:0;
}
constexpr bool category(uint32_t id){return id==controlId("B_ArrowPrev") || id==controlId("B_ArrowNext");}
// Keep the game's projected interaction intact. Map the original key centres
// (185 + 30 * column, 201 + 36 * row) and the pointer into the same larger grid.
constexpr menu::Point keypadPoint(float x,float y){
    return {106+(x-185)*108/30,375+(y-201)*124/36};
}
constexpr menu::Cell deviceBounds(uint32_t id,int i,float width,float height){
    if(id==key){
        auto centre=keypadPoint(185.f+30*(i%3),201.f+36*(i/3));
        return {centre.x-50,centre.y-56,100,112};
    }
    float x,y,w,h;
    if(id==candidate){
        x=243;
        y=(i<8?43.5f:270.f)+18.9f*(i%8);
        w=120;
        h=18;
    }else{
        x=391.f+34.f*i;
        y=384.f+8.f*i;
        w=32;
        h=24;
    }
    auto origin=menu::toShell(x-w/2,y-h/2,width,height);
    return {origin.x,origin.y,w*height/width*1000/480,h*1000/480};
}
constexpr menu::Cell picture(uint32_t page,float width,float height){
    bool equipment=page==controlId("P_Equipment");
    float aspect=equipment?2.f:page==controlId("P_Image")?478.f/183:width/height;
    float w=equipment?240.f:520.f;
    float h=std::min(equipment?300.f:720.f,w*width/height/aspect);
    w=h*aspect*height/width;
    return {714-w/2,(equipment?230:500)-h/2,w,h};
}
struct Layout {
    menu::Cell cells[128]{};
    // The pages' commands (Back, Close, Exit) are key caps on the hint bar like every menu page's.
    menu::commands::Bar bar;
    Layout(uint32_t page,const menu::Page& data,float w=16,float h=9){
        int items=0,actions=0;
        constexpr float width=menu::shell::width/4;
        bar.build(data,page,false,false);
        for(unsigned i=0;i<data.count && i<128;++i){
            auto& c=data.controls[i];
            if(c.id==key || c.id==candidate || c.id==bit) cells[i]=deviceBounds(c.id,c.value,w,h);
            else if(category(c.id)) cells[i]={c.id==controlId("B_ArrowPrev")?0.f:428.f*2/3,132,428.f/3,59};
            else if(int level=zoom(c.id)) cells[i]={11.f+(level-1)*137,400,132,54};
            else if(c.id==controlId("B_securityaccess")) cells[i]={11,209,406,48};
            else if(int k=bar.at(int(i));k>=0) cells[i]=bar.cell(unsigned(k));
            else if(c.kind==menu::Kind::Item){
                bool main=page==controlId("P_Opsat");
                bool computer=page==controlId("P_Computer");
                cells[i]={11,(computer?260.f:209.f)+(main?66:computer?46:49)*items,406,main?64.f:computer?45.f:48.f};
                ++items;
            }else if(c.kind==menu::Kind::Button && c.id){
                cells[i]={menu::shell::left+width*(actions%4),bar.count?bar.movesTop()-menu::shell::actionStep:menu::shell::actionTop,
                    width-6,menu::shell::actionHeight};
                ++actions;
            }
        }
    }
    int hit(int x,int y) const{
        for(int i=0;i<128;i++){
            auto r=cells[i];
            if(x>=r.x && x<r.x+r.width && y>=r.y && y<r.y+r.height) return i;
        }
        return -1;
    }
};
}

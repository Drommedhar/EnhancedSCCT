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
// The keypad is a projected model. EKeyPadInteraction performs its own hit test in the
// 640x480 viewport, so the presenter places its keys over those same centres.
constexpr menu::Cell deviceBounds(uint32_t id,int i,float width,float height){
    // Projected centres in the game's 640x480 coordinates. The two address lists
    // are separated by a hinge and the four selectable parts sit on a slope.
    float x=185.f+30.f*(i%3),y=201.f+36.f*(i/3),w=26,h=30;
    if(id==candidate){
        x=243;
        y=(i<8?43.5f:270.f)+18.9f*(i%8);
        w=120;
        h=18;
    }else if(id==bit){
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
    Layout(uint32_t page,const menu::Page& data,float w=16,float h=9){
        int items=0,actions=0,buttons=0;
        for(unsigned i=0;i<data.count;++i){
            auto& c=data.controls[i];
            if(c.kind==menu::Kind::Button && c.id && c.id!=key && c.id!=bit && c.id!=controlId("B_securityaccess")) ++buttons;
        }
        float width=390.f/std::max(1,buttons);
        for(unsigned i=0;i<data.count;++i){
            auto& c=data.controls[i];
            if(c.id==key || c.id==candidate || c.id==bit) cells[i]=deviceBounds(c.id,c.value,w,h);
            else if(c.id==controlId("B_securityaccess")) cells[i]={11,209,406,48};
            else if(c.kind==menu::Kind::Item){
                bool main=page==controlId("P_Opsat");
                bool computer=page==controlId("P_Computer");
                cells[i]={11,(computer?260.f:209.f)+(main?66:computer?46:49)*items,406,main?64.f:computer?45.f:48.f};
                ++items;
            }else if(c.kind==menu::Kind::Button && c.id){
                cells[i]={20.f+width*actions,843,width-5,58};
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

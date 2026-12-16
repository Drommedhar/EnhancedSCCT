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
struct Layout {
    menu::Cell cells[128]{};
    Layout(uint32_t page,const menu::Page& data){
        int items=0,actions=0,buttons=0;
        for(unsigned i=0;i<data.count;++i){
            auto& c=data.controls[i];
            if(c.kind==menu::Kind::Button && c.id && c.id!=key && c.id!=bit) ++buttons;
        }
        float width=390.f/std::max(1,buttons);
        for(unsigned i=0;i<data.count;++i){
            auto& c=data.controls[i];
            if(c.id==key) cells[i]={40.f+118*(c.value%3),280.f+125*(c.value/3),111,114};
            else if(c.id==candidate) cells[i]={14.f+201*(c.value/8),210.f+54*(c.value%8),198,51};
            else if(c.id==bit) cells[i]={15.f+101*c.value,687,96,60};
            else if(c.kind==menu::Kind::Item){
                bool main=page==controlId("P_Opsat");
                cells[i]={11,209.f+(main?66:49)*items,406,main?64.f:48.f};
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

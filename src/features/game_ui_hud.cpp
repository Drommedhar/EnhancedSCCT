#include "stdafx.h"
#include "scct_globals.hpp"
#include "enhanced_page.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_hud.hpp"
#include <algorithm>
#include <cmath>

namespace GameUI {
std::string MenuLabel(const uint8_t*);
namespace {
using namespace ee::gameui::hud;
using Node = const uint8_t*;

using EnhancedPage::Crc32;

template<class T>
T get(Node data,size_t offset){
    T value{};
    if(data && scct::IsReadable(data+offset,sizeof value)) std::memcpy(&value,data+offset,sizeof value);
    return value;
}

// Magma owns the child vector and replaces it on page changes. Never cache its pointers.
Node element(Node page,uint32_t id){
    auto first=get<uintptr_t>(page,8);
    auto end=get<uintptr_t>(page,12);
    if(!first || end<=first || end-first>512*sizeof(Node) || (end-first)%sizeof(Node)) return nullptr;
    auto items=reinterpret_cast<const Node*>(first);
    if(!scct::IsReadable(items,end-first)) return nullptr;
    for(size_t i=0;i<(end-first)/sizeof(Node);++i){
        auto child=items[i];
        if(get<uint32_t>(child,4)==id && (get<uint8_t>(child,0x18)&1)) return get<Node>(child,8);
    }
    return nullptr;
}
Node area(Node page,uint32_t id){ return get<Node>(element(page,id),0x1c); }

std::string caption(Node type,size_t offset=0x38){
    return type ? MenuLabel(type+offset) : std::string{};
}

uint8_t fraction(float value,float span){
    if(!std::isfinite(value) || span<=0) return 255;
    return uint8_t(std::lround(100*std::clamp(value/span,0.f,1.f)));
}

uint8_t gauge(Node panel,uint32_t track,uint32_t fill,bool marker=false){
    auto base=get<Node>(element(panel,track),4);
    auto current=get<Node>(element(panel,fill),4);
    if(!base || !current) return 255;
    int start=get<int16_t>(base,8);
    int end=get<int16_t>(base,10);
    int left=get<int16_t>(current,8);
    int right=get<int16_t>(current,10);
    return fraction(marker?(left+right)*.5f-start:float(right-left),float(end-start));
}

void readList(Writer& out,Node list){
    auto first=get<uintptr_t>(list,0x6c);
    auto last=get<uintptr_t>(list,0x70);
    constexpr size_t stride=0x3c;
    if(!first || last<=first || (last-first)%stride || (last-first)/stride>4096) return;
    auto selected=get<int16_t>(list,0xa8);
    int count=int((last-first)/stride);
    int start=std::clamp(int(selected)-3,0,std::max(0,count-7));
    for(int i=start;i<std::min(count,start+7);++i){
        auto row=reinterpret_cast<Node>(first+i*stride);
        auto text=caption(row,0);
        out.add(i==selected?Field::Selected:Field::Row,text);
    }
}

// Interaction labels are in the first column of each Magma row, not its title.
// The selected index persists even while the interaction key is up.
bool interactions(Writer& out,const ee_ui_layer& frame,Node page){
    auto list=element(page,Crc32("List_interaction"));
    if(!list) return true;
    auto first=get<uintptr_t>(list,0x6c);
    auto end=get<uintptr_t>(list,0x70);
    if(first==end) return true;
    constexpr size_t stride=0x3c, maxRows=12;
    if(!first || end<first || (end-first)%stride || end-first>maxRows*stride ||
       !scct::IsReadable(reinterpret_cast<Node>(first),end-first)) return false;
    auto add=[&](Field field,const std::string& value){
        return value.size()<=255 && frame.length+2+value.size()<=sizeof frame.labels && out.add(field,value);
    };
    auto prompt=caption(element(page,Crc32("B_interact")),0x28);
    if(!prompt.empty() && !add(Field::Prompt,prompt)) return false;
    auto selected=get<int16_t>(list,0xa8);
    for(auto at=first;at<end;at+=stride){
        auto row=reinterpret_cast<Node>(at);
        auto column=get<uintptr_t>(row,0x24);
        auto last=get<uintptr_t>(row,0x28);
        if(!column || last<=column || last-column!=0x20) return false;
        bool active=get<uint32_t>(row,0x30)!=0 && int((at-first)/stride)==selected;
        if(!add(active?Field::Selected:Field::Row,caption(reinterpret_cast<Node>(column),0))) return false;
    }
    return true;
}

void readPlay(Header& h,Writer& out,Node page){
    auto panel=area(page,Crc32("A_HUD"));
    auto life=area(panel,Crc32("AInst_Life"));
    auto team=area(page,Crc32("A_Info_teamate"));
    h.health=gauge(life,Crc32("fond_life"),Crc32("meter_life"));
    h.teammate=gauge(team,Crc32("fond_life"),Crc32("meter_life"));
    h.light=gauge(panel,Crc32("stealthbar"),Crc32("indicator_stealth"),true);
    if(auto slider=element(page,Crc32("Slider_soundmeter"))) h.noise=fraction(get<float>(slider,0x8c),22);
    auto sight=area(page,Crc32("A_reticules"));
    h.reticle=element(sight,Crc32("reticule_mire")) || element(sight,Crc32("target"));
    auto names=area(panel,Crc32("AInst_WeaponName"));
    out.add(Field::Item,caption(element(names,Crc32("T_primaryfire"))));
    out.add(Field::Secondary,caption(element(names,Crc32("T_secondaryfire"))));
    out.add(Field::Count,caption(element(area(panel,Crc32("AInst_1stWeaponAmmo")),Crc32("T_primaryfire_ammo"))));
    out.add(Field::Reserve,caption(element(area(panel,Crc32("AInst_2ndWeaponAmmo")),Crc32("T_secondaryfire_ammo"))));
    out.add(Field::Team,caption(element(team,Crc32("L_Name"))));
    out.add(Field::Alarms,caption(element(page,Crc32("L_Alarms"))));
    out.add(Field::Timer,caption(element(area(page,Crc32("A_timer")),Crc32("L_Timer"))));
    out.add(Field::Chat,caption(element(area(page,Crc32("A_Chat")),Crc32("L_Chat"))));
    for(auto id:{Crc32("A_Goals"),Crc32("A_Notes")})
        out.add(Field::Objective,caption(element(area(page,id),Crc32("L_Text"))));
    for(auto id:{Crc32("A_missionMessage2lines"),Crc32("A_missionMessage4lines"),Crc32("A_missionMessage6lines")})
        out.add(Field::Message,caption(element(area(page,id),Crc32("L_Msg"))));
}

void readOpsat(Writer& out,Node page){
    out.add(Field::Title,caption(element(page,Crc32("L_Title"))));
    for(auto id:{Crc32("Lst_Main_Menu"),Crc32("Lst_Goals"),Crc32("Lst_Notes"),Crc32("Lst_Datas"),Crc32("Lst_Slots")})
        readList(out,element(page,id));
    for(auto id:{Crc32("L_GoalType"),Crc32("L_GoalDetails"),Crc32("L_DatasType"),Crc32("L_DatasLocation"),
                 Crc32("L_DatasFrom"),Crc32("L_DatasName"),Crc32("L_Objective"),Crc32("L_Alarm_triggered_nbr"),
                 Crc32("L_item"),Crc32("L_ammo"),Crc32("L_infos"),Crc32("T_datatext"),Crc32("T_audio"),Crc32("L_Text")})
        out.add(Field::Detail,caption(element(page,id)));
}
}

bool HudSnapshot(ee_ui_layer& frame,uint8_t*,uint8_t* page,uint8_t* hudPage){
    if(!page) return false;
    Writer out(frame);
    Header header;
    auto play=[&](Node source){
        if(!interactions(out,frame,source)) return false;
        readPlay(header,out,source);
        return true;
    };
    switch(frame.page){
    case Crc32("P_Opsat"): case Crc32("P_Goals"): case Crc32("P_Goals_details"): case Crc32("P_Notes"):
    case Crc32("P_Datas"): case Crc32("P_Map"): case Crc32("P_map"): case Crc32("P_Equipment"):
    case Crc32("P_Email"): case Crc32("P_Image"): case Crc32("P_Sound"): case Crc32("P_Computer"):
        header.mode=frame.page==Crc32("P_Computer")?Mode::Terminal:Mode::Opsat;
        readOpsat(out,page);
        break;
    case Crc32("P_QuickInventory_pc"): case Crc32("P_QuickInventory_New"):
        // The PC cursor hits native icon rectangles. The pad page uses a different
        // spatial layout. Leave both on the same draw path as their input handlers.
        return false;
    case Crc32("P_Sniper"): case Crc32("P_EEV"): case Crc32("P_opticcable"): case Crc32("P_Camera"):
        header.mode=Mode::Optics;
        if(!play(page)) return false;
        out.add(Field::Message,caption(element(page,Crc32("L_Scan"))));
        break;
    case Crc32("P_ChatIngame"):
        out.add(Field::Chat,caption(element(page,Crc32("L_Chat")),0x6c));
        if(hudPage && !play(hudPage)) return false;
        break;
    default:
        if(!play(hudPage?hudPage:page)) return false;
        break;
    }
    out.finish(header);
    return true;
}
}

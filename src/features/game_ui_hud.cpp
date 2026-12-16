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
    out.add(Field::Prompt,caption(element(page,Crc32("B_interact")),0x28));
    readList(out,element(page,Crc32("List_interaction")));
    for(auto id:{Crc32("A_Goals"),Crc32("A_Notes")})
        out.add(Field::Objective,caption(element(area(page,id),Crc32("L_Text"))));
    for(auto id:{Crc32("A_missionMessage2lines"),Crc32("A_missionMessage4lines"),Crc32("A_missionMessage6lines")})
        out.add(Field::Message,caption(element(area(page,id),Crc32("L_Msg"))));
}

void readInventory(Writer& out,Node page,bool radial){
    out.add(Field::Item,caption(element(page,Crc32("L_SelectedItemName"))));
    out.add(Field::Count,caption(element(page,Crc32("L_SelectedItemAmmo"))));
    out.add(Field::Prompt,caption(element(page,Crc32("L_Switch"))));
    auto focused=get<uint32_t>(get<Node>(page,0x24),4);
    auto slot=[&](uint32_t id,std::string_view label){
        if(!element(page,id)) return;
        out.add(focused==id?Field::Selected:Field::Row,label);
    };
    if(radial){
        slot(Crc32("B_SlotLeft"),"Left");
        slot(Crc32("B_SlotUp"),"Up");
        slot(Crc32("B_SlotCenter"),"Current");
        slot(Crc32("B_SlotDown"),"Down");
        slot(Crc32("B_SlotRight"),"Right");
    }else{
        for(int i=1;i<=7;++i) slot(Crc32("B_SlotItem0"+std::to_string(i)),std::to_string(i));
        for(int i=1;i<=5;++i) slot(Crc32("B_SlotAmmo0"+std::to_string(i)),"A"+std::to_string(i));
    }
}

}

// The conversation box (Lambert, Grim, NPC speech, interrogations): its text exactly as the game set it.
// A_Communications stays visible between transmissions with its .mgm placeholder text; the game opens the box by
// animating its backing image (back_black) from zero height (top 39, bottom 39) to bottom 110 and closes it the same
// way. Only an open box is a transmission.
void SpeechSnapshot(Extra& out,uint8_t* page,uint8_t* hudPage){
    out={};
    auto box=area(hudPage?hudPage:page,Crc32("A_Communications"));
    auto back=get<Node>(element(box,Crc32("back_black")),4);
    int height=back?get<int16_t>(back,14)-get<int16_t>(back,12):0;
    static int open=-1;
    if(open!=(height>0)){
        open=height>0;
        spdlog::info("GameUI: speech box {} back_black {} top {} bottom {}",open?"open":"closed",!!back,
            back?get<int16_t>(back,12):0,back?get<int16_t>(back,14):0);
    }
    auto text=height>0?caption(element(box,Crc32("L_Text"))):std::string{};
    if(text.starts_with("COMMUNICATION ...") || text.find_first_not_of(" \r\n\t")==std::string::npos) text.clear();
    static std::string shown;
    if(text!=shown){
        spdlog::info("GameUI: speech height {} bytes {} {}",height,text.size(),text);
        shown=text;
    }
    if(!text.empty()) out.add(Field::Speech,text);
}

bool HudSnapshot(ee_ui_layer& frame,uint8_t*,uint8_t* page,uint8_t* hudPage){
    if(!page) return false;
    Writer out(frame);
    Header header;
    switch(frame.page){
    case Crc32("P_Opsat"): case Crc32("P_Goals"): case Crc32("P_Goals_details"): case Crc32("P_Notes"):
    case Crc32("P_Datas"): case Crc32("P_Map"): case Crc32("P_map"): case Crc32("P_Equipment"):
    case Crc32("P_Email"): case Crc32("P_Image"): case Crc32("P_Sound"): case Crc32("P_Computer"):
    case Crc32("P_KeyPad"):
        // The OPSAT tabs, the map, data images and audio, terminals and keypads are native pages whose mouse
        // targets are the game's own rectangles. Our list cannot show them fully, so the game draws them.
        return false;
    case Crc32("P_QuickInventory_pc"): case Crc32("P_QuickInventory_New"):
        header.mode=Mode::Inventory;
        readInventory(out,page,frame.page==Crc32("P_QuickInventory_New"));
        break;
    case Crc32("P_Sniper"): case Crc32("P_EEV"): case Crc32("P_opticcable"): case Crc32("P_Camera"):
        header.mode=Mode::Optics;
        readPlay(header,out,page);
        out.add(Field::Message,caption(element(page,Crc32("L_Scan"))));
        break;
    case Crc32("P_ChatIngame"):
        out.add(Field::Chat,caption(element(page,Crc32("L_Chat")),0x6c));
        if(hudPage) readPlay(header,out,hudPage);
        break;
    default:
        readPlay(header,out,hudPage?hudPage:page);
        break;
    }
    out.finish(header);
    return true;
}
}

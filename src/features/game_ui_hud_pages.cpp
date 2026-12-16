#include "stdafx.h"
#include "scct_globals.hpp"
#include "virtual_keyboard.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_hud_pages.hpp"
#include <bit>
#include <cmath>
#include <span>

namespace GameUI {
std::string MenuLabel(const uint8_t*);
bool MenuSnapshot(ee::gameui::menu::Page&, uint8_t*);

namespace {
using namespace ee::gameui;
using namespace menu;
using Node = const uint8_t*;

template<class T>
T read(Node node,size_t offset){
    T value{};
    if(node && scct::IsReadable(node+offset,sizeof value)) std::memcpy(&value,node+offset,sizeof value);
    return value;
}

template<class T>
std::span<const T> range(Node node,size_t offset){
    auto first=read<uintptr_t>(node,offset);
    auto end=read<uintptr_t>(node,offset+sizeof(uintptr_t));
    if(!first || end<=first || (end-first)%sizeof(T) ||
       !scct::IsReadable(reinterpret_cast<Node>(first),end-first)) return {};
    return {reinterpret_cast<const T*>(first),(end-first)/sizeof(T)};
}

Node child(Node node,uint32_t id){
    for(auto entry:range<Node>(node,8))
        if(read<uint32_t>(entry,4)==id && (read<uint8_t>(entry,0x18)&1)) return entry;
    return nullptr;
}

Node element(Node node,uint32_t id){ return read<Node>(child(node,id),8); }

uint8_t frameAlpha(Node node,uint32_t id){
    return read<uint8_t>(read<Node>(element(node,id),4),7);
}

std::string label(Node node,uint32_t id,size_t offset=0x38){
    if(auto type=element(node,id)) return MenuLabel(type+offset);
    return {};
}

template<size_t N>
size_t copy(char (&target)[N],std::string_view text){
    size_t size=std::min(text.size(),N-1);
    while(size && size<text.size() && (uint8_t(text[size])&0xc0)==0x80) --size;
    if(size) std::memcpy(target,text.data(),size);
    target[size]=0;
    return size;
}

void add(Page& page,Kind kind,uint32_t id,std::string_view text,bool focused=false,int32_t value=0,bool enabled=true){
    if(text.empty() && kind!=Kind::Edit && kind!=Kind::Button) return;
    do{
        if(page.count>=std::size(page.controls)) return;
        auto& control=page.controls[page.count++];
        control={id,kind,uint8_t(focused),uint8_t(enabled),0,value};
        text.remove_prefix(copy(control.text,text));
    }while(!text.empty());
}

std::string utf8(std::wstring_view text){
    if(text.empty()) return {};
    std::string result(text.size()*4,0);
    auto count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),int(text.size()),
        result.data(),int(result.size()),nullptr,nullptr);
    result.resize(count);
    return result;
}

void caption(Page& out,Node node,uint32_t id){
    add(out,Kind::Text,id,label(node,id));
}

uint32_t slotImage(Node button,Node area,uint32_t imageId){
    struct Override { uint32_t child; Node material; };
    for(const auto& item:range<Override>(read<Node>(button,0x4c),4))
        if(item.child==imageId) return read<uint32_t>(item.material,4);
    return read<uint32_t>(read<Node>(element(area,imageId),0x2c),4);
}

void inventory(Page& out,Node page,std::span<const hud_pages::Slot> slots){
    if(!(read<uint8_t>(page,0x20)&2)) return;
    auto focus=read<Node>(page,0x24);
    auto hover=read<Node>(page,0x28);
    for(const auto& slot:slots){
        auto entry=child(page,slot.id);
        auto button=read<Node>(entry,8);
        if(!button) continue;
        auto area=read<Node>(button,0x1c);
        auto icon=slotImage(button,area,controlId("I_ItemImage"));
        if(!icon) continue;
        add(out,Kind::Button,slot.id,{},entry==focus || entry==hover,std::bit_cast<int32_t>(icon));
        auto share=slotImage(button,area,controlId("I_Share"));
        if(share) out.controls[out.count-1].checked=share==controlId("QI_share_icon_red")?2:1;
    }
    caption(out,page,controlId("L_SelectedItemName"));
    caption(out,page,controlId("L_SelectedItemAmmo"));
    caption(out,page,controlId("L_Switch"));
}

void keyboard(Page& out,Node page){
    auto state=VirtualKeyboard_Current(page);
    if(state.selection<0) return;
    copy(out.name,label(page,controlId("L_Title")));
    add(out,Kind::Edit,controlId("L_Text"),utf8(state.name));
    for(unsigned i=0;i<state.letters.size();++i)
        add(out,Kind::Button,0,utf8(state.letters.substr(i,1)),state.selection==int(i+1),int(i+1));
    auto accept=read<Node>(element(page,controlId("B_Accept")),0x1c);
    add(out,Kind::Button,controlId("B_Accept"),label(accept,controlId("L_Text")),state.selection==0);
}

struct ListRow { uint8_t data[0x3c]; };
struct Column { uint8_t data[0x20]; };

std::string rowText(const ListRow& row,char separator){
    std::string result;
    for(const auto& column:range<Column>(row.data,0x24)){
        if(!result.empty()) result+=separator;
        result+=MenuLabel(column.data);
    }
    return result.empty()?MenuLabel(row.data):result;
}

void remove(Page& out,uint32_t id){
    auto end=std::remove_if(out.controls,out.controls+out.count,[id](auto& c){ return c.id==id; });
    out.count=uint32_t(end-out.controls);
}

void music(Page& out,Node page){
    constexpr auto id=controlId("Lst_Songs");
    remove(out,id);
    auto list=element(page,id);
    auto rows=range<ListRow>(list,0x6c);
    const int selected=read<int16_t>(list,0xa8);
    const int visible=read<uint8_t>(list,0xa0);
    const int start=std::clamp(int(read<int16_t>(list,0xa2)),0,int(rows.size()));
    const bool focused=read<Node>(page,0x24)==child(page,id);
    for(int i=start;i<std::min(start+visible,int(rows.size()));++i)
        add(out,Kind::Item,id,rowText(rows[i],'\t'),focused && i==selected,i,read<uint32_t>(rows[i].data,0x30)!=0);
    constexpr auto scrollbar=controlId("Slider_profile");
    if(auto slider=child(page,scrollbar)){
        int last=std::max(1,int(rows.size())-visible);
        add(out,Kind::Slider,scrollbar," ",false,1000*start/last,(read<uint8_t>(slider,0x4c)&2)!=0);
    }
}

void continuePrompt(Page& out,Node node,bool compactPad=false){
    for(const auto id:{controlId("L_Continue"),controlId("L_Waiting")})
        add(out,Kind::Text,id,label(node,id),false,frameAlpha(node,id));
    auto press=label(node,controlId("L_Press"));
    auto next=label(node,controlId("L_ContinuePad"));
    if(!press.empty() && !next.empty())
        add(out,Kind::Text,controlId("L_ContinuePad"),compactPad?next:press+" A "+next,false,
            frameAlpha(node,controlId("L_ContinuePad")));
}

void training(Page& out,Node page,Node active){
    auto popup=active?active:page;
    auto list=element(popup,controlId("Lst_text"));
    auto title=label(read<Node>(list,0x40),controlId("L_Title"));
    if(!title.empty()) copy(out.name,title);
    std::string body;
    for(const auto& row:range<ListRow>(list,0x6c)){
        if(!body.empty()) body+='\n';
        body+=rowText(row,'\n');
    }
    add(out,Kind::Text,controlId("L_MSG"),body);
    add(out,Kind::Text,controlId("BG_ingame")," ",false,frameAlpha(popup,controlId("BG_ingame")));

    auto footer=read<uint32_t>(page,0x14)==controlId("P_Footer_training2")?page:read<Node>(list,0x54);
    continuePrompt(out,footer);
    for(auto id:{controlId("B_OK"),controlId("B_CANCEL")}){
        auto entry=child(footer,id);
        if(entry) add(out,Kind::Button,id,label(footer,id,0x28),read<Node>(footer,0x24)==entry,
            0,(read<uint8_t>(entry,0x4c)&2)!=0);
    }
}

void saveNotice(Page& out,Node page){
    for(auto id:{controlId("T_saving"),controlId("T_Warning")}) caption(out,page,id);
    if(read<uint32_t>(page,0x14)==controlId("P_SavingScreen1")) for(auto id:hud_pages::savingSteps)
        add(out,Kind::Slider,id," ",false,frameAlpha(page,id));
    auto progress=read<Node>(element(page,controlId("progress")),4);
    if(progress){
        const auto width=read<int16_t>(progress,10)-read<int16_t>(progress,8);
        add(out,Kind::Slider,controlId("progress")," ",false,std::clamp(width,0,213));
    }
}

void missionResult(Page& out,Node page){
    auto id=controlId("L_missionfailed");
    auto result=label(page,id);
    if(result.empty()){
        id=controlId("L_missionsuccess");
        result=label(page,id);
    }
    copy(out.name,result);
    add(out,Kind::Text,id,result,false,frameAlpha(page,id));
    // Magma can retain the final image keyframe until the opening animation first evaluates it.
    const int frameTime=read<int32_t>(page,0x1c);
    const int elapsed=read<int32_t>(page,0x18);
    const float frame=frameTime>0?float(elapsed)/frameTime:0;
    const auto fade=std::clamp((frame-16.f)/8.f,0.f,1.f);
    add(out,Kind::Text,controlId("Black")," ",false,int(std::lround(255*fade)));
    continuePrompt(out,page,true);
}
}

uint8_t* TrainingButtonArea(uint8_t* page){
    if(read<uint32_t>(page,0x14)==controlId("P_Footer_training2")) return page;
    return const_cast<uint8_t*>(read<Node>(element(page,controlId("Lst_text")),0x54));
}

bool HudPageSnapshot(menu::Page& out,uint8_t* page,uint8_t* trainingPage){
    using namespace hud_pages;
    const auto id=read<uint32_t>(page,0x14);
    if(!handled(id)) return false;
    out={};
    if(id==controlId("P_QuickInventory_pc")) inventory(out,page,pcSlots);
    else if(id==controlId("P_QuickInventory_New")) inventory(out,page,padSlots);
    else if(hud_pages::saving(id)) saveNotice(out,page);
    else if(id==controlId("P_endmission")) missionResult(out,page);
    else if(hud_pages::training(id)) training(out,page,trainingPage);
    else if(id==controlId("P_VirtualKeyboard")){
        MenuSnapshot(out,page);
        auto first=out.controls;
        auto end=std::remove_if(first,first+out.count,[](auto& c){return c.id!=0;});
        out.count=uint32_t(end-first);
        keyboard(out,page);
    }else{
        MenuSnapshot(out,page);
        if(id==controlId("P_MusicsList")) music(out,page);
        if(id==controlId("P_MsgBox") || id==controlId("P_GameOverOnline")){
            const auto body=id==controlId("P_MsgBox")?controlId("L_MSG"):controlId("L_ChatBox");
            remove(out,body);
            caption(out,page,body);
        }
        if(id==controlId("P_GameOverOnline")){
            caption(out,read<Node>(element(page,controlId("A_OverArea")),0x1c),controlId("L_OverText"));
            constexpr auto scrollbar=controlId("Slider_chat");
            auto slider=child(page,scrollbar);
            if(slider){
                auto value=read<float>(read<Node>(slider,8),0x8c);
                if(std::isfinite(value))
                    add(out,Kind::Slider,scrollbar," ",read<Node>(page,0x24)==slider,
                        int(std::lround(value)),(read<uint8_t>(slider,0x4c)&2)!=0);
            }
        }
    }
    return true;
}
}

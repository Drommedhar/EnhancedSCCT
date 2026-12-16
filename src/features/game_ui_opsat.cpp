#include "stdafx.h"
#include "game_ui_opsat.hpp"
#include "enhanced_page.hpp"
#include "scct_globals.hpp"
#include "ue_reflect.hpp"
#include "vendor/enhanced_engine/protocol/ee_gameui_hud.hpp"

namespace GameUI {
void SpeechSnapshot(ee::gameui::hud::Extra&,uint8_t*,uint8_t*);
bool MenuSnapshot(ee::gameui::menu::Page&,uint8_t*);
std::string MenuLabel(const uint8_t*);
std::string MenuUtf8(std::wstring_view);
namespace {
using namespace ee::gameui;
using namespace menu;
using Node=const uint8_t*;
using EnhancedPage::Field;

void append(Page& data,Control c,std::string_view text){
    do{
        size_t n=std::min(text.size(),sizeof(c.text)-1);
        while(n && n<text.size() && (uint8_t(text[n])&0xc0)==0x80) --n;
        if(data.count==std::size(data.controls)) return;
        if(n) std::memcpy(c.text,text.data(),n);
        c.text[n]=0;
        data.controls[data.count++]=c;
        text.remove_prefix(n);
        c.kind=Kind::Text;
    }while(!text.empty());
}

std::string columns(uint8_t* row){
    auto start=Field<uintptr_t>(row,0x24),end=Field<uintptr_t>(row,0x28);
    std::string result;
    if(start && end>start && end-start<=16*32 && (end-start)%32==0 &&
        scct::IsReadable(reinterpret_cast<Node>(start),end-start)){
        for(auto address=start;address<end;address+=32){
            auto column=MenuLabel(reinterpret_cast<Node>(address));
            if(column.empty()) continue;
            if(!result.empty()) result+="    ";
            result+=column;
        }
    }
    return result.empty()?MenuLabel(row):result;
}

void listRows(Page& data,uint8_t* list,uint32_t id){
    auto first=Field<uintptr_t>(list,0x6c),end=Field<uintptr_t>(list,0x70);
    constexpr int stride=0x3c;
    if(!first || end<=first || end-first>4096*stride || (end-first)%stride ||
        !scct::IsReadable(reinterpret_cast<Node>(first),end-first)) return;
    int count=int(end-first)/stride,current=Field<int16_t>(list,0xa8);
    bool filesInactive=id==controlId("Lst_files") && std::any_of(data.controls,data.controls+data.count,[](auto& c){
        return c.id==controlId("B_securityaccess") && c.focused;
    });
    int base=std::clamp(current-5,0,std::max(0,count-opsat::rows));
    for(int i=base;i<std::min(count,base+opsat::rows);i++){
        auto item=reinterpret_cast<uint8_t*>(first+i*stride);
        auto label=columns(item);
        if(id==controlId("Lst_Slots")) label=std::to_string(i+1);
        Control c{id,Kind::Item,uint8_t(i==current && !filesInactive),1,0,i};
        append(data,c,label);
    }
}

bool listId(uint32_t id){
    switch(id){
    case controlId("Lst_Main_Menu"): case controlId("Lst_Goals"): case controlId("Lst_Notes"):
    case controlId("Lst_Datas"): case controlId("Lst_Slots"): case controlId("Lst_files"): return true;
    default: return false;
    }
}

void children(Page& data,uint8_t* page){
    auto first=Field<uint8_t**>(page,8),last=Field<uint8_t**>(page,12);
    if(!first || last<=first || last-first>2048) return;
    for(;first!=last;first++){
        auto child=*first;
        if(!child || !(Field<uint8_t>(child,0x18)&1)) continue;
        auto id=Field<uint32_t>(child,4);
        auto element=Field<uint8_t*>(child,8);
        if(!element) continue;
        if(listId(id)) listRows(data,element,id);
        if(opsat::body(id)) append(data,{id,Kind::Text},MenuLabel(element+0x38));
        const char* symbol=nullptr;
        switch(id){
        case controlId("B_ClosePage"):case controlId("B_Close"):symbol="X";break;
        case controlId("B_ArrowPrev"):symbol="<";break;
        case controlId("B_ArrowNext"):symbol=">";break;
        case controlId("B_View1"):symbol="1";break;
        case controlId("B_View2"):symbol="2";break;
        case controlId("B_View3"):symbol="3";break;
        default:break;
        }
        if(symbol && MenuLabel(element+0x28).empty())
            append(data,{id,Kind::Button,uint8_t(child==Field<uint8_t*>(page,0x24)),1},symbol);
    }
}

template<class T> T property(ue::ObjectRef object,const char* name,T missing={}){
    if(!object.type) return missing;
    return ue::Read<T>(object.Open(),ue::FindProperty(object.type,name,nullptr)).value_or(missing);
}

template<class T> struct Array {
    const T* data;
    int count,capacity;
    const T* at(int i) const{
        if(!data || i<0 || i>=count || count>capacity || capacity>4096 || !scct::IsReadable(data+i,sizeof(T))) return nullptr;
        return data+i;
    }
};
std::string digits(Array<wchar_t> text){
    std::string result;
    for(int i=0;i<16;++i){
        auto ch=text.at(i);
        if(!ch || !*ch) break;
        if(*ch>127) return {};
        result.push_back(char(*ch));
    }
    return result;
}

// EMissionManager.sPSObjective, matched by the localized row to preserve category filtering and priority order.
using String=Array<wchar_t>;
struct Objective {
    String package,section,key,id;
    uint8_t category,rule;
    int rating;
    float limit;
    uint8_t status;
    int priority;
    String detail;
};
static_assert(sizeof(Objective)==80);

const wchar_t* terminated(String value){
    auto last=value.at(value.count-1);
    return last && !*last && scct::IsReadable(value.data,value.count*sizeof(wchar_t))?value.data:nullptr;
}

void objectiveStates(Page& data,uint8_t* view){
    auto controller=ue::Reference(Field<Node>(view,0x30));
    auto mission=ue::Reference(property<Node>(controller,"MISSION"));
    auto goals=property<Array<Objective>>(mission,"Objectives");
    std::string detail;
    for(int i=0;i<128;i++){
        auto goal=goals.at(i);
        if(!goal) break;
        auto package=terminated(goal->package),section=terminated(goal->section),key=terminated(goal->key);
        if(!package || !section || !key || goal->status>2) continue;
        auto localized=EnhancedPage::Text(section,key,package);
        if(localized.empty()) continue;
        for(unsigned j=0;j<data.count;j++){
            auto& c=data.controls[j];
            if(c.id!=controlId("Lst_Goals") || c.kind!=Kind::Item) continue;
            wchar_t label[256]{};
            if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,c.text,-1,label,256)) continue;
            if(CompareStringOrdinal(label,-1,localized.c_str(),-1,TRUE)!=CSTR_EQUAL) continue;
            c.checked=goal->status;
            auto detailKey=terminated(goal->detail);
            if(c.focused && detailKey && *detailKey){
                auto description=EnhancedPage::Text(section,detailKey,package);
                if(!description.starts_with(L"???")) detail=MenuUtf8(description);
            }
        }
    }
    if(!detail.empty()) append(data,{controlId("detailkey"),Kind::Text},detail);
}

// EKeyPad exposes result indicators, but no attempt counter. Count each
// rising edge once, clearing the session when the player leaves the device.
struct Attempts {
    Node active=nullptr;
    unsigned submitted=0;
    bool showing=false;
    void update(Node device,bool result){
        if(active!=device) *this={device};
        if(result && !showing) ++submitted;
        showing=result;
    }
};
Attempts attempts;

void keypad(Page& data,ue::ObjectRef device){
    strcpy_s(data.name,"Keypad");
    int selected=property<int>(device,"SelectedButton",-1);
    auto code=digits(property<Array<wchar_t>>(device,"InputedCode"));
    append(data,{controlId("InputedCode"),Kind::Text},code);
    constexpr std::string_view labels="123456789*0#";
    for(int i=0;i<12;i++)
        append(data,{opsat::key,Kind::Button,uint8_t(selected==i),1,0,i},labels.substr(i,1));
    auto linked=ue::Reference(property<Node>(device,"LinkedLowRes"));
    auto door=ue::Reference(property<Node>(linked.type?linked:device,"LinkedDoor"));
    auto terminal=door.type?door:linked.type?linked:device;
    if(terminal.type){
        if(auto name=scct::NameAnsi(terminal.name)) append(data,{controlId("LinkedDoor"),Kind::Text},name);
    }
    bool result=false;
    for(auto name:{"dDenied","dGranted"}){
        auto light=ue::Reference(property<Node>(device,name));
        if(light.type && !ue::ReadBool(light.Open(),ue::FindProperty(light.type,"bHidden","BoolProperty")).value_or(true)){
            result=true;
            append(data,{controlId(name),Kind::Text},name==std::string_view("dGranted")?"Access granted":"Access denied");
        }
    }
    attempts.update(static_cast<Node>(device.address),result);
    append(data,{controlId("Attempts"),Kind::Text},std::to_string(attempts.submitted));
}

// EHackingGameplay stores indices into each column's localized TextBit array.
struct Column {Array<uint8_t> parts;Array<Array<wchar_t>> labels;};
struct Address {Array<int> parts;Array<Node> meshes;uint32_t eliminated;};
std::string number(Array<Column> columns,Address address,int i){
    auto col=columns.at(i);
    auto index=address.parts.at(i);
    auto text=col && index?col->labels.at(*index):nullptr;
    return text?digits(*text):std::string{};
}

void hacking(Page& data,ue::ObjectRef device){
    strcpy_s(data.name,"Hacking");
    auto columns=property<Array<Column>>(device,"ColumnNumbers");
    auto candidates=property<Array<Address>>(device,"HackingPassBits");
    int selected=property<int>(device,"iSelectedPassBit",-1);
    for(int i=0;i<16;i++){
        auto row=candidates.at(i);
        if(!row) break;
        std::string label;
        for(int j=0;j<4;j++){
            if(j) label+='.';
            label+=number(columns,*row,j);
        }
        append(data,{opsat::candidate,Kind::Item,uint8_t(selected==i),uint8_t(!(row->eliminated&1)),0,i},label);
    }
    auto bits=property<Address>(device,"BitSet");
    auto locked=property<Array<uint8_t>>(device,"LockedBits");
    selected=property<int>(device,"iSelectedBit",-1);
    for(int i=0;i<4;i++){
        auto lock=locked.at(i);
        append(data,{opsat::bit,Kind::Button,uint8_t(i==selected),1,uint8_t(lock && *lock),i},number(columns,bits,i));
    }
    struct Info {float step,duration;int locks;float abortRange;};
    auto info=property<Info>(device,"CurrentHackInfo");
    float elapsed=property<float>(device,"fCurrentDuration");
    float left=std::max(0.f,info.duration-elapsed);
    int progress=info.duration>0?int(1000*std::clamp(left/info.duration,0.f,1.f)):0;
    append(data,{controlId("CurrentHackInfo"),Kind::Text,0,0,0,progress},std::format("{:.1f} s    {}",left,info.locks));
}
}

void TerminalSpeech(Page& data,uint8_t* computer){
    hud::Extra speech{};
    SpeechSnapshot(speech,computer,nullptr);
    hud::records(speech.data,speech.length,[&](hud::Field field,std::string_view text){
        if(field==hud::Field::Speech) append(data,{controlId("A_Communications"),Kind::Text},text);
    });
}

bool OpsatSnapshot(Page& data,uint8_t* view,uint8_t* page){
    auto id=Field<uint32_t>(page,0x14);
    if(!opsat::handles(id)) return false;
    data={};
    MenuSnapshot(data,page);
    auto end=std::remove_if(data.controls,data.controls+data.count,[](auto& row){
        return row.kind==Kind::Item || row.kind==Kind::Check || row.kind==Kind::Slider || opsat::body(row.id) ||
            row.id==controlId("B_EventsCatcher") || row.id==controlId("B_Empty");
    });
    data.count=uint32_t(end-data.controls);
    children(data,page);
    if(id==controlId("P_Goals") && EnhancedPage::Resolve()) objectiveStates(data,view);
    if(opsat::mapPage(id) && view){
        auto controller=Field<uint8_t*>(view,0x30);
        if(controller && scct::IsReadable(controller+0xf8,4)){
            int yaw=Field<int>(controller,0xf8)&65535;
            append(data,{controlId("MapCompass"),Kind::Text,0,0,0,yaw},{});
        }
    }
    return true;
}

bool DeviceSnapshot(Page& data,ee_ui_layer& frame,uint8_t* view){
    if(!view) return false;
    auto player=Field<uint8_t*>(view,0x30);
    if(!player || !scct::IsReadable(player+0x4ad,1)) return false;
    auto type=player[0x4ad];
    if(type!=3) attempts={};
    if(type!=1 && type!=3) return false;
    auto controller=ue::Reference(player);
    auto device=ue::Reference(property<Node>(controller,type==1?"HighResHacking":"HighResKeypad"));
    data={};
    auto x=frame.cursor_x,y=frame.cursor_y;
    frame={};
    frame.page=type==1?opsat::hack:opsat::keypad;
    frame.cursor_x=x;
    frame.cursor_y=y;
    if(type==1) hacking(data,device);
    else keypad(data,device);
    return true;
}

KeyResult OpsatClick(const Page& data,uint8_t* page,Point pointer){
    auto id=Field<uint32_t>(page,0x14);
    if(id==opsat::keypad || id==opsat::hack) return KeyResult::Native;
    opsat::Layout layout(id,data);
    int hit=layout.hit(int(pointer.x),int(pointer.y));
    if(hit<0) return id==controlId("P_Map") || id==controlId("P_map")?KeyResult::Native:KeyResult::Handled;
    auto& c=data.controls[hit];
    if(!c.enabled) return KeyResult::Handled;
    if(c.kind==Kind::Item){
        if(!EnhancedPage::FocusListItem(page,c.id,c.value)) return KeyResult::Handled;
        return c.id==controlId("Lst_Main_Menu") || c.focused?KeyResult::Activate:KeyResult::Handled;
    }
    if(!EnhancedPage::FocusTab(page,c.id)) return KeyResult::Handled;
    if(int k=layout.bar.at(hit);k>=0) spdlog::info("GameUI: command {} {}",layout.bar.command[k].key,layout.bar.command[k].label);
    return KeyResult::Activate;
}
}

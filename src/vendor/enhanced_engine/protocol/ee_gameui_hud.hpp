#pragma once
#include "ee_gameui_protocol.h"
#include <cstdint>
#include <algorithm>
#include <cstring>
#include <string_view>

namespace ee::gameui::hud {
enum class Field : uint8_t {
    Item, Secondary, Count, Reserve, Timer, Alarms, Prompt, Objective, Message,
    Title, Detail, Row, Selected, Chat, Team,
    // Appended: the conversation box (P_hud A_Communications), carried in Extra. Long text spans several records.
    Speech, End
};
enum class Mode : uint8_t { Play, Inventory, Opsat, Optics, Terminal, End };
struct Header {
    uint8_t version=1;
    Mode mode=Mode::Play;
    uint8_t health=255, light=255, noise=255, teammate=255;
    uint8_t reticle=0, reserved=0;
};
static_assert(sizeof(Header)==8);

// Each record is a field, byte count and UTF-8 bytes. Never split a code point.
class Writer {
    ee_ui_layer& frame;
public:
    explicit Writer(ee_ui_layer& target):frame(target){ frame.length=sizeof(Header); }
    bool add(Field key,std::string_view text){
        if(text.empty() || key>=Field::End || frame.length+2>=sizeof frame.labels) return false;
        size_t length=text.size();
        if(length>255) length=255;
        const size_t room=sizeof frame.labels-frame.length-2;
        if(length>room) length=room;
        while(length && length<text.size() && (uint8_t(text[length])&0xc0)==0x80) --length;
        if(!length) return false;
        auto out=frame.labels+frame.length;
        out[0]=char(key);
        out[1]=char(length);
        std::memcpy(out+2,text.data(),length);
        frame.length+=uint16_t(length+2);
        return true;
    }
    void finish(const Header& header){ std::memcpy(frame.labels,&header,sizeof header); }
};
template<class Visitor>
bool records(const char* data,size_t length,Visitor visit){
    size_t i=0;
    while(i<length){
        if(length-i<2) return false;
        auto key=Field(uint8_t(data[i++]));
        auto n=uint8_t(data[i++]);
        if(key>=Field::End || !n || n>length-i) return false;
        visit(key,std::string_view(data+i,n));
        i+=n;
    }
    return true;
}
template<class Visitor>
bool read(const ee_ui_layer& frame,Header& header,Visitor visit){
    if(frame.length<sizeof header || frame.length>sizeof frame.labels) return false;
    std::memcpy(&header,frame.labels,sizeof header);
    if(header.version!=1 || header.mode>=Mode::End || header.reserved || header.reticle>1) return false;
    for(auto value:{header.health,header.light,header.noise,header.teammate})
        if(value>100 && value!=255) return false;
    return records(frame.labels+sizeof header,frame.length-sizeof header,visit);
}

// Records that do not belong in the inline layer budget. A HUD layer whose slot is not UINT32_MAX carries this block
// in that pixel slot (format and stride zero), guarded by the layer sequence like menu::Page.
struct Extra {
    uint32_t length=0;
    char data[4092];
    // Splits text into consecutive records of the same key, never inside a code point. False when it did not fit.
    bool add(Field key,std::string_view text){
        if(key>=Field::End) return false;
        while(!text.empty()){
            size_t room=sizeof data-length;
            if(room<3) return false;
            size_t n=std::min<size_t>({text.size(),255,room-2});
            while(n && n<text.size() && (uint8_t(text[n])&0xc0)==0x80) --n;
            if(!n) return false;
            data[length]=char(key);
            data[length+1]=char(n);
            std::memcpy(data+length+2,text.data(),n);
            length+=uint32_t(n+2);
            text.remove_prefix(n);
        }
        return true;
    }
};
static_assert(sizeof(Extra)==4096);
inline bool valid(const Extra& extra){
    return extra.length<=sizeof extra.data && records(extra.data,extra.length,[](Field,std::string_view){});
}
}

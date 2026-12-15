#pragma once
#include "ee_gameui_protocol.h"
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ee::gameui::hud {
enum class Field : uint8_t {
    Item, Secondary, Count, Reserve, Timer, Alarms, Prompt, Objective, Message,
    Title, Detail, Row, Selected, Chat, Team, End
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
bool read(const ee_ui_layer& frame,Header& header,Visitor visit){
    if(frame.length<sizeof header || frame.length>sizeof frame.labels) return false;
    std::memcpy(&header,frame.labels,sizeof header);
    if(header.version!=1 || header.mode>=Mode::End || header.reserved || header.reticle>1) return false;
    for(auto value:{header.health,header.light,header.noise,header.teammate})
        if(value>100 && value!=255) return false;
    size_t i=sizeof header;
    while(i<frame.length){
        if(frame.length-i<2) return false;
        auto key=Field(uint8_t(frame.labels[i++]));
        auto n=uint8_t(frame.labels[i++]);
        if(key>=Field::End || !n || n>frame.length-i) return false;
        visit(key,std::string_view(frame.labels+i,n));
        i+=n;
    }
    return true;
}
}

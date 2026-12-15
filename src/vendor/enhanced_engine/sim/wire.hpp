#pragma once
#include "../protocol/ee_sim_protocol.h"
#include <windows.h>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace ee::sim {
using Packet=std::array<uint8_t,EE_SIM_MESSAGE_BYTES>;
inline void ensure(bool valid,const char* message){
    if(!valid) throw std::runtime_error(message);
}
template<class T> T decode(const Packet& packet){
    T value{};
    std::memcpy(&value,packet.data(),sizeof value);
    return value;
}
inline ee_sim_header header(const Packet& packet){
    auto h=decode<ee_sim_header>(packet);
    ensure(h.magic==EE_SIM_MAGIC && h.size>=sizeof h && h.size<=packet.size(),"Invalid message header");
    return h;
}
template<class T> T read(const Packet& packet){
    ensure(header(packet).size>=sizeof(T),"Truncated message payload");
    return decode<T>(packet);
}
template<class T> Packet encode(T value,uint16_t type,uint64_t sequence,uint16_t minor=EE_SIM_MINOR){
    ee_sim_header h{EE_SIM_MAGIC,EE_SIM_MAJOR,minor,type,0,sizeof(T),sequence,0};
    std::memcpy(&value,&h,sizeof h);
    Packet packet{};
    std::memcpy(packet.data(),&value,sizeof value);
    return packet;
}
uint64_t qpc();
double elapsedMs(uint64_t then);
bool next(std::ifstream& file,Packet& packet);
std::wstring channelBase(const std::wstring& name);

class Handle {
    HANDLE value=nullptr;
public:
    Handle()=default;
    ~Handle(){ reset(); }
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    HANDLE get() const { return value; }
    void reset(HANDLE replacement=nullptr){
        if(value) CloseHandle(value);
        value=replacement;
    }
};
class Channel {
    Handle map,updates,controls,process;
    ee_sim_shared* shared=nullptr;
    uint64_t identity=0;
    bool send(ee_sim_ring& ring,HANDLE event,const Packet& packet) const;
    bool receive(ee_sim_ring& ring,Packet& packet) const;
public:
    Channel()=default;
    Channel(const Channel&)=delete;
    Channel& operator=(const Channel&)=delete;
    ~Channel(){ close(); }
    void close();
    bool create(const std::wstring& base);
    bool connect(const std::wstring& base,uint64_t retired);
    bool alive() const;
    HANDLE updateEvent() const { return updates.get(); }
    HANDLE controlEvent() const { return controls.get(); }
    uint64_t producerIdentity() const { return identity; }
    bool publish(const Packet& packet) const { return send(shared->updates,updates.get(),packet); }
    bool control(const Packet& packet) const { return send(shared->controls,controls.get(),packet); }
    bool update(Packet& packet) const { return receive(shared->updates,packet); }
    bool response(Packet& packet) const { return receive(shared->controls,packet); }
    uint32_t behind() const;
};
}

#include "wire.hpp"
#include <algorithm>
#include <string_view>

namespace ee::sim {
uint64_t qpc(){
    LARGE_INTEGER tick;
    QueryPerformanceCounter(&tick);
    return tick.QuadPart;
}
double elapsedMs(uint64_t then){
    static const double frequency=[]{
        LARGE_INTEGER tick;
        QueryPerformanceFrequency(&tick);
        return double(tick.QuadPart);
    }();
    return double(qpc()-then)*1000.0/frequency;
}
bool next(std::ifstream& file,Packet& packet){
    if(file.peek()==EOF){
        ensure(file.eof() && !file.bad(),"Reading recording failed");
        return false;
    }
    packet={};
    ensure(bool(file.read(reinterpret_cast<char*>(packet.data()),sizeof(ee_sim_header))),"Truncated recording header");
    auto h=header(packet);
    ensure(bool(file.read(reinterpret_cast<char*>(packet.data()+sizeof h),h.size-sizeof h)),"Truncated recording payload");
    return true;
}
std::wstring channelBase(const std::wstring& name){
    constexpr std::wstring_view allowed=L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
    ensure(!name.empty() && name.size()<=80 && name.find_first_not_of(allowed)==name.npos,"Invalid simulation channel name");
    return L"Local\\EnhancedEngine.sim."+name;
}
static uint64_t creationTime(HANDLE process){
    FILETIME creation{},exit{},kernel{},user{};
    if(!GetProcessTimes(process,&creation,&exit,&kernel,&user)) return 0;
    return (uint64_t(creation.dwHighDateTime)<<32)|creation.dwLowDateTime;
}
static uint32_t acquire(uint32_t& word){
    static_assert(sizeof(LONG)==sizeof(word));
    return uint32_t(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(&word),0,0));
}
static void release(uint32_t& word,uint32_t value){
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&word),LONG(value));
}
void Channel::close(){
    if(shared) UnmapViewOfFile(shared);
    shared=nullptr;
    identity=0;
    map.reset();
    updates.reset();
    controls.reset();
    process.reset();
}
bool Channel::create(const std::wstring& base){
    map.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(ee_sim_shared),(base+L".map").c_str()));
    auto error=GetLastError();
    ensure(map.get()!=nullptr,"Creating simulation mapping failed");
    if(error==ERROR_ALREADY_EXISTS){
        close();
        return false;
    }
    updates.reset(CreateEventW(nullptr,FALSE,FALSE,(base+L".updates").c_str()));
    controls.reset(CreateEventW(nullptr,FALSE,FALSE,(base+L".controls").c_str()));
    ensure(updates.get() && controls.get(),"Creating simulation events failed");
    shared=static_cast<ee_sim_shared*>(MapViewOfFile(map.get(),FILE_MAP_WRITE,0,0,sizeof(ee_sim_shared)));
    ensure(shared!=nullptr,"Mapping simulation channel failed");
    shared->producer_pid=GetCurrentProcessId();
    shared->producer_creation_time=creationTime(GetCurrentProcess());
    ensure(shared->producer_creation_time!=0,"Reading producer creation time failed");
    shared->transport_version=EE_SIM_TRANSPORT_VERSION;
    release(shared->ready,EE_SIM_READY);
    return true;
}
bool Channel::connect(const std::wstring& base,uint64_t retired){
    map.reset(OpenFileMappingW(FILE_MAP_WRITE,FALSE,(base+L".map").c_str()));
    if(!map.get()) return false;
    shared=static_cast<ee_sim_shared*>(MapViewOfFile(map.get(),FILE_MAP_WRITE,0,0,sizeof(ee_sim_shared)));
    if(shared && acquire(shared->ready)==EE_SIM_READY && shared->transport_version==EE_SIM_TRANSPORT_VERSION){
        process.reset(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,shared->producer_pid));
        updates.reset(OpenEventW(SYNCHRONIZE,FALSE,(base+L".updates").c_str()));
        controls.reset(OpenEventW(EVENT_MODIFY_STATE,FALSE,(base+L".controls").c_str()));
        if(process.get()) identity=creationTime(process.get());
        if(identity && identity!=retired && identity==shared->producer_creation_time && controls.get() && updates.get() && alive())
            return true;
    }
    close();
    return false;
}
bool Channel::alive() const {
    return process.get() && WaitForSingleObject(process.get(),0)==WAIT_TIMEOUT;
}
bool Channel::send(ee_sim_ring& ring,HANDLE event,const Packet& packet) const {
    auto write=acquire(ring.write_sequence);
    if(write-acquire(ring.read_sequence)>=EE_SIM_RING_SLOTS) return false;
    std::memcpy(ring.slots[write%EE_SIM_RING_SLOTS],packet.data(),packet.size());
    release(ring.write_sequence,write+1);
    ensure(SetEvent(event)!=0,"Signaling simulation event failed");
    return true;
}
bool Channel::receive(ee_sim_ring& ring,Packet& packet) const {
    auto sequence=acquire(ring.read_sequence);
    auto pending=acquire(ring.write_sequence)-sequence;
    if(!pending) return false;
    ensure(pending<=EE_SIM_RING_SLOTS,"Invalid ring sequence");
    std::memcpy(packet.data(),ring.slots[sequence%EE_SIM_RING_SLOTS],packet.size());
    release(ring.read_sequence,sequence+1);
    return true;
}
uint32_t Channel::behind() const {
    auto& ring=shared->updates;
    auto read=acquire(ring.read_sequence);
    return acquire(ring.write_sequence)-read;
}
}

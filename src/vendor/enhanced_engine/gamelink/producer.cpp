#include "producer.hpp"
#include <algorithm>
#include <cstring>

namespace ee::gameui {
std::wstring channelBase(const std::wstring& name){
    constexpr std::wstring_view allowed=L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_-";
    sim::ensure(!name.empty() && name.size()<=80 && name.find_first_not_of(allowed)==name.npos,"Invalid game UI channel name");
    return L"Local\\EnhancedEngine.ui."+name;
}
std::wstring pixelsName(const std::wstring& base,uint32_t gamePid){
    return base+L".pixels."+std::to_wstring(gamePid);
}
std::wstring compositeName(const std::wstring& base,uint32_t gamePid){
    return base+L".composite."+std::to_wstring(gamePid);
}
static void store(uint32_t& word,uint32_t value){
    InterlockedExchange(reinterpret_cast<volatile LONG*>(&word),LONG(value));
}

Producer::Producer(ProducerConfig settings):config(std::move(settings)),base(channelBase(config.channel)){
    sim::ensure(config.videoSlots>=2 && config.slotPixels>=64 && config.slotPixels<=4096u*4096u,"Invalid game UI pixel slots");
    uint64_t bytes=sizeof(ee_ui_slot)+uint64_t(config.slotPixels)*4;
    uint64_t total=sizeof(ee_ui_pixels)+bytes*(uint64_t(config.videoSlots)+config.imageSlots);
    sim::ensure(total<=EE_UI_PIXELS_MAX_BYTES,"Game UI pixel mapping too large");
    slotBytes=uint32_t(bytes);
    wake.reset(CreateEventW(nullptr,FALSE,FALSE,nullptr));
    sim::ensure(wake.get()!=nullptr,"Creating game UI wake event failed");
    map.reset(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(total),pixelsName(base,GetCurrentProcessId()).c_str()));
    sim::ensure(map.get()!=nullptr && GetLastError()!=ERROR_ALREADY_EXISTS,"Creating game UI pixel mapping failed");
    pixels=static_cast<uint8_t*>(MapViewOfFile(map.get(),FILE_MAP_WRITE,0,0,size_t(total)));
    sim::ensure(pixels!=nullptr,"Mapping game UI pixels failed");
    auto header=reinterpret_cast<ee_ui_pixels*>(pixels);
    header->slot_bytes=slotBytes;
    header->slots=config.videoSlots+config.imageSlots;
    header->version=EE_UI_PIXELS_VERSION;
    store(header->magic,EE_UI_PIXELS_MAGIC);
}
Producer::~Producer(){
    quit=true;
    if(thread.get()){
        SetEvent(wake.get());
        WaitForSingleObject(thread.get(),INFINITE);
    }
    if(pixels) UnmapViewOfFile(pixels);
}
void Producer::start(){
    if(thread.get()) return;
    thread.reset(CreateThread(nullptr,0,entry,this,0,nullptr));
    sim::ensure(thread.get()!=nullptr,"Creating game UI worker failed");
}
DWORD WINAPI Producer::entry(void* self){
    try{ static_cast<Producer*>(self)->run(); }
    catch(...){ static_cast<Producer*>(self)->isLinked=false; }
    return 0;
}
template<class T> sim::Packet Producer::packet(T message,uint16_t type) const {
    ee_ui_header h{EE_UI_MAGIC,EE_UI_MAJOR,EE_UI_MINOR,type,0,sizeof(T),0,0};
    std::memcpy(&message,&h,sizeof h);
    sim::Packet result{};
    std::memcpy(result.data(),&message,sizeof message);
    return result;
}
template<class T> void Producer::enqueue(T message,uint16_t type){
    queue.push_back(packet(message,type));
    SetEvent(wake.get());
}
void Producer::window(HWND game,bool exclusive,bool borderless){
    std::scoped_lock guard(lock);
    uint32_t flags=(exclusive?EE_UI_WINDOW_EXCLUSIVE:0)|(borderless?EE_UI_WINDOW_BORDERLESS:0);
    if(game==gameWindow && flags==windowFlags) return;
    gameWindow=game;
    windowFlags=flags;
    windowDirty=true;
    SetEvent(wake.get());
}
void Producer::display(const DisplayInfo& info){
    std::scoped_lock guard(lock);
    auto [mode,width,height,monitor]=info;
    ee_ui_display message{{},mode,width,height,0,monitor.left,monitor.top,monitor.right,monitor.bottom};
    if(displayInfo && !std::memcmp(&*displayInfo,&message,sizeof message)) return;
    displayInfo=message;
    if(acknowledged&EE_UI_CAP_PRELOAD) enqueue(message,EE_UI_DISPLAY);
}
bool Producer::beginLoad(std::string_view map,uint32_t flags){
    std::scoped_lock guard(lock);
    if(load) enqueue(ee_ui_abort{{},load,EE_UI_ABORT_FALLBACK},EE_UI_ABORT);
    load=0;
    bool preload=!gameWindow && (flags&EE_UI_LOAD_PRELOAD) && (acknowledged&EE_UI_CAP_PRELOAD) && displayInfo;
    bool covered=!(windowFlags&EE_UI_WINDOW_EXCLUSIVE) || (acknowledged&EE_UI_CAP_COMPOSITE);
    if(!isLinked || (!gameWindow && !preload) || !covered) return false;
    if(!preload) flags&=~uint32_t(EE_UI_LOAD_PRELOAD);
    pendingLayer.reset();
    load=++loadCount;
    loadGeneration=generation;
    loadStarted=sim::qpc();
    nextImage=0;
    ready=false;
    offered={};
    latest={};
    command=0;
    shownSpeaker=-1;
    pendingProgress.reset();
    pendingFrame.reset();
    ee_ui_load_begin begin{{},load,flags};
    std::memcpy(begin.map,map.data(),std::min(map.size(),sizeof begin.map-1));
    enqueue(begin,EE_UI_LOAD_BEGIN);
    return true;
}
void Producer::progress(float value,uint32_t step,uint32_t steps){
    std::scoped_lock guard(lock);
    if(!load) return;
    pendingProgress=packet(ee_ui_load_progress{{},load,std::clamp(value,0.f,1.f),step,steps},EE_UI_LOAD_PROGRESS);
    SetEvent(wake.get());
}
void Producer::text(uint32_t kind,uint32_t index,std::string_view utf8){
    std::scoped_lock guard(lock);
    if(!load) return;
    uint32_t total=uint32_t(std::min<size_t>(utf8.size(),1u<<20));
    uint32_t offset=0;
    do{
        ee_ui_text chunk{{},load,kind,index,offset,total};
        chunk.length=uint16_t(std::min<uint32_t>(total-offset,EE_UI_TEXT_CHUNK));
        std::memcpy(chunk.utf8,utf8.data()+offset,chunk.length);
        enqueue(chunk,EE_UI_TEXT);
        offset+=chunk.length;
    }while(offset<total);
}
bool Producer::writeSlot(uint32_t slot,uint32_t sequence,PixelView view){
    auto [width,height,stride,source,format]=view;
    if(!source || !width || !height || stride<width*4 || uint64_t(width)*height>config.slotPixels) return false;
    auto at=pixels+sizeof(ee_ui_pixels)+size_t(slot)*slotBytes;
    auto header=reinterpret_cast<ee_ui_slot*>(at);
    store(header->begin,sequence);
    header->width=width;
    header->height=height;
    header->stride=width*4;
    header->format=format;
    for(uint32_t y=0;y<height;y++)
        std::memcpy(at+sizeof(ee_ui_slot)+size_t(y)*width*4,static_cast<const uint8_t*>(source)+size_t(y)*stride,size_t(width)*4);
    store(header->end,sequence);
    return true;
}
bool Producer::image(uint64_t expected,uint32_t kind,uint32_t index,PixelView view){
    std::scoped_lock guard(lock);
    if(!load || load!=expected || nextImage>=config.imageSlots) return false;
    uint32_t slot=config.videoSlots+nextImage;
    uint32_t sequence=++frameSequence;
    if(!writeSlot(slot,sequence,view)) return false;
    auto [width,height,stride,source,format]=view;
    nextImage++;
    enqueue(ee_ui_image{{},load,kind,index,slot,sequence,width,height,width*4,format},EE_UI_IMAGE);
    return true;
}
void Producer::video(uint64_t expected,uint32_t id,uint32_t state,VideoInfo info){
    std::scoped_lock guard(lock);
    if(!load || load!=expected) return;
    auto [width,height,frames,rateNum,rateDen]=info;
    if(state!=EE_UI_VIDEO_OPEN) pendingFrame.reset();
    enqueue(ee_ui_video{{},load,id,state,width,height,frames,rateNum,rateDen},EE_UI_VIDEO);
}
bool Producer::videoFrame(uint64_t expected,uint32_t id,uint32_t frame,PixelView view){
    uint64_t current;
    {
        std::scoped_lock guard(lock);
        current=load;
    }
    if(!current || current!=expected || !isLinked) return false;
    uint32_t slot=nextVideo++%config.videoSlots,sequence=++frameSequence;
    if(!writeSlot(slot,sequence,view)) return false;
    std::scoped_lock guard(lock);
    if(load!=current) return false;
    pendingFrame=packet(ee_ui_video_frame{{},load,id,frame,slot,sequence},EE_UI_VIDEO_FRAME);
    SetEvent(wake.get());
    return true;
}
void Producer::loadout(std::span<const uint32_t> types,uint32_t current){
    std::scoped_lock guard(lock);
    if(!load) return;
    ee_ui_loadout message{{},load,uint32_t(std::min<size_t>(types.size(),EE_UI_LOADOUTS)),current};
    std::copy_n(types.begin(),message.count,message.types);
    offered=message;
    enqueue(message,EE_UI_LOADOUT);
}
void Producer::endLoad(bool ok){
    std::scoped_lock guard(lock);
    if(!load) return;
    ready=ok;
    pendingProgress.reset();
    enqueue(ee_ui_load_end{{},load,uint32_t(ok?EE_UI_LOAD_OK:EE_UI_LOAD_FAILED)},EE_UI_LOAD_END);
    if(!ok) load=0;
}
Decision Producer::decide(Choice& choice){
    std::scoped_lock guard(lock);
    if(!load) return Decision::Stock;
    bool lost=!isLinked || generation!=loadGeneration;
    bool late=shownLoad!=load && sim::elapsedMs(loadStarted)>config.showTimeoutMs;
    if(lost || late){
        if(isLinked) enqueue(ee_ui_abort{{},load,EE_UI_ABORT_FALLBACK},EE_UI_ABORT);
        load=0;
        return Decision::Stock;
    }
    if(!ready || shownLoad!=load || latest.load!=load || !(latest.flags&EE_UI_CHOICE_CONFIRMED)) return Decision::Wait;
    choice=latest;
    return Decision::Apply;
}
void Producer::handover(){
    std::scoped_lock guard(lock);
    if(!load) return;
    enqueue(ee_ui_handover{{},load,sim::qpc()},EE_UI_HANDOVER);
    load=0;
}
void Producer::abort(uint32_t reason){
    std::scoped_lock guard(lock);
    if(!load) return;
    enqueue(ee_ui_abort{{},load,reason},EE_UI_ABORT);
    load=0;
}
uint64_t Producer::activeLoad() const {
    std::scoped_lock guard(lock);
    return load;
}
bool Producer::presenting() const {
    std::scoped_lock guard(lock);
    return load && isLinked && generation==loadGeneration && shownLoad==load;
}
void Producer::scene(uint32_t surface,uint32_t flags){
    std::scoped_lock guard(lock);
    if(currentScene.surface==surface && currentScene.flags==flags && currentScene.serial) return;
    currentScene={{},++sceneSerial,surface,flags};
    shownSurface=EE_UI_SURFACE_NONE;
    pendingLayer.reset();
    sceneDirty=true;
    SetEvent(wake.get());
}
std::wstring Producer::composite() const {
    return compositeName(base,GetCurrentProcessId());
}
uint32_t Producer::sceneShown() const {
    return isLinked?shownSurface.load():EE_UI_SURFACE_NONE;
}
bool Producer::layer(ee_ui_layer metadata,const menu::Page* page){
    if(page && !menu::valid(*page)) return false;
    return sendLayer(metadata,page,page?sizeof(*page):0);
}
bool Producer::layer(ee_ui_layer metadata,const hud::Extra& extra){
    if(!hud::valid(extra)) return false;
    return sendLayer(metadata,&extra,extra.length?sizeof extra:0);
}
bool Producer::sendLayer(ee_ui_layer metadata,const void* block,size_t bytes){
    std::scoped_lock guard(lock);
    if(load || !isLinked || !currentScene.surface) return false;
    metadata.serial=currentScene.serial;
    if(!(acknowledged&EE_UI_CAP_SEMANTIC)) return false;
    metadata.slot=UINT32_MAX;
    metadata.sequence=++frameSequence;
    if(bytes){
        if(bytes+sizeof(ee_ui_slot)>slotBytes) return false;
        metadata.slot=nextVideo++%config.videoSlots;
        auto at=pixels+sizeof(ee_ui_pixels)+size_t(metadata.slot)*slotBytes;
        auto header=reinterpret_cast<ee_ui_slot*>(at);
        store(header->begin,metadata.sequence);
        header->width=header->height=header->stride=header->format=0;
        std::memcpy(at+sizeof(*header),block,bytes);
        store(header->end,metadata.sequence);
    }
    pendingLayer=packet(metadata,EE_UI_LAYER);
    SetEvent(wake.get());
    return true;
}
void Producer::input(uint32_t button,uint32_t state,float x,float y){
    std::scoped_lock guard(lock);
    if(isLinked && (acknowledged&EE_UI_CAP_INPUT)) enqueue(ee_ui_input{{},button,state,x,y},EE_UI_INPUT);
}
void Producer::resend(){
    if(displayInfo && (acknowledged&EE_UI_CAP_PRELOAD)) queue.push_back(packet(*displayInfo,EE_UI_DISPLAY));
    sceneDirty=currentScene.serial!=0;
}

void Producer::receive(const sim::Packet& p,uint64_t session,sim::Handle& presenter,bool& acked){
    auto h=sim::decode<ee_ui_header>(p);
    sim::ensure(acked || h.type==EE_UI_ACK,"Expected presenter ACK");
    if(h.type==EE_UI_ACK){
        ee_ui_ack ack{};
        sim::ensure(h.size>=sizeof ack,"Truncated game UI ACK");
        std::memcpy(&ack,p.data(),sizeof ack);
        sim::ensure(!acked && ack.session_id==session && ack.result==EE_UI_ACCEPTED && ack.major==EE_UI_MAJOR &&
            (ack.capabilities&EE_UI_CAPABILITIES_REQUIRED)==EE_UI_CAPABILITIES_REQUIRED,"Game UI presenter refused the session");
        presenter.reset(OpenProcess(SYNCHRONIZE,FALSE,ack.presenter_pid));
        sim::ensure(presenter.get()!=nullptr,"Game UI presenter process not found");
        presenterWindow=reinterpret_cast<HWND>(uintptr_t(ack.presenter_window));
        AllowSetForegroundWindow(ack.presenter_pid);
        acked=true;
        std::scoped_lock guard(lock);
        acknowledged=ack.minor>=1?ack.capabilities&EE_UI_CAPABILITIES:ack.capabilities&EE_UI_CAPABILITIES_REQUIRED;
        windowDirty=true;
        resend();
        ++generation;
        isLinked=true;
    }
    else if(h.type==EE_UI_SCENE_SHOWN && h.size>=sizeof(ee_ui_scene_shown)){
        auto shown=sim::decode<ee_ui_scene_shown>(p);
        std::scoped_lock guard(lock);
        if(shown.serial==currentScene.serial && (!shown.surface || shown.surface==currentScene.surface)) shownSurface=shown.surface;
    }
    else if(h.type==EE_UI_SHOWN && h.size>=sizeof(ee_ui_shown)){
        ee_ui_shown shown;
        std::memcpy(&shown,p.data(),sizeof shown);
        shownLoad=shown.load_id;
    }
    else if(h.type==EE_UI_HIDDEN && h.size>=sizeof(ee_ui_hidden)){
        auto hidden=sim::decode<ee_ui_hidden>(p);
        std::scoped_lock guard(lock);
        if(hidden.load_id==load) load=0;
    }
    else if(h.type==EE_UI_CHOICE && h.size>=sizeof(ee_ui_choice)){
        ee_ui_choice choice;
        std::memcpy(&choice,p.data(),sizeof choice);
        std::scoped_lock guard(lock);
        auto last=offered.types+offered.count;
        if(choice.load_id==load && std::find(offered.types,last,choice.loadout)!=last)
            latest={choice.load_id,choice.loadout,choice.flags};
    }
    else if(h.type==EE_UI_VIDEO_CONTROL && h.size>=sizeof(ee_ui_video_control)){
        ee_ui_video_control video;
        std::memcpy(&video,p.data(),sizeof video);
        std::scoped_lock guard(lock);
        if(video.load_id==load && video.command==EE_UI_VIDEO_SPEAKER) shownSpeaker=int32_t(video.video_id);
        else if(video.load_id==load) command=video.command;
    }
}
sim::Packet Producer::greeting(uint64_t session) const {
    std::scoped_lock guard(lock);
    auto size=uint32_t(sizeof(ee_ui_pixels)+uint64_t(slotBytes)*(config.videoSlots+config.imageSlots));
    return packet(ee_ui_hello{{},session,EE_UI_CAPABILITIES,EE_UI_CAPABILITIES_REQUIRED,0,EE_UI_MINOR,
        GetCurrentProcessId(),uint64_t(uintptr_t(gameWindow)),size},EE_UI_HELLO);
}
bool Producer::send(sim::Channel& channel,uint64_t session,uint64_t& sequence,sim::Packet& p){
    uint64_t next=sequence+1,time=uint64_t(sim::elapsedMs(session)*1000);
    std::memcpy(p.data()+offsetof(ee_ui_header,sequence),&next,sizeof next);
    std::memcpy(p.data()+offsetof(ee_ui_header,time_us),&time,sizeof time);
    if(!channel.publish(p)) return false;
    sequence=next;
    return true;
}
void Producer::flush(sim::Channel& channel,uint64_t session,uint64_t& sequence){
    std::unique_lock guard(lock);
    if(windowDirty){
        auto message=packet(ee_ui_window{{},uint64_t(uintptr_t(gameWindow)),windowFlags},EE_UI_WINDOW);
        if(send(channel,session,sequence,message)) windowDirty=false;
    }
    while(!queue.empty() && send(channel,session,sequence,queue.front())) queue.pop_front();
    if(queue.empty() && sceneDirty){
        auto message=packet(currentScene,EE_UI_SCENE);
        if(send(channel,session,sequence,message)) sceneDirty=false;
    }
    if(queue.empty() && !sceneDirty && pendingLayer && send(channel,session,sequence,*pendingLayer)) pendingLayer.reset();
    if(queue.empty() && pendingProgress && send(channel,session,sequence,*pendingProgress)) pendingProgress.reset();
    if(queue.empty() && pendingFrame && send(channel,session,sequence,*pendingFrame)) pendingFrame.reset();
    bool keep=load && shownLoad==load && gameWindow;
    HWND game=gameWindow;
    guard.unlock();
    // The game window comes forward when the player returns to it (taskbar, alt-tab) during a presented load.
    if(keep && GetForegroundWindow()==game)
        if(auto hwnd=presenterWindow.load(); hwnd && IsWindowVisible(hwnd)) SetForegroundWindow(hwnd);
}
void Producer::run(){
    sim::Channel channel;
    sim::Handle presenter;
    uint64_t session=0,sequence=0,control=0,beat=0,presenterBeat=0,helloAt=0;
    bool acked=false;
    auto receiver=base+L".receiver";
    auto drop=[&]{
        channel.close();
        presenter.reset();
        session=0;
        acked=false;
        isLinked=false;
        presenterWindow=nullptr;
        acknowledged=0;
        shownSurface=EE_UI_SURFACE_NONE;
        std::scoped_lock guard(lock);
        load=0;
        queue.clear();
        pendingProgress.reset();
        pendingFrame.reset();
        pendingLayer.reset();
    };
    while(!quit){
        WaitForSingleObject(wake.get(),20);
        HANDLE owner=OpenMutexW(SYNCHRONIZE,FALSE,receiver.c_str());
        if(owner) CloseHandle(owner);
        if(!owner){
            if(session) drop();
            continue;
        }
        try{
            if(!session){
                if(!channel.create(base)) continue;
                session=sim::qpc();
                sequence=control=0;
                helloAt=session;
                auto hello=greeting(session);
                sim::ensure(send(channel,session,sequence,hello),"Game UI ring refused HELLO");
            }
            sim::Packet p;
            for(uint32_t i=0;i<EE_SIM_RING_SLOTS && channel.response(p);i++){
                ee_ui_header h;
                std::memcpy(&h,p.data(),sizeof h);
                sim::ensure(h.magic==EE_UI_MAGIC && h.major==EE_UI_MAJOR && h.size>=sizeof h && h.size<=p.size() &&
                    h.sequence==++control,"Invalid game UI control");
                receive(p,session,presenter,acked);
                if(acked) presenterBeat=sim::qpc();
            }
            bool dead=acked?WaitForSingleObject(presenter.get(),0)!=WAIT_TIMEOUT || sim::elapsedMs(presenterBeat)>EE_UI_TIMEOUT_MS
                           :sim::elapsedMs(helloAt)>EE_UI_TIMEOUT_MS;
            if(dead){
                drop();
                continue;
            }
            if(!acked) continue;
            if(sim::elapsedMs(beat)>=EE_UI_HEARTBEAT_MS*0.6){
                auto heartbeat=packet(ee_ui_header{},EE_UI_HEARTBEAT);
                if(send(channel,session,sequence,heartbeat)) beat=sim::qpc();
            }
            flush(channel,session,sequence);
        }
        catch(const std::exception&){
            drop();
        }
    }
    if(session && acked){
        auto goodbye=packet(ee_ui_header{},EE_UI_GOODBYE);
        send(channel,session,sequence,goodbye);
    }
    drop();
}
}

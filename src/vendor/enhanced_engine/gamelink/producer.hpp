#pragma once
// Game side of the game UI presenter link. The game owns load state and applies every choice itself. Nothing
// here blocks the calling thread: a worker owns the transport, and a missing, late or dead presenter turns the
// current load back to the game's own UI. Build it into the game mod and into test producers unchanged.
#include "../protocol/ee_gameui_protocol.h"
#include "../sim/wire.hpp"
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>

namespace ee::gameui {
std::wstring channelBase(const std::wstring& name);
std::wstring pixelsName(const std::wstring& base,uint32_t gamePid);

struct ProducerConfig {
    std::wstring channel=L"EnhancedEngine";
    uint32_t videoSlots=3,imageSlots=6,slotPixels=640*480;
    uint32_t showTimeoutMs=2000;
};
struct PixelView {
    uint32_t width,height,stride;
    const void* source;
    uint32_t format=EE_UI_BGRA8;
};
struct VideoInfo {
    uint32_t width,height,frames,rateNum,rateDen;
};
struct Choice {
    uint64_t load=0;
    uint32_t loadout=0,flags=0;
};
// Stock: run the game's own UI for this load. Wait: keep waiting, the presenter is up and the player has not
// chosen yet. Apply: apply the choice, then call handover() once the game has presented a frame of its own.
enum class Decision { Stock, Wait, Apply };

class Producer {
public:
    explicit Producer(ProducerConfig config);
    ~Producer();
    Producer(const Producer&)=delete;
    Producer& operator=(const Producer&)=delete;

    void start();
    bool linked() const { return isLinked.load(); }
    void window(HWND game,bool exclusive);
    // Starts a presented load. False means no presenter: keep the stock UI for this load.
    bool beginLoad(std::string_view map,uint32_t flags);
    void progress(float value,uint32_t step,uint32_t steps);
    void text(uint32_t kind,uint32_t index,std::string_view utf8);
    bool image(uint64_t expected,uint32_t kind,uint32_t index,PixelView view);
    void video(uint64_t expected,uint32_t id,uint32_t state,VideoInfo info={});
    // Safe from a decoder thread. Frames larger than a slot are refused.
    bool videoFrame(uint64_t expected,uint32_t id,uint32_t frame,PixelView view);
    uint32_t videoCommand() const { return command.load(); }
    void loadout(std::span<const uint32_t> types,uint32_t current);
    void endLoad(bool ok);
    Decision decide(Choice& choice);
    void handover();
    void abort(uint32_t reason);
    uint64_t activeLoad() const;
    bool presenting() const;

private:
    sim::Packet greeting(uint64_t session) const;
    void receive(const sim::Packet& p,uint64_t session,sim::Handle& presenter,bool& acked);
    ProducerConfig config;
    std::wstring base;
    sim::Handle wake,thread,map;
    std::atomic<bool> quit=false,isLinked=false;
    std::atomic<uint64_t> generation=0,shownLoad=0;
    std::atomic<uint32_t> command=0,nextVideo=0,frameSequence=0;
    std::atomic<HWND> presenterWindow=nullptr;
    uint8_t* pixels=nullptr;
    uint32_t slotBytes=0;

    mutable std::mutex lock;
    std::deque<sim::Packet> queue;
    std::optional<sim::Packet> pendingProgress,pendingFrame;
    HWND gameWindow=nullptr;
    uint32_t windowFlags=0;
    bool windowDirty=false;
    uint64_t load=0,loadGeneration=0,loadStarted=0,loadCount=0;
    uint32_t nextImage=0;
    bool ready=false;
    ee_ui_loadout offered{};
    Choice latest;

    template<class T> void enqueue(T message,uint16_t type);
    template<class T> sim::Packet packet(T message,uint16_t type) const;
    bool writeSlot(uint32_t slot,uint32_t sequence,PixelView view);
    static DWORD WINAPI entry(void* self);
    void run();
    void flush(sim::Channel& channel,uint64_t session,uint64_t& sequence);
    static bool send(sim::Channel& channel,uint64_t session,uint64_t& sequence,sim::Packet& packet);
};
}

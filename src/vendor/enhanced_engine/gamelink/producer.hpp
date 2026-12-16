#pragma once
// Game side of the game UI presenter link. The game owns load state and applies every choice itself. Nothing
// here blocks the calling thread: a worker owns the transport, and a missing, late or dead presenter turns the
// current load back to the game's own UI. Build it into the game mod and into test producers unchanged.
#include "../protocol/ee_gameui_protocol.h"
#include "../protocol/ee_gameui_menu.hpp"
#include "../protocol/ee_gameui_hud.hpp"
#include "../sim/wire.hpp"
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ee::gameui {
std::wstring channelBase(const std::wstring& name);
std::wstring pixelsName(const std::wstring& base,uint32_t gamePid);
// The exclusive fullscreen frame mapping the presenter creates for a game process.
std::wstring compositeName(const std::wstring& base,uint32_t gamePid);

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
struct DisplayInfo {
    uint32_t mode=EE_UI_DISPLAY_WINDOWED,width=0,height=0;
    RECT monitor{};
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
    // Capabilities both sides acknowledged in the current session, 0 when not linked.
    uint32_t capabilities() const { return linked()?acknowledged.load():0; }
    void window(HWND game,bool exclusive,bool borderless=false);
    // The configured mode and size, and the monitor the game uses. Kept and resent to every new presenter.
    void display(const DisplayInfo& info);
    // Starts a presented load. False means no presenter: keep the stock UI for this load. With
    // EE_UI_LOAD_PRELOAD the load may start before the game window exists, if the presenter supports it.
    bool beginLoad(std::string_view map,uint32_t flags);
    void progress(float value,uint32_t step,uint32_t steps);
    void text(uint32_t kind,uint32_t index,std::string_view utf8);
    bool image(uint64_t expected,uint32_t kind,uint32_t index,PixelView view);
    void video(uint64_t expected,uint32_t id,uint32_t state,VideoInfo info={});
    // Safe from a decoder thread. Frames larger than a slot are refused.
    bool videoFrame(uint64_t expected,uint32_t id,uint32_t frame,PixelView view);
    uint32_t videoCommand() const { return command.load(); }
    // The speaker the presenter's briefing shows, -1 before it shows one.
    int32_t speaker() const { return shownSpeaker.load(); }
    void loadout(std::span<const uint32_t> types,uint32_t current);
    void endLoad(bool ok);
    Decision decide(Choice& choice);
    void handover();
    void abort(uint32_t reason);
    uint64_t activeLoad() const;
    bool presenting() const;
    // The presenter's frame mapping for this process (exclusive fullscreen).
    std::wstring composite() const;

    // What the game shows outside a load (EE_UI_SURFACE_*, EE_UI_SCENE_*). Cheap to call every frame: only a change
    // is sent. sceneShown() is the surface the presenter acknowledged for the latest scene: NONE until then and
    // after the presenter is lost. The game hides its own HUD only while this reports HUD.
    void scene(uint32_t surface,uint32_t flags);
    uint32_t sceneShown() const;
    bool layer(ee_ui_layer metadata,const menu::Page* page=nullptr);
    // A HUD layer with records beyond the inline budget. An empty block sends the layer inline.
    bool layer(ee_ui_layer metadata,const hud::Extra& extra);
    // Pad input read by the game while the presenter has the foreground.
    void input(uint32_t button,uint32_t state,float x=0,float y=0);
private:
    sim::Packet greeting(uint64_t session) const;
    void receive(const sim::Packet& p,uint64_t session,sim::Handle& presenter,bool& acked);
    ProducerConfig config;
    std::wstring base;
    sim::Handle wake,thread,map;
    std::atomic<bool> quit=false,isLinked=false;
    std::atomic<int32_t> shownSpeaker=-1;
    std::atomic<uint32_t> acknowledged=0,shownSurface=EE_UI_SURFACE_NONE;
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
    // Minor 1 state, resent to each new session.
    std::optional<ee_ui_display> displayInfo;
    ee_ui_scene currentScene{};
    uint64_t sceneSerial=0;
    bool sceneDirty=false;
    std::optional<sim::Packet> pendingLayer;
    void resend();

    template<class T> void enqueue(T message,uint16_t type);
    template<class T> sim::Packet packet(T message,uint16_t type) const;
    bool writeSlot(uint32_t slot,uint32_t sequence,PixelView view);
    bool sendLayer(ee_ui_layer metadata,const void* block,size_t bytes);
    static DWORD WINAPI entry(void* self);
    void run();
    void flush(sim::Channel& channel,uint64_t session,uint64_t& sequence);
    static bool send(sim::Channel& channel,uint64_t session,uint64_t& sequence,sim::Packet& packet);
};
}

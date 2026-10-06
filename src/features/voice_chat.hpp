#pragma once

#include <objbase.h>

namespace dvoice { struct IDirectPlay8Peer; }

// A COM object with one interface besides IUnknown, as the exe's CoCreateInstance expects it
template <class Self, class Interface>
class ComObject : public Interface
{
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
    {
        if (!out)
            return E_POINTER;

        if (iid == IID_IUnknown || iid == Self::Iid)
        {
            *out = static_cast<Interface*>(this);
            this->AddRef();
            return S_OK;
        }

        *out = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return InterlockedIncrement(&m_refs);
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        const LONG refs = InterlockedDecrement(&m_refs);
        if (refs == 0)
            delete static_cast<Self*>(this);
        return refs;
    }

    static HRESULT Create(REFIID iid, void** out)
    {
        if (!out)
            return E_POINTER;

        *out = nullptr;
        auto object = new (std::nothrow) Self();
        if (!object)
            return E_OUTOFMEMORY;

        const HRESULT hr = object->QueryInterface(iid, out);
        object->Release();
        return hr;
    }

private:
    LONG m_refs = 1;
};

// DirectPlay Voice objects, as CoCreateInstance would return them: *out holds one reference on S_OK
HRESULT VoiceChat_CreateTest(REFIID iid, void** out);
HRESULT VoiceChat_CreateServer(REFIID iid, void** out);
HRESULT VoiceChat_CreateClient(REFIID iid, void** out);

HRESULT VoiceChat_CreatePeer(REFIID iid, void** out);
HRESULT VoiceChat_CreateAddress(REFIID iid, void** out);

// The UDP port the host listens on for voice. Set by VoicePort in EnhancedSCCT.ini.
uint16_t VoiceChat_Port();

// Switches the session's voice link to host mode when the game promotes a joiner to host
bool VoiceChat_InstallPromotionHook();

// Formats the executable's known GUID by name, all others as GUID strings
std::string VoiceChat_GuidName(const GUID& guid);

inline constexpr bool bVoiceChatStatsLog = false;

// Voice is 16 kHz mono S16 on the wire, in 20 ms frames
constexpr int VoiceChatRate  = 16000;
constexpr int VoiceChatFrame = 320;

// Push-to-talk state for the player's Whistle binding.
bool VoiceChat_InstallPushToTalk();
bool VoiceChat_PushToTalkEnabled();
void VoiceChat_SetPushToTalk(bool on);   // Saved to the ini
void VoiceChat_ResolvePushToTalk();
bool VoiceChat_PushToTalkActive();
bool VoiceChat_PushToTalkHeld();

// Recording devices SDL can see right now, or -1 if SDL's audio subsystem would not start
int VoiceChat_CountRecordingDevices();

// Names are UTF-8, empty selects Windows' default recording device
std::vector<std::string> VoiceChat_RecordingDevices();
std::string VoiceChat_InputDevice();
void VoiceChat_SetInputDevice(const std::string& name);

// Open and close on the game thread; frames can be read from any thread.
bool VoiceChat_OpenCapture();
void VoiceChat_CloseCapture();

struct VoiceChatFrameOut
{
    uint8_t  data[400];   // one Opus packet
    int      bytes;       // its length, or a negative Opus error
    int      sample;      // the microphone's loudest |sample| in the frame, 0..32768
    uint32_t level;       // the same on DirectPlay Voice's 0..99 peak scale
};

// Reads the next complete 20 ms encoded frame.
bool VoiceChat_ReadFrame(VoiceChatFrameOut& out);

// Open and close on the game thread; talkers are fed and dropped from any thread, and each is played
// through its own jitter buffer.
bool VoiceChat_OpenPlayback();
void VoiceChat_ClosePlayback();
void VoiceChat_Receive(DWORD talker, uint16_t sequence, const uint8_t* packet, int bytes);
void VoiceChat_DropTalker(DWORD talker);

// Every datagram between two patched games starts with this. The version changes with the format, so
// two different builds ignore each other instead of misreading.
#pragma pack(push, 1)
struct VoiceChatHeader
{
    char     magic[4];
    uint8_t  version;
    uint8_t  kind;
    uint16_t sequence;
};
#pragma pack(pop)
static_assert(sizeof(VoiceChatHeader) == 8);

inline constexpr char    VoiceChatMagic[4] = { 'S', 'C', 'V', 'O' };
inline constexpr uint8_t VoiceChatVersion  = 3;

enum VoiceChatKind : uint8_t
{
    VoiceChatOpus = 1,    // one Opus packet; sequence counts the frames sent
    VoiceChatHello,       // joiner -> host, until answered
    VoiceChatWelcome,     // host -> joiner
    VoiceChatKeepalive,   // both ways, while connected
    VoiceChatBye,         // both ways, on Close
};

// One 20 ms Opus packet to the other player, through the peer
HRESULT VoiceChat_SendFrame(dvoice::IDirectPlay8Peer* peer, uint16_t sequence, const uint8_t* packet, int bytes);

// A whole datagram from one talker, header included; false if it is not voice
bool VoiceChat_ReceivePacket(DWORD talker, const uint8_t* data, DWORD bytes);

// A talker who has left: stops their playback and forgets their receive stats
void VoiceChat_TalkerGone(DWORD talker);

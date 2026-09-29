#pragma once

#include <objbase.h>

// The slice of DirectPlay Voice and DirectPlay8 this patch uses. dvoice.h and dplay8.h are not in the
// Windows SDK, so this is declared from the documented layout. The GUIDs are the ones the exe passes,
// and voice_chat.cpp compares them with the exe's own copies before anything is installed.
namespace dvoice
{
    inline constexpr GUID CLSID_DirectPlayVoiceTest   = { 0x0F0F094B, 0xB01C, 0x4091, { 0xA1, 0x4D, 0xDD, 0x0C, 0xD8, 0x07, 0x71, 0x1A } };
    inline constexpr GUID IID_IDirectPlayVoiceTest    = { 0xD26AF734, 0x208B, 0x41DA, { 0x82, 0x24, 0xE0, 0xCE, 0x79, 0x81, 0x0B, 0xE1 } };
    inline constexpr GUID CLSID_DirectPlayVoiceServer = { 0xD3F5B8E6, 0x9B78, 0x4A4C, { 0x94, 0xEA, 0xCA, 0x23, 0x97, 0xB6, 0x63, 0xD3 } };
    inline constexpr GUID IID_IDirectPlayVoiceServer  = { 0xFAA1C173, 0x0468, 0x43B6, { 0x8A, 0x2A, 0xEA, 0x8A, 0x4F, 0x20, 0x76, 0xC9 } };
    inline constexpr GUID CLSID_DirectPlayVoiceClient = { 0xB9F3EB85, 0xB781, 0x4AC1, { 0x8D, 0x90, 0x93, 0xA0, 0x5E, 0xE3, 0x7D, 0x7D } };
    inline constexpr GUID IID_IDirectPlayVoiceClient  = { 0x1DFDC8EA, 0xBCF7, 0x41D6, { 0xB2, 0x95, 0xAB, 0x64, 0xB3, 0xB2, 0x33, 0x06 } };
    inline constexpr GUID CLSID_DirectPlay8Peer       = { 0x286F484D, 0x375E, 0x4458, { 0xA2, 0x72, 0xB1, 0x38, 0xE2, 0xF8, 0x0A, 0x6A } };
    inline constexpr GUID IID_IDirectPlay8Peer        = { 0x5102DACF, 0x241B, 0x11D3, { 0xAE, 0xA7, 0x00, 0x60, 0x97, 0xB0, 0x14, 0x11 } };
    inline constexpr GUID CLSID_DirectPlay8Address    = { 0x934A9523, 0xA3CA, 0x4BC5, { 0xAD, 0xA0, 0xD6, 0xD9, 0x5D, 0x97, 0x94, 0x21 } };
    inline constexpr GUID IID_IDirectPlay8Address     = { 0x83783300, 0x4063, 0x4C8A, { 0x9D, 0xB3, 0x82, 0x83, 0x0A, 0x7F, 0xEB, 0x31 } };

    // CheckAudioSetup's success code for a device that records and plays at the same time.
    constexpr HRESULT DV_FULLDUPLEX          = 0x00150005;

    // From dvoice.h: MAKE_HRESULT(1, 0x15, code).
    constexpr HRESULT DVERR_NOTINITIALIZED   = static_cast<HRESULT>(0x80150169);
    constexpr HRESULT DVERR_SOUNDINITFAILURE = static_cast<HRESULT>(0x80150174);
    constexpr HRESULT DVERR_INVALIDDEVICE    = static_cast<HRESULT>(0x8015017C);

    constexpr DWORD DVMSGID_CONNECTRESULT = 0x08;
    constexpr DWORD DVMSGID_INPUTLEVEL    = 0x0A;

    using DVID = DWORD;

    // The game's handler is 10C37540, __stdcall, RET 0xC.
    using DVMESSAGEHANDLER = HRESULT(CALLBACK*)(void* context, DWORD messageId, void* message);

    // Each size is the dwSize the exe writes into the struct, or its own copy size for the message.
    struct DVSOUNDDEVICECONFIG
    {
        DWORD dwSize;
        DWORD dwFlags;
        GUID  guidPlaybackDevice;
        void* lpdsPlaybackDevice;
        GUID  guidCaptureDevice;
        void* lpdsCaptureDevice;
        HWND  hwndAppWindow;
        void* lpdsMainBuffer;
        DWORD dwMainBufferFlags;
        DWORD dwMainBufferPriority;
    };
    static_assert(sizeof(DVSOUNDDEVICECONFIG) == 0x40);

    struct DVCLIENTCONFIG
    {
        DWORD dwSize;
        DWORD dwFlags;
        LONG  lRecordVolume;
        LONG  lPlaybackVolume;
        DWORD dwThreshold;
        DWORD dwBufferQuality;
        DWORD dwBufferAggressiveness;
        DWORD dwNotifyPeriod;
    };
    static_assert(sizeof(DVCLIENTCONFIG) == 0x20);

    struct DVSESSIONDESC
    {
        DWORD dwSize;
        DWORD dwFlags;
        DWORD dwSessionType;
        GUID  guidCT;
        DWORD dwBufferQuality;
        DWORD dwBufferAggressiveness;
    };
    static_assert(sizeof(DVSESSIONDESC) == 0x24);

    struct DVMSG_CONNECTRESULT
    {
        DWORD   dwSize;
        HRESULT hrResult;
    };
    static_assert(sizeof(DVMSG_CONNECTRESULT) == 0x08);

    struct DVMSG_INPUTLEVEL
    {
        DWORD dwSize;
        DWORD dwPeakLevel;
        LONG  lRecordVolume;
        void* pvLocalPlayerContext;
    };
    static_assert(sizeof(DVMSG_INPUTLEVEL) == 0x10);

    // DirectPlay8. The exe calls Peer Initialize +0x0C, Connect +0x18, Host +0x24, Close +0x60 and
    // EnumHosts +0x64, and Address SetSP +0x34 and AddComponent +0x48; voice goes out through SendTo.
    using DPNID = DWORD;
    using DPNHANDLE = DWORD;

    // Initialize's handler, the same one DirectPlay Voice is given: 10C37540.
    using DPNMESSAGEHANDLER = HRESULT(CALLBACK*)(void* context, DWORD messageId, void* message);

    constexpr DPNID DPNID_ALL_PLAYERS_GROUP = 0;

    constexpr DWORD DPN_MSGID_CONNECT_COMPLETE = 0xFFFF0005;

    // From dplay8.h: MAKE_HRESULT(0, 0x15, 0x800E) and MAKE_HRESULT(1, 0x15, 0x8000 + code).
    constexpr HRESULT DPNSUCCESS_PENDING          = static_cast<HRESULT>(0x0015800E);
    constexpr HRESULT DPNERR_ALREADYCONNECTED     = static_cast<HRESULT>(0x80158060);
    constexpr HRESULT DPNERR_ALREADYINITIALIZED   = static_cast<HRESULT>(0x80158080);
    constexpr HRESULT DPNERR_BUFFERTOOSMALL       = static_cast<HRESULT>(0x80158100);
    constexpr HRESULT DPNERR_DOESNOTEXIST         = static_cast<HRESULT>(0x80158180);
    constexpr HRESULT DPNERR_INVALIDHOSTADDRESS   = static_cast<HRESULT>(0x80158370);
    constexpr HRESULT DPNERR_NOCONNECTION         = static_cast<HRESULT>(0x80158480);
    constexpr HRESULT DPNERR_NOTHOST              = static_cast<HRESULT>(0x80158530);
    constexpr HRESULT DPNERR_TIMEDOUT             = static_cast<HRESULT>(0x80158630);
    constexpr HRESULT DPNERR_UNINITIALIZED        = static_cast<HRESULT>(0x80158640);

    // From dpaddr.h.
    constexpr DWORD DPNA_DATATYPE_STRING      = 1;   // UTF-16, size in bytes with the terminator
    constexpr DWORD DPNA_DATATYPE_STRING_ANSI = 5;

    struct DPN_BUFFER_DESC
    {
        DWORD dwBufferSize;
        BYTE* pBufferData;
    };
    static_assert(sizeof(DPN_BUFFER_DESC) == 0x08);

    // The exe clears and fills 0x48 bytes for Host and Connect.
    struct DPN_APPLICATION_DESC
    {
        DWORD  dwSize;
        DWORD  dwFlags;
        GUID   guidInstance;
        GUID   guidApplication;
        DWORD  dwMaxPlayers;
        DWORD  dwCurrentPlayers;
        WCHAR* pwszSessionName;
        WCHAR* pwszPassword;
        void*  pvReservedData;
        DWORD  dwReservedDataSize;
        void*  pvApplicationReservedData;
        DWORD  dwApplicationReservedDataSize;
    };
    static_assert(sizeof(DPN_APPLICATION_DESC) == 0x48);

    struct DPNMSG_CONNECT_COMPLETE
    {
        DWORD     dwSize;
        DPNHANDLE hAsyncOp;
        void*     pvUserContext;
        HRESULT   hResultCode;
        void*     pvApplicationReplyData;
        DWORD     dwApplicationReplyDataSize;
        DPNID     dpnidLocal;
    };
    static_assert(sizeof(DPNMSG_CONNECT_COMPLETE) == 0x1C);

    // The whole interfaces, in dpaddr.h's and dplay8.h's order, because this patch serves them: every
    // slot is __stdcall and cleans its own arguments, so each one must exist with its real parameter
    // count even when it is never meant to be called. The trailing numbers are the vtable offsets.
    struct IDirectPlay8Address : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE BuildFromURLW(WCHAR* url) = 0;                                              // 0C
        virtual HRESULT STDMETHODCALLTYPE BuildFromURLA(CHAR* url) = 0;                                               // 10
        virtual HRESULT STDMETHODCALLTYPE Duplicate(IDirectPlay8Address** copy) = 0;                                  // 14
        virtual HRESULT STDMETHODCALLTYPE SetEqual(IDirectPlay8Address* other) = 0;                                   // 18
        virtual HRESULT STDMETHODCALLTYPE IsEqual(IDirectPlay8Address* other) = 0;                                    // 1C
        virtual HRESULT STDMETHODCALLTYPE Clear() = 0;                                                                // 20
        virtual HRESULT STDMETHODCALLTYPE GetURLW(WCHAR* url, DWORD* chars) = 0;                                      // 24
        virtual HRESULT STDMETHODCALLTYPE GetURLA(CHAR* url, DWORD* chars) = 0;                                       // 28
        virtual HRESULT STDMETHODCALLTYPE GetSP(GUID* sp) = 0;                                                        // 2C
        virtual HRESULT STDMETHODCALLTYPE GetUserData(void* data, DWORD* size) = 0;                                   // 30
        virtual HRESULT STDMETHODCALLTYPE SetSP(const GUID* sp) = 0;                                                  // 34
        virtual HRESULT STDMETHODCALLTYPE SetUserData(const void* data, DWORD size) = 0;                              // 38
        virtual HRESULT STDMETHODCALLTYPE GetNumComponents(DWORD* count) = 0;                                         // 3C
        virtual HRESULT STDMETHODCALLTYPE GetComponentByName(const WCHAR* name, void* data, DWORD* size, DWORD* type) = 0;   // 40
        virtual HRESULT STDMETHODCALLTYPE GetComponentByIndex(DWORD index, WCHAR* name, DWORD* nameChars, void* data, DWORD* size, DWORD* type) = 0;   // 44
        virtual HRESULT STDMETHODCALLTYPE AddComponent(const WCHAR* name, const void* data, DWORD size, DWORD type) = 0;     // 48
        virtual HRESULT STDMETHODCALLTYPE GetDevice(GUID* device) = 0;                                                // 4C
        virtual HRESULT STDMETHODCALLTYPE SetDevice(const GUID* device) = 0;                                          // 50
        virtual HRESULT STDMETHODCALLTYPE BuildFromDirectPlay4Address(void* address, DWORD size) = 0;                 // 54
    };

    struct IDirectPlay8Peer : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE Initialize(void* context, void* handler, DWORD flags) = 0;                  // 0C
        virtual HRESULT STDMETHODCALLTYPE EnumServiceProviders(const GUID* sp, const GUID* application, void* info, DWORD* size, DWORD* count, DWORD flags) = 0;   // 10
        virtual HRESULT STDMETHODCALLTYPE CancelAsyncOperation(DPNHANDLE handle, DWORD flags) = 0;                    // 14
        virtual HRESULT STDMETHODCALLTYPE Connect(const DPN_APPLICATION_DESC* desc, IDirectPlay8Address* host, IDirectPlay8Address* device,
            const void* security, const void* credentials, const void* connectData, DWORD connectDataSize,
            void* playerContext, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;                             // 18
        virtual HRESULT STDMETHODCALLTYPE SendTo(DPNID to, const DPN_BUFFER_DESC* buffers, DWORD bufferCount, DWORD timeoutMs, void* context, DPNHANDLE* handle, DWORD flags) = 0;   // 1C
        virtual HRESULT STDMETHODCALLTYPE GetSendQueueInfo(DPNID player, DWORD* messages, DWORD* bytes, DWORD flags) = 0;     // 20
        virtual HRESULT STDMETHODCALLTYPE Host(const DPN_APPLICATION_DESC* desc, IDirectPlay8Address** devices, DWORD deviceCount,
            const void* security, const void* credentials, void* playerContext, DWORD flags) = 0;                     // 24
        virtual HRESULT STDMETHODCALLTYPE GetApplicationDesc(DPN_APPLICATION_DESC* desc, DWORD* size, DWORD flags) = 0;       // 28
        virtual HRESULT STDMETHODCALLTYPE SetApplicationDesc(const DPN_APPLICATION_DESC* desc, DWORD flags) = 0;      // 2C
        virtual HRESULT STDMETHODCALLTYPE CreateGroup(const void* info, void* groupContext, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;   // 30
        virtual HRESULT STDMETHODCALLTYPE DestroyGroup(DPNID group, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;  // 34
        virtual HRESULT STDMETHODCALLTYPE AddPlayerToGroup(DPNID group, DPNID player, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;        // 38
        virtual HRESULT STDMETHODCALLTYPE RemovePlayerFromGroup(DPNID group, DPNID player, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;   // 3C
        virtual HRESULT STDMETHODCALLTYPE SetGroupInfo(DPNID group, void* info, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;              // 40
        virtual HRESULT STDMETHODCALLTYPE GetGroupInfo(DPNID group, void* info, DWORD* size, DWORD flags) = 0;        // 44
        virtual HRESULT STDMETHODCALLTYPE EnumPlayersAndGroups(DPNID* ids, DWORD* count, DWORD flags) = 0;            // 48
        virtual HRESULT STDMETHODCALLTYPE EnumGroupMembers(DPNID group, DPNID* ids, DWORD* count, DWORD flags) = 0;   // 4C
        virtual HRESULT STDMETHODCALLTYPE SetPeerInfo(const void* info, void* asyncContext, DPNHANDLE* handle, DWORD flags) = 0;   // 50
        virtual HRESULT STDMETHODCALLTYPE GetPeerInfo(DPNID player, void* info, DWORD* size, DWORD flags) = 0;        // 54
        virtual HRESULT STDMETHODCALLTYPE GetPeerAddress(DPNID player, IDirectPlay8Address** address, DWORD flags) = 0;       // 58
        virtual HRESULT STDMETHODCALLTYPE GetLocalHostAddresses(IDirectPlay8Address** addresses, DWORD* count, DWORD flags) = 0;   // 5C
        virtual HRESULT STDMETHODCALLTYPE Close(DWORD flags) = 0;                                                     // 60
        virtual HRESULT STDMETHODCALLTYPE EnumHosts(DPN_APPLICATION_DESC* desc, IDirectPlay8Address* host, IDirectPlay8Address* device,
            void* enumData, DWORD enumDataSize, DWORD enumCount, DWORD retryMs, DWORD timeoutMs,
            void* context, DPNHANDLE* handle, DWORD flags) = 0;                                                       // 64
        virtual HRESULT STDMETHODCALLTYPE DestroyPeer(DPNID player, const void* data, DWORD size, DWORD flags) = 0;   // 68
        virtual HRESULT STDMETHODCALLTYPE ReturnBuffer(DPNHANDLE buffer, DWORD flags) = 0;                            // 6C
        virtual HRESULT STDMETHODCALLTYPE GetPlayerContext(DPNID player, void** context, DWORD flags) = 0;            // 70
        virtual HRESULT STDMETHODCALLTYPE GetGroupContext(DPNID group, void** context, DWORD flags) = 0;              // 74
        virtual HRESULT STDMETHODCALLTYPE GetCaps(void* caps, DWORD flags) = 0;                                       // 78
        virtual HRESULT STDMETHODCALLTYPE SetCaps(const void* caps, DWORD flags) = 0;                                 // 7C
        virtual HRESULT STDMETHODCALLTYPE SetSPCaps(const GUID* sp, const void* caps, DWORD flags) = 0;               // 80
        virtual HRESULT STDMETHODCALLTYPE GetSPCaps(const GUID* sp, void* caps, DWORD flags) = 0;                     // 84
        virtual HRESULT STDMETHODCALLTYPE GetConnectionInfo(DPNID player, void* info, DWORD flags) = 0;               // 88
        virtual HRESULT STDMETHODCALLTYPE RegisterLobby(DPNHANDLE handle, void* lobbiedApplication, DWORD flags) = 0; // 8C
        virtual HRESULT STDMETHODCALLTYPE TerminateSession(void* data, DWORD size, DWORD flags) = 0;                  // 90
    };

    struct IDirectPlayVoiceTest : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE CheckAudioSetup(const GUID* playback, const GUID* capture, HWND owner, DWORD flags) = 0;
    };

    // The exe calls Initialize +0x0C, Connect +0x10, Disconnect +0x14 and SetTransmitTargets +0x2C.
    struct IDirectPlayVoiceClient : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE Initialize(IUnknown* transport, DVMESSAGEHANDLER handler, void* context, DWORD* messageMask, DWORD maskElements) = 0;
        virtual HRESULT STDMETHODCALLTYPE Connect(DVSOUNDDEVICECONFIG* sound, DVCLIENTCONFIG* client, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE Disconnect(DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetSessionDesc(DVSESSIONDESC* desc) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetClientConfig(DVCLIENTCONFIG* client) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetClientConfig(DVCLIENTCONFIG* client) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetCaps(void* caps) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetCompressionTypes(void* data, DWORD* dataSize, DWORD* count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetTransmitTargets(DVID* targets, DWORD count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetTransmitTargets(DVID* targets, DWORD* count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE Create3DSoundBuffer(DVID player, void* buffer, DWORD priority, DWORD flags, void** buffer3d) = 0;
        virtual HRESULT STDMETHODCALLTYPE Delete3DSoundBuffer(DVID player, void** buffer3d) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetNotifyMask(DWORD* messageMask, DWORD maskElements) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetSoundDeviceConfig(DVSOUNDDEVICECONFIG* sound, DWORD* size) = 0;
    };

    // The exe calls Initialize +0x0C, StartSession +0x10 and StopSession +0x14.
    struct IDirectPlayVoiceServer : IUnknown
    {
        virtual HRESULT STDMETHODCALLTYPE Initialize(IUnknown* transport, DVMESSAGEHANDLER handler, void* context, DWORD* messageMask, DWORD maskElements) = 0;
        virtual HRESULT STDMETHODCALLTYPE StartSession(DVSESSIONDESC* desc, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE StopSession(DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetSessionDesc(DVSESSIONDESC* desc) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetSessionDesc(DVSESSIONDESC* desc) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetCaps(void* caps) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetCompressionTypes(void* data, DWORD* dataSize, DWORD* count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetTransmitTargets(DVID source, DVID* targets, DWORD count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE GetTransmitTargets(DVID source, DVID* targets, DWORD* count, DWORD flags) = 0;
        virtual HRESULT STDMETHODCALLTYPE SetNotifyMask(DWORD* messageMask, DWORD maskElements) = 0;
    };
}

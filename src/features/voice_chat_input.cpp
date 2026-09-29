#include "stdafx.h"
#include "config.hpp"
#include "scct_globals.hpp"
#include "voice_chat.hpp"

#include <atomic>
#include <cwctype>

static Config::Value bPushToTalk("VoiceChat", "PushToTalk", false);

namespace
{
    constexpr ptrdiff_t Voice_Engine      = 0x18;
    constexpr ptrdiff_t Engine_Client     = 0x44;
    constexpr ptrdiff_t Client_Viewports  = 0x2C;
    constexpr ptrdiff_t Viewport_Input    = 0x5C;

    constexpr ptrdiff_t Input_Aliases     = 0x2C;
    constexpr int       AliasCount        = 40;
    constexpr ptrdiff_t AliasSize         = 0x10;
    constexpr ptrdiff_t Input_Bindings    = 0x2AC;
    constexpr int       KeyCount          = 255;
    constexpr ptrdiff_t Input_KeyDownTable = 0xF7C;

    struct FStringLayout
    {
        const wchar_t* data;
        int32_t        count;   // including the terminator
        int32_t        max;
    };
    static_assert(sizeof(FStringLayout) == 12);

    SafetyHookInline g_voiceTick;

    // Written on the game thread, read by the voice worker.
    std::atomic<bool> s_resolve{ true };
    std::atomic<bool> s_active{ false };
    std::atomic<bool> s_held{ false };

    // Game thread only.
    const uint8_t*    s_input = nullptr;
    std::vector<int>  s_keys;

    template <typename T>
    const T* At(const void* base, ptrdiff_t offset)
    {
        auto p = reinterpret_cast<const T*>(static_cast<const uint8_t*>(base) + offset);
        return scct::IsReadable(p, sizeof(T)) ? p : nullptr;
    }

    const uint8_t* FindInput(const void* voiceManager)
    {
        auto engine = At<const void*>(voiceManager, Voice_Engine);
        auto client = engine && *engine ? At<const void*>(*engine, Engine_Client) : nullptr;
        auto viewports = client && *client ? At<const void* const*>(*client, Client_Viewports) : nullptr;
        auto count = client && *client ? At<int32_t>(*client, Client_Viewports + 4) : nullptr;
        if (!viewports || !*viewports || !count || *count <= 0 || !scct::IsReadable(*viewports, sizeof(void*)))
            return nullptr;

        auto input = At<const uint8_t*>((*viewports)[0], Viewport_Input);
        return input && *input && scct::IsReadable(*input, Input_KeyDownTable + KeyCount) ? *input : nullptr;
    }

    std::wstring ReadString(const void* at)
    {
        auto string = static_cast<const FStringLayout*>(at);
        if (!string->data || string->count <= 1 || !scct::IsReadable(string->data, string->count * sizeof(wchar_t)))
            return {};
        return std::wstring(string->data, string->count - 1);
    }

    std::wstring Lower(std::wstring text)
    {
        for (wchar_t& c : text)
            c = static_cast<wchar_t>(std::towlower(c));
        return text;
    }

    std::vector<std::wstring> Commands(const std::wstring& line)
    {
        std::vector<std::wstring> commands;
        size_t start = 0;
        while (start <= line.size())
        {
            const size_t bar = std::min(line.find(L'|', start), line.size());
            const size_t first = line.find_first_not_of(L" \t", start);
            if (first != std::wstring::npos && first < bar)
            {
                const size_t end = std::min(line.find_first_of(L" \t", first), bar);
                commands.push_back(Lower(line.substr(first, end - first)));
            }
            start = bar + 1;
        }
        return commands;
    }

    std::string Narrow(const std::wstring& text)
    {
        std::string out;
        for (wchar_t c : text)
            out += (c >= 32 && c < 127) ? static_cast<char>(c) : '?';
        return out;
    }

    void ResolveKeys(const uint8_t* input)
    {
        std::map<std::wstring, std::wstring> aliases;
        for (int i = 0; i < AliasCount; ++i)
        {
            const uint8_t* alias = input + Input_Aliases + i * AliasSize;
            const char* name = scct::NameAnsi(*reinterpret_cast<const int32_t*>(alias));
            if (!name || !*name)
                continue;
            aliases[Lower(std::wstring(name, name + strlen(name)))] = ReadString(alias + 4);
        }

        s_keys.clear();
        for (int key = 0; key < KeyCount; ++key)
        {
            const std::wstring binding = ReadString(input + Input_Bindings + key * sizeof(FStringLayout));
            if (binding.empty())
                continue;

            bool whistle = false;
            bool other = false;
            for (const std::wstring& command : Commands(binding))
            {
                auto alias = aliases.find(command);
                for (const std::wstring& resolved : alias != aliases.end() ? Commands(alias->second) : std::vector{ command })
                    (resolved == L"whistle" ? whistle : other) = true;
            }

            if (!whistle)
                continue;

            if (other)
            {
                spdlog::info("VoiceChat: key {:02X} is bound to \"{}\", which does more than Whistle, so it is not push to talk",
                    key, Narrow(binding));
                continue;
            }

            s_keys.push_back(key);
            spdlog::info("VoiceChat: push to talk on key {:02X}{}, bound to \"{}\"", key,
                (key >= '0' && key <= 'Z') ? std::format(" ({})", static_cast<char>(key)) : "", Narrow(binding));
        }

        if (s_keys.empty())
            spdlog::warn("VoiceChat: PushToTalk is on but no key is bound to Whistle alone, so voice activation is used instead");
    }

    void __fastcall VoiceTick_Hook(void* self, void* edx)
    {
        const uint8_t* input = FindInput(self);
        if (input && (input != s_input || s_resolve.exchange(false)))
        {
            s_input = input;
            if (bPushToTalk)
                ResolveKeys(input);
            else
                s_keys.clear();
            s_active = !s_keys.empty();
        }

        bool held = false;
        if (input)
            for (int key : s_keys)
                held |= (input[Input_KeyDownTable + key] & 1) != 0;
        s_held = held;

        g_voiceTick.thiscall<void>(self);
    }
}

bool VoiceChat_InstallPushToTalk()
{
    auto pattern = hook::pattern("51 8B 41 0C 85 C0 76 04 48 89 41 0C"); // 10AE73A0
    if (pattern.size() != 1)
    {
        spdlog::error("VoiceChat: pattern not found, push to talk not installed");
        return false;
    }

    auto voiceTick = reinterpret_cast<uintptr_t>(pattern.get_first(0));
    g_voiceTick = safetyhook::create_inline(reinterpret_cast<void*>(voiceTick), reinterpret_cast<void*>(VoiceTick_Hook));
    spdlog::info("VoiceChat: push to talk hook at {:08X} {}", voiceTick, g_voiceTick ? "installed" : "FAILED");
    return static_cast<bool>(g_voiceTick);
}

bool VoiceChat_PushToTalkEnabled()
{
    return bPushToTalk;
}

void VoiceChat_SetPushToTalk(bool on)
{
    if (on == static_cast<bool>(bPushToTalk))
        return;

    bPushToTalk.value = on ? 1.0f : 0.0f;
    Config::Write(bPushToTalk);
    s_resolve = true;   // the next voice tick finds the keys, or drops them
    spdlog::info("VoiceChat: push to talk {}", on ? "on" : "off");
}

void VoiceChat_ResolvePushToTalk()
{
    s_resolve = true;
}

bool VoiceChat_PushToTalkActive()
{
    return s_active;
}

bool VoiceChat_PushToTalkHeld()
{
    return s_held;
}

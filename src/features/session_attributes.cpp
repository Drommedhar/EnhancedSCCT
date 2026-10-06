#include "stdafx.h"
#include "feature.hpp"
#include "session_attributes.hpp"

// The host's co-op settings travel as attributes of the session description: one wide string of key=value| pairs
// that the client parses back into a map and reads by name. Ours are set after the game's own and read after them;
// a client that does not know a key ignores it. The client reads the whole string into 1024 wide characters, and the
// game's own keys take about 400 of them.

constexpr bool bSessionAttributes = true;
constexpr bool bLogReceived = true;   // logs each session string the client parses, password masked

namespace
{
    using GetDesc_t      = void*(__cdecl*)();
    using SetAttribute_t = bool(__thiscall*)(void* desc, const wchar_t* key, const wchar_t* value);
    using GetAttribute_t = bool(__thiscall*)(void* desc, const wchar_t* key, wchar_t* value, size_t size);

    constexpr size_t MaxValue = 128;

    struct Attribute
    {
        const wchar_t*          key;
        SessionAttributeProvide provide;
        SessionAttributeReceive receive;
    };

    std::vector<Attribute>& Attributes()
    {
        static std::vector<Attribute> attributes;
        return attributes;
    }

    GetDesc_t      g_getDesc = nullptr;        // cdecl() -> the current session description
    SetAttribute_t g_setAttribute = nullptr;   // thiscall(desc, key, value), RET 8
    GetAttribute_t g_getAttribute = nullptr;   // thiscall(desc, key, out, size), RET 0C

    SafetyHookInline g_publish{};
    SafetyHookInline g_receive{};
    SafetyHookInline g_parse{};

    std::string Utf8(std::wstring_view text)
    {
        const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string out(length, '\0');
        WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length, nullptr, nullptr);
        return out;
    }

    // cdecl(game info) -> nonzero once the game's own attributes are set; the caller then commits the description
    int __cdecl Publish_Hook(void* info)
    {
        const int result = g_publish.ccall<int>(info);
        auto desc = result ? g_getDesc() : nullptr;
        if (!desc)
            return result;

        for (const auto& attribute : Attributes())
        {
            const auto value = attribute.provide();
            if (!g_setAttribute(desc, attribute.key, value.c_str()))
                spdlog::error("SessionAttributes: {}={} refused", Utf8(attribute.key), Utf8(value));
        }
        return result;
    }

    // cdecl(desc, game info): the session's attributes into the game info, on joining and on each re-read
    int __cdecl Receive_Hook(void* desc, void* info)
    {
        const int result = g_receive.ccall<int>(desc, info);
        if (!desc)
            return result;

        for (const auto& attribute : Attributes())
        {
            wchar_t value[MaxValue]{};
            attribute.receive(g_getAttribute(desc, attribute.key, value, std::size(value)) ? value : nullptr);
        }
        return result;
    }

    uint32_t __fastcall Parse_Hook(void* desc, void*, const wchar_t* text)
    {
        if (text)
        {
            std::wstring shown = text;
            constexpr std::wstring_view Password = L"SessionPassword=";
            if (auto at = shown.find(Password); at != std::wstring::npos)
            {
                const auto from = at + Password.size();
                const auto to   = shown.find(L'|', from);
                if (to != std::wstring::npos && to > from)
                    shown.replace(from, to - from, L"***");
            }
            spdlog::info("SessionAttributes: received {} chars: {}", wcslen(text), Utf8(shown));
        }
        return g_parse.thiscall<uint32_t>(desc, text);
    }
}

void SessionAttributes_Register(const wchar_t* key, SessionAttributeProvide provide, SessionAttributeReceive receive)
{
    Attributes().push_back({ key, provide, receive });
}

FEATURE(PreInit, SessionAttributes)
{
    if (!bSessionAttributes)
        return;

    auto publish      = hook::pattern("83 EC 2C E8 ? ? ? ? 85 C0 75 04 83 C4 2C C3 56 8B 74 24 34 8B 86 50 04 00 00 50"); // 10960080
    auto receive      = hook::pattern("55 8B EC 83 E4 F8 81 EC 2C 01 00 00 A1 ? ? ? ? 53 56 8B 75 08 57 8B CE 89 84 24 34 01 00 00 E8"); // 1095D250
    auto setAttribute = hook::pattern("55 57 8B 7C 24 0C 85 FF 8B E9 75 07 5F 32 C0 5D C2 08 00 56 8B 74 24 14 85 F6 75 08"); // 10D8AE30
    auto getAttribute = hook::pattern("8B 44 24 04 85 C0 57 8B F9 75 06 32 C0 5F C2 0C 00 56 8B 74 24 10 85 F6 74 4E"); // 10D89EF0
    auto parse        = hook::pattern("81 EC 00 04 00 00 53 55 8B D9 8B 43 28 8B 48 04 56 8D 73 24 51 8B CE E8 ? ? ? ? 8B 46 04 89 40 04 8B 46 04 C7 46 08 00 00 00 00"); // 10D8B050
    if (publish.size() != 1 || receive.size() != 1 || setAttribute.size() != 1 || getAttribute.size() != 1 || parse.size() != 1)
    {
        spdlog::error("SessionAttributes: pattern not found, co-op settings are not shared");
        return;
    }

    g_getDesc      = reinterpret_cast<GetDesc_t>(injector::GetBranchDestination(publish.get_first(0x03)).as_int());
    g_setAttribute = reinterpret_cast<SetAttribute_t>(setAttribute.get_first(0));
    g_getAttribute = reinterpret_cast<GetAttribute_t>(getAttribute.get_first(0));

    g_publish = safetyhook::create_inline(publish.get_first(0), Publish_Hook);
    g_receive = safetyhook::create_inline(receive.get_first(0), Receive_Hook);
    if (bLogReceived)
        g_parse = safetyhook::create_inline(parse.get_first(0), Parse_Hook);
    if (!g_publish || !g_receive)
    {
        spdlog::error("SessionAttributes: hooks failed (publish {}, receive {}), co-op settings are not shared",
                      bool(g_publish), bool(g_receive));
        g_publish = {};
        g_receive = {};
        return;
    }

    spdlog::info("SessionAttributes: host settings travel with the co-op session{}", bLogReceived ? ", received strings logged" : "");
}

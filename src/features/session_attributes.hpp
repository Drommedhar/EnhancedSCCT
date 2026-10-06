#pragma once

#include <string>

// Co-op settings the host publishes with its session and a joining client reads back by name.
// provide: the host's value when it publishes the session (key and value under 128 characters, no '=' or '|').
// receive: the value read back, or nullptr when the session has no such key (a host without it).
using SessionAttributeProvide = std::wstring (*)();
using SessionAttributeReceive = void (*)(const wchar_t* value);

void SessionAttributes_Register(const wchar_t* key, SessionAttributeProvide provide, SessionAttributeReceive receive);

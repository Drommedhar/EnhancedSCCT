#pragma once
#include "scct_globals.hpp"

namespace EditorObjects
{
    using Object = uint8_t*;


    // UObject and UField layout of the game's engine (UE2)
    constexpr size_t ObjectOuter = 0x18, ObjectName = 0x20, ObjectClass = 0x24;
    constexpr size_t FieldSuper = 0x28, FieldNext = 0x2C, StructChildren = 0x48;
    constexpr size_t PropertyOffset = 0x44, BoolMask = 0x54;
    // ULevel's actor array and UEngine::Client, UClient's viewports and UViewport::Actor
    constexpr size_t LevelActors = 0x28, EngineClient = 0x44, ClientViewports = 0x2C, ViewportActor = 0x30;
    // UE2's orthographic and browser viewport modes (ERenderType)
    constexpr int RenderOrthXY = 13;
    constexpr uint32_t TickMs = 50, CameraMs = 100, LevelMs = 100;

    template <class T> T Field(const void* object, size_t offset)
    {
        T value{};
        if (!object) return value;
        auto at = static_cast<const uint8_t*>(object) + offset;
        if (scct::IsReadable(at, sizeof value))
            std::memcpy(&value, at, sizeof value);
        return value;
    }

    // A read from an object already checked readable over the offset
    template <class T> T Raw(const void* object, size_t offset)
    {
        T value{};
        std::memcpy(&value, static_cast<const uint8_t*>(object) + offset, sizeof value);
        return value;
    }

    template <class T> bool Store(void* object, size_t offset, const T& value)
    {
        auto at = static_cast<uint8_t*>(object) + offset;
        if (!object || !offset || !scct::IsReadable(at, sizeof value))
            return false;
        std::memcpy(at, &value, sizeof value);
        return true;
    }

    inline const char* NameOf(const void* object)
    {
        auto name = object ? scct::NameAnsi(Field<int32_t>(object, ObjectName)) : nullptr;
        return name ? name : "";
    }

    inline Object ClassOf(const void* object) { return Field<Object>(object, ObjectClass); }

    Object CurrentLevel();
}

#pragma once
#include "vendor/enhanced_engine/protocol/ee_gameui_protocol.h"
#include <SDL3/SDL.h>
#include <array>

namespace GameUI
{
    // SDL is already initialized by the game's input layer. Only observe its open pad.
    class PadEdges
    {
        static constexpr std::array buttons{
            SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT,
            SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
            SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_WEST
        };
        std::array<bool, buttons.size()> down{};
        SDL_JoystickID device = 0;
    public:
        template<class Send> void sample(SDL_Gamepad* pad, Send send)
        {
            auto id = pad ? SDL_GetGamepadID(pad) : 0;
            if (id)
            {
                auto x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
                auto y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
                for (unsigned i = 0; i < buttons.size(); ++i)
                {
                    bool held = SDL_GetGamepadButton(pad, buttons[i]);
                    int threshold = down[i] ? 10000 : 18000;
                    switch (i + 1)
                    {
                    case EE_UI_INPUT_UP: held |= y < -threshold; break;
                    case EE_UI_INPUT_DOWN: held |= y > threshold; break;
                    case EE_UI_INPUT_LEFT: held |= x < -threshold; break;
                    case EE_UI_INPUT_RIGHT: held |= x > threshold; break;
                    }
                    // A button still held from skipping the intro must not confirm a loadout.
                    if (device == id && held && !down[i]) send(i + 1);
                    down[i] = held;
                }
            }
            device = id;
        }
    };
}

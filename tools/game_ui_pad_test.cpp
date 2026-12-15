#include "features/game_ui_pad.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    assert(SDL_Init(SDL_INIT_GAMEPAD));
    SDL_VirtualJoystickDesc desc{};
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    auto id = SDL_AttachVirtualJoystick(&desc);
    assert(id);
    auto pad = SDL_OpenGamepad(id);
    assert(pad);
    auto stick = SDL_GetGamepadJoystick(pad);
    GameUI::PadEdges edges;
    std::vector<unsigned> received;
    auto tick = [&]{
        SDL_UpdateGamepads();
        edges.sample(pad, [&](unsigned button){ received.push_back(button); });
    };
    auto button = [&](SDL_GamepadButton key, bool held){
        assert(SDL_SetJoystickVirtualButton(stick, key, held));
        tick();
        tick();
    };
    button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    assert(received.empty());
    for (auto key : {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
                     SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST})
    {
        button(key, true);
        button(key, false);
    }
    for (int value : {-22000, -16000, -21000, 0, -23500})
    {
        assert(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, Sint16(value)));
        tick();
    }
    const std::vector<unsigned> expected{EE_UI_INPUT_RIGHT, EE_UI_INPUT_NEXT, EE_UI_INPUT_ALTERNATE,
        EE_UI_INPUT_ACCEPT, EE_UI_INPUT_BACK, EE_UI_INPUT_LEFT, EE_UI_INPUT_LEFT};
    assert(received == expected);
    SDL_CloseGamepad(pad);
    assert(SDL_DetachVirtualJoystick(id));
    SDL_Quit();
    std::puts("SDL3 virtual pad navigation passed");
}

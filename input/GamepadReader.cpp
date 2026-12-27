// SPDX-License-Identifier: AGPL-3.0-or-later
#include "GamepadReader.h"

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

namespace zockwerk {

GamepadReader::GamepadReader()
{
    SDL_SetMainReady();
    // Das Fenster gehört JUCE oder der DAW. Ohne diesen Hinweis liefert SDL deshalb nichts.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    // Windows: SDL erkennt Geräte in einem eigenen Thread und braucht keine Nachrichtenschleife von uns.
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    ready_ = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    // Wir fragen Zustände ab, eine Ereigniswarteschlange würde nur volllaufen.
    SDL_SetGamepadEventsEnabled(false);
    SDL_SetJoystickEventsEnabled(false);
}

GamepadReader::~GamepadReader()
{
    if (pad_ != nullptr)
        SDL_CloseGamepad(pad_);
    if (ready_)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void GamepadReader::openFirst()
{
    int count = 0;
    auto* ids = SDL_GetGamepads(&count);
    for (int i = 0; i < count && pad_ == nullptr; ++i)
        pad_ = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
    if (pad_ != nullptr)
    {
        const auto* name = SDL_GetGamepadName(pad_);
        name_ = name != nullptr ? name : "Gamepad";
    }
}

void GamepadReader::poll(ControlState& state)
{
    if (! ready_)
        return;

    SDL_UpdateGamepads();
    if (pad_ != nullptr && ! SDL_GamepadConnected(pad_))
    {
        SDL_CloseGamepad(pad_);
        pad_ = nullptr;
        name_.clear();
    }
    if (pad_ == nullptr && --untilSearch_ <= 0)
    {
        untilSearch_ = 60; // bei 240 Abfragen pro Sekunde alle 0,25 s
        openFirst();
    }

    const auto put = [&](Control c, float value) { state[static_cast<size_t>(c)] = value; };
    const auto axis = [&](SDL_GamepadAxis a) {
        return pad_ != nullptr ? applyDeadZone(static_cast<float>(SDL_GetGamepadAxis(pad_, a)) / 32767.0f) : 0.0f;
    };
    const auto button = [&](SDL_GamepadButton b) { return pad_ != nullptr && SDL_GetGamepadButton(pad_, b) ? 1.0f : 0.0f; };

    // SDL zählt y nach unten, wir nach oben.
    put(Control::leftx, axis(SDL_GAMEPAD_AXIS_LEFTX));
    put(Control::lefty, -axis(SDL_GAMEPAD_AXIS_LEFTY));
    put(Control::rightx, axis(SDL_GAMEPAD_AXIS_RIGHTX));
    put(Control::righty, -axis(SDL_GAMEPAD_AXIS_RIGHTY));
    put(Control::lefttrigger, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    put(Control::righttrigger, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    put(Control::dpadx, button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) - button(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
    put(Control::dpady, button(SDL_GAMEPAD_BUTTON_DPAD_UP) - button(SDL_GAMEPAD_BUTTON_DPAD_DOWN));
    put(Control::south, button(SDL_GAMEPAD_BUTTON_SOUTH));
    put(Control::east, button(SDL_GAMEPAD_BUTTON_EAST));
    put(Control::west, button(SDL_GAMEPAD_BUTTON_WEST));
    put(Control::north, button(SDL_GAMEPAD_BUTTON_NORTH));
    put(Control::leftshoulder, button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
    put(Control::rightshoulder, button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
}

} // namespace zockwerk

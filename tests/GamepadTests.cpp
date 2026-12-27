// SPDX-License-Identifier: AGPL-3.0-or-later
#include <GamepadReader.h>
#include <SDL3/SDL.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace zockwerk;

TEST_CASE("Gamepad: anstecken, abfragen und abziehen (virtuelles Geraet)")
{
    GamepadReader reader;
    ControlState state {};
    const auto at = [&](Control c) { return state[static_cast<size_t>(c)]; };
    state[static_cast<size_t>(Control::space)] = 1;

    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.name = "Testpad";
    const auto id = SDL_AttachVirtualJoystick(&d);
    INFO(SDL_GetError());
    REQUIRE(id != 0);

    for (int i = 0; i < 240 && reader.name() != "Testpad"; ++i) reader.poll(state);
    if (reader.name() != "Testpad") { SDL_DetachVirtualJoystick(id); SKIP("Ein echtes Gamepad ist angeschlossen"); }

    auto* stick = SDL_OpenJoystick(id);
    SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 32767);
    SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTY, -32767); // nach oben gedrückt
    SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, true);
    reader.poll(state);
    reader.poll(state);
    REQUIRE(at(Control::leftx) == Catch::Approx(1));
    REQUIRE(at(Control::lefty) == Catch::Approx(1));
    REQUIRE(at(Control::south) == 1.0f);
    REQUIRE(at(Control::space) == 1.0f); // Tastatur bleibt unberührt

    SDL_CloseJoystick(stick);
    SDL_DetachVirtualJoystick(id);
    for (int i = 0; i < 5; ++i) reader.poll(state);
    REQUIRE(reader.name().empty());
    REQUIRE(at(Control::leftx) == 0.0f);
    REQUIRE(at(Control::south) == 0.0f);
}

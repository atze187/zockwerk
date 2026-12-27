// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <zockwerk/Input.h>

struct SDL_Gamepad;

namespace zockwerk {

// Liest das erste angeschlossene Gamepad. Alle Aufrufe müssen aus demselben Thread kommen.
class GamepadReader
{
public:
    GamepadReader();
    ~GamepadReader();
    GamepadReader(const GamepadReader&) = delete;
    GamepadReader& operator=(const GamepadReader&) = delete;

    // Schreibt die Gamepad-Werte in `state`. Ohne Gamepad werden sie auf 0 gesetzt,
    // Tastaturwerte bleiben unverändert. An- und Abstecken wird erkannt.
    void poll(ControlState& state);

    // Leer, wenn kein Gamepad angeschlossen ist.
    const std::string& name() const noexcept { return name_; }

private:
    void openFirst();

    SDL_Gamepad* pad_ = nullptr;
    std::string name_;
    bool ready_ = false;
    int untilSearch_ = 0;
};

} // namespace zockwerk

// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "SignalWriter.h"
#include "Types.h"

#include <vector>

namespace zockwerk {

// Werte der Aktionen einer Szene, in der Reihenfolge von IScene::actions().
// Achsen liefern -1 bis 1, Tasten 0 oder 1.
struct InputFrame
{
    std::span<const float> values;
    float operator[](size_t action) const noexcept { return action < values.size() ? values[action] : 0.0f; }
};

struct Colour { uint8_t r = 255, g = 255, b = 255; };

// Einfache Formen in Szenen-Koordinaten: x und y von 0 bis 1, y = 0 ist unten.
// Die Ansicht hat das Seitenverhältnis 16:9.
struct Shape
{
    enum class Kind { Rect, Circle } kind = Kind::Rect;
    float x = 0, y = 0, width = 0, height = 0; // Mittelpunkt und Größe
    Colour colour;
};

using DrawList = std::vector<Shape>;

// Eine Szene kennt nur Aktionen, ihren Spielzustand und ihre eigenen Signale.
// Gleicher Seed und gleiche Eingaben müssen denselben Verlauf ergeben.
class IScene
{
public:
    virtual ~IScene() = default;
    virtual const ModuleInfo& info() const = 0;
    virtual std::span<const ActionInfo> actions() const = 0;
    virtual std::span<const SignalInfo> signals() const = 0;
    virtual void reset(uint64_t seed, const Config& config) = 0;
    virtual void step(const InputFrame& input, double dt, SignalWriter& out) = 0;
    virtual void draw(DrawList& out) const = 0;
};

} // namespace zockwerk

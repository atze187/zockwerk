// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Types.h"

#include <array>
#include <optional>
#include <string_view>

namespace zockwerk {

// Alles, was sich belegen lässt. Achsen: -1 bis 1, oben und rechts sind positiv. Tasten: 0 oder 1.
enum class Control
{
    leftx, lefty, rightx, righty, lefttrigger, righttrigger, dpadx, dpady,
    south, east, west, north, leftshoulder, rightshoulder,
    arrowx, arrowy, wasdx, wasdy, space, // Tastatur
    count
};

constexpr size_t numControls = static_cast<size_t>(Control::count);
using ControlState = std::array<float, numControls>;

std::optional<Control> controlFromName(std::string_view name);

// Kleine Ausschläge um die Mitte ignorieren, danach stufenlos bis 1.
float applyDeadZone(float value, float deadZone = 0.15f) noexcept;

// Übersetzt Tasten und Achsen in die Aktionen einer Szene.
class InputMapper
{
public:
    // `bindings` kommt aus dem Preset. Fehlt eine Aktion dort, gilt ihre Standardbelegung.
    InputMapper(std::span<const ActionInfo> actions, const std::map<std::string, std::vector<std::string>>& bindings);

    // Bei mehreren Belegungen gewinnt der stärkste Ausschlag.
    std::span<const float> map(const ControlState& state) noexcept;

    const std::vector<std::string>& issues() const noexcept { return issues_; }

private:
    struct Action { ActionKind kind; std::vector<Control> controls; };
    std::vector<Action> actions_;
    std::vector<float> values_;
    std::vector<std::string> issues_;
};

} // namespace zockwerk

// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/Input.h"

#include <algorithm>
#include <cmath>

namespace zockwerk {

namespace {
constexpr std::array<std::string_view, numControls> names {
    "leftx", "lefty", "rightx", "righty", "lefttrigger", "righttrigger", "dpadx", "dpady",
    "south", "east", "west", "north", "leftshoulder", "rightshoulder",
    "arrowx", "arrowy", "wasdx", "wasdy", "space"
};
static_assert(! names.back().empty());
} // namespace

std::optional<Control> controlFromName(std::string_view name)
{
    const auto it = std::find(names.begin(), names.end(), name);
    if (it == names.end())
        return std::nullopt;
    return static_cast<Control>(it - names.begin());
}

float applyDeadZone(float value, float deadZone) noexcept
{
    const auto size = std::abs(value);
    if (! (size > deadZone))
        return 0.0f;
    return std::copysign(std::min((size - deadZone) / (1.0f - deadZone), 1.0f), value);
}

InputMapper::InputMapper(std::span<const ActionInfo> actions, const std::map<std::string, std::vector<std::string>>& bindings)
    : values_(actions.size(), 0.0f)
{
    for (const auto& info : actions)
    {
        const auto custom = bindings.find(info.id);
        Action action { info.kind, {} };
        for (const auto& name : custom != bindings.end() ? custom->second : info.defaultBindings)
        {
            if (const auto control = controlFromName(name))
                action.controls.push_back(*control);
            else
                issues_.push_back("Unbekannte Taste oder Achse: " + name);
        }
        actions_.push_back(std::move(action));
    }
    for (const auto& [id, controls] : bindings)
        if (std::none_of(actions.begin(), actions.end(), [&, &wanted = id](const auto& a) { return a.id == wanted; }))
            issues_.push_back("Unbekannte Aktion: " + id);
}

std::span<const float> InputMapper::map(const ControlState& state) noexcept
{
    for (size_t i = 0; i < actions_.size(); ++i)
    {
        auto strongest = 0.0f;
        for (const auto control : actions_[i].controls)
        {
            const auto value = state[static_cast<size_t>(control)];
            if (std::abs(value) > std::abs(strongest))
                strongest = value;
        }
        values_[i] = actions_[i].kind == ActionKind::Button ? (std::abs(strongest) >= 0.5f ? 1.0f : 0.0f) : strongest;
    }
    return values_;
}

} // namespace zockwerk

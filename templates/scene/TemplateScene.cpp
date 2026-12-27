// SPDX-License-Identifier: AGPL-3.0-or-later
// Vorlage für eine Szene: Ein Punkt bewegt sich nach links und rechts.
#include <zockwerk/Registry.h>

#include <algorithm>

namespace {

class TemplateScene final : public zockwerk::IScene
{
public:
    const zockwerk::ModuleInfo& info() const override
    {
        static const zockwerk::ModuleInfo i { "template-scene", "Vorlage", "Dein Name", "AGPL-3.0-or-later", 1 };
        return i;
    }

    std::span<const zockwerk::ActionInfo> actions() const override
    {
        static const std::vector<zockwerk::ActionInfo> a { { "move.x", zockwerk::ActionKind::Axis, { "leftx", "dpadx", "arrowx" } } };
        return a;
    }

    // Veröffentlichte IDs nie umbenennen, sonst verlieren Presets ihre Verbindungen.
    std::span<const zockwerk::SignalInfo> signals() const override
    {
        static const std::vector<zockwerk::SignalInfo> s {
            { "dot.x", zockwerk::SignalKind::Continuous, 0.0f, 1.0f },
            { "dot.isMoving", zockwerk::SignalKind::State, 0.0f, 1.0f },
            { "dot.onEdge", zockwerk::SignalKind::Event, 0.0f, 1.0f }
        };
        return s;
    }

    void reset(uint64_t, const zockwerk::Config& config) override
    {
        x_ = 0.5;
        speed_ = config.number("speed", 1.0);
    }

    // Läuft 240-mal pro Sekunde, unabhängig von Bildrate und Audio.
    void step(const zockwerk::InputFrame& input, double dt, zockwerk::SignalWriter& out) override
    {
        const auto before = x_;
        x_ = std::clamp(x_ + static_cast<double>(input[moveX]) * speed_ * dt, 0.0, 1.0);

        out.set(dotX, static_cast<float>(x_));
        out.set(isMoving, x_ != before ? 1.0f : 0.0f);
        if (x_ != before && (x_ == 0.0 || x_ == 1.0))
            out.emit(onEdge);
    }

    void draw(zockwerk::DrawList& out) const override
    {
        out.push_back({ zockwerk::Shape::Kind::Circle, static_cast<float>(x_), 0.5f, 0.05f, 0.05f, {} });
    }

private:
    // Gleiche Reihenfolge wie in actions() und signals().
    enum Action { moveX };
    enum Signal { dotX, isMoving, onEdge };

    double x_ = 0.5, speed_ = 1.0;
};

} // namespace

ZOCKWERK_SCENE(template_scene, TemplateScene)

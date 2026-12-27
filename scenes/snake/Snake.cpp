// SPDX-License-Identifier: AGPL-3.0-or-later
#include <zockwerk/Registry.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

struct Cell
{
    int x = 0, y = 0;
    bool operator==(const Cell&) const = default;
};

class Snake final : public zockwerk::IScene
{
public:
    Snake() { reset(1, {}); }

    const zockwerk::ModuleInfo& info() const override
    {
        static const zockwerk::ModuleInfo i { "snake", "8-Bit-Snake", "Zockwerk", "AGPL-3.0-or-later", 1 };
        return i;
    }

    std::span<const zockwerk::ActionInfo> actions() const override
    {
        static const std::vector<zockwerk::ActionInfo> a {
            { "steer.x", zockwerk::ActionKind::Axis, { "leftx", "dpadx", "arrowx" } },
            { "steer.y", zockwerk::ActionKind::Axis, { "lefty", "dpady", "arrowy" } },
            { "boost", zockwerk::ActionKind::Button, { "south", "space" } }
        };
        return a;
    }

    std::span<const zockwerk::SignalInfo> signals() const override
    {
        using enum zockwerk::SignalKind;
        static const std::vector<zockwerk::SignalInfo> s {
            { "snake.head.x", Continuous, 0.0f, columns - 1 },
            { "snake.head.y", Continuous, 0.0f, rows - 1 },
            { "snake.length", Continuous, startLength, maxLength },
            { "snake.isBoosting", State, 0.0f, 1.0f },
            { "snake.onStep", Event, 0.0f, 1.0f },
            { "snake.onTurn", Event, 0.0f, 1.0f },
            { "snake.onEat", Event, 0.0f, 1.0f },
            { "snake.onBite", Event, 0.0f, 1.0f }
        };
        return s;
    }

    void reset(uint64_t seed, const zockwerk::Config& config) override
    {
        random_ = seed;
        stepsPerSecond_ = std::clamp(config.number("stepsPerSecond", 8.0), 1.0, 40.0);
        length_ = startLength;
        for (int i = 0; i < startLength; ++i)
            body_[static_cast<size_t>(i)] = { columns / 2 - i, rows / 2 };
        direction_ = { 1, 0 };
        held_ = {};
        numTurns_ = 0;
        progress_ = 0.0;
        placeFood();
    }

    void step(const zockwerk::InputFrame& input, double dt, zockwerk::SignalWriter& out) override
    {
        readSteering(input[steerX], input[steerY]);

        const auto boosting = input[boost] >= 0.5f;
        progress_ += dt * stepsPerSecond_ * (boosting ? 2.0 : 1.0);
        if (progress_ >= 1.0)
        {
            progress_ -= 1.0;
            advance(out);
        }

        out.set(headX, static_cast<float>(body_[0].x));
        out.set(headY, static_cast<float>(body_[0].y));
        out.set(length, static_cast<float>(length_));
        out.set(isBoosting, boosting ? 1.0f : 0.0f);
    }

    void draw(zockwerk::DrawList& out) const override
    {
        addCell(out, food_, 0.7f, { 255, 107, 74 });
        for (int i = length_ - 1; i >= 0; --i)
            addCell(out, body_[static_cast<size_t>(i)], 0.9f,
                    i == 0 ? zockwerk::Colour { 214, 255, 122 } : zockwerk::Colour { 122, 190, 62 });
    }

private:
    static constexpr int columns = 32, rows = 18, startLength = 3, maxLength = 64;

    enum Action { steerX, steerY, boost };
    enum Signal { headX, headY, length, isBoosting, onStep, onTurn, onEat, onBite };

    // Merkt sich bis zu zwei Richtungswechsel, damit schnelle Kurven nicht verloren gehen.
    void readSteering(float x, float y)
    {
        Cell wanted;
        // Etwas Spielraum beim Loslassen verhindert Flattern an der Schwelle.
        const auto threshold = held_ == Cell {} ? 0.5f : 0.35f;
        if (std::max(std::abs(x), std::abs(y)) >= threshold)
            wanted = std::abs(x) > std::abs(y) ? Cell { x > 0 ? 1 : -1, 0 } : Cell { 0, y > 0 ? 1 : -1 };

        if (wanted == held_)
            return;
        held_ = wanted;
        if (wanted == Cell {} || numTurns_ == turns_.size())
            return;

        const auto last = numTurns_ > 0 ? turns_[numTurns_ - 1] : direction_;
        const auto sameAxis = (wanted.x != 0) == (last.x != 0); // geradeaus oder zurück
        if (! sameAxis)
            turns_[numTurns_++] = wanted;
    }

    void advance(zockwerk::SignalWriter& out)
    {
        if (numTurns_ > 0)
        {
            direction_ = turns_[0];
            turns_[0] = turns_[1];
            --numTurns_;
            out.emit(onTurn);
        }

        const Cell head { (body_[0].x + direction_.x + columns) % columns, (body_[0].y + direction_.y + rows) % rows };
        const auto eats = head == food_;
        if (eats)
            length_ = std::min(length_ + 1, maxLength);

        // Das letzte Feld wird in diesem Schritt frei und zählt nicht als Biss.
        const auto bites = std::find(body_.begin(), body_.begin() + length_ - 1, head) != body_.begin() + length_ - 1;
        if (bites)
            length_ = startLength;

        std::copy_backward(body_.begin(), body_.begin() + length_ - 1, body_.begin() + length_);
        body_[0] = head;

        out.emit(onStep);
        if (bites)
            out.emit(onBite);
        if (eats)
        {
            placeFood();
            out.emit(onEat);
        }
    }

    void placeFood()
    {
        do
            food_ = { static_cast<int>(nextRandom() % columns), static_cast<int>(nextRandom() % rows) };
        while (std::find(body_.begin(), body_.begin() + length_, food_) != body_.begin() + length_);
    }

    // SplitMix64: liefert auf jedem System dieselbe Folge.
    uint64_t nextRandom()
    {
        auto z = (random_ += 0x9e3779b97f4a7c15u);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
        return z ^ (z >> 31);
    }

    static void addCell(zockwerk::DrawList& out, Cell c, float size, zockwerk::Colour colour)
    {
        out.push_back({ zockwerk::Shape::Kind::Rect,
                        (static_cast<float>(c.x) + 0.5f) / columns, (static_cast<float>(c.y) + 0.5f) / rows,
                        size / columns, size / rows, colour });
    }

    std::array<Cell, maxLength> body_ {};
    int length_ = startLength;
    Cell direction_ { 1, 0 }, held_, food_;
    std::array<Cell, 2> turns_ {};
    size_t numTurns_ = 0;
    double progress_ = 0.0, stepsPerSecond_ = 8.0;
    uint64_t random_ = 1;
};

} // namespace

ZOCKWERK_SCENE(snake, Snake)

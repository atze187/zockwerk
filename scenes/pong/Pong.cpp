// SPDX-License-Identifier: AGPL-3.0-or-later
#include <zockwerk/Registry.h>

#include <algorithm>
#include <cmath>

namespace {

// Rechnet in einem Feld von 16 x 9 Einheiten, damit Winkel stimmen.
class Pong final : public zockwerk::IScene
{
public:
    Pong() { reset(1, {}); }

    const zockwerk::ModuleInfo& info() const override
    {
        static const zockwerk::ModuleInfo i { "pong", "Pong-Klon", "Zockwerk", "AGPL-3.0-or-later", 1 };
        return i;
    }

    std::span<const zockwerk::ActionInfo> actions() const override
    {
        static const std::vector<zockwerk::ActionInfo> a {
            { "left.move", zockwerk::ActionKind::Axis, { "lefty", "dpady", "wasdy" } },
            { "right.move", zockwerk::ActionKind::Axis, { "righty", "arrowy" } }
        };
        return a;
    }

    std::span<const zockwerk::SignalInfo> signals() const override
    {
        using enum zockwerk::SignalKind;
        static const std::vector<zockwerk::SignalInfo> s {
            { "ball.x", Continuous, 0.0f, 1.0f },
            { "ball.y", Continuous, 0.0f, 1.0f },
            { "ball.speed", Continuous, 0.0f, 1.0f },
            { "paddle.left.y", Continuous, 0.0f, 1.0f },
            { "paddle.right.y", Continuous, 0.0f, 1.0f },
            { "ball.inPlay", State, 0.0f, 1.0f },
            { "ball.onPaddleHit", Event, 0.0f, 1.0f },
            { "ball.onWallBounce", Event, 0.0f, 1.0f },
            { "game.onScore", Event, 0.0f, 1.0f }
        };
        return s;
    }

    void reset(uint64_t seed, const zockwerk::Config& config) override
    {
        random_ = seed;
        computer_ = config.text("opponent", "cpu") != "stick";
        left_ = right_ = height / 2;
        aim_ = wait_ = 0.0;
        serve((nextRandom() & 1) != 0 ? 1.0 : -1.0);
    }

    void step(const zockwerk::InputFrame& input, double dt, zockwerk::SignalWriter& out) override
    {
        move(left_, static_cast<double>(input[leftMove]) * paddleSpeed * dt);
        if (computer_)
        {
            // Der Computer ist etwas langsamer als ein schneller Ball und verliert deshalb manchmal.
            const auto goal = inPlay_ && vx_ > 0.0 ? y_ + aim_ : height / 2;
            move(right_, std::clamp(goal - right_, -computerSpeed * dt, computerSpeed * dt));
        }
        else
            move(right_, static_cast<double>(input[rightMove]) * paddleSpeed * dt);

        if (inPlay_)
            moveBall(dt, out);
        else if ((wait_ -= dt) <= 0.0)
            serve(nextServe_);

        out.set(ballX, static_cast<float>(x_ / width));
        out.set(ballY, static_cast<float>(y_ / height));
        out.set(ballSpeed, loudness());
        out.set(paddleLeft, static_cast<float>((left_ - paddleHalf) / (height - 2 * paddleHalf)));
        out.set(paddleRight, static_cast<float>((right_ - paddleHalf) / (height - 2 * paddleHalf)));
        out.set(isInPlay, inPlay_ ? 1.0f : 0.0f);
    }

    void draw(zockwerk::DrawList& out) const override
    {
        for (int i = 0; i < 9; ++i)
            addRect(out, width / 2, i + 0.5, 0.08, 0.5, { 70, 78, 90 });
        addRect(out, leftX, left_, 0.3, 2 * paddleHalf, { 122, 200, 255 });
        addRect(out, rightX, right_, 0.3, 2 * paddleHalf, { 255, 170, 90 });
        if (inPlay_)
            addRect(out, x_, y_, 2 * ballHalf, 2 * ballHalf, { 255, 255, 255 });
    }

private:
    static constexpr double width = 16.0, height = 9.0;
    static constexpr double paddleHalf = 0.9, ballHalf = 0.16, leftX = 0.7, rightX = width - 0.7;
    static constexpr double paddleSpeed = 14.0, computerSpeed = 7.0;
    static constexpr double startSpeed = 7.0, maxSpeed = 20.0, speedUp = 1.06, pause = 1.0;

    enum Action { leftMove, rightMove };
    enum Signal { ballX, ballY, ballSpeed, paddleLeft, paddleRight, isInPlay, onPaddleHit, onWallBounce, onScore };

    static void move(double& paddle, double distance)
    {
        paddle = std::clamp(paddle + distance, paddleHalf, height - paddleHalf);
    }

    float loudness() const { return static_cast<float>(std::min(speed_ / maxSpeed, 1.0)); }

    void serve(double direction)
    {
        x_ = width / 2;
        y_ = height / 2 + (unit() - 0.5) * 4.0;
        speed_ = startSpeed;
        setDirection(direction, (unit() - 0.5) * 0.8);
        inPlay_ = true;
    }

    void setDirection(double sign, double angle)
    {
        vx_ = sign * speed_ * std::cos(angle);
        vy_ = speed_ * std::sin(angle);
    }

    void moveBall(double dt, zockwerk::SignalWriter& out)
    {
        const auto before = x_;
        x_ += vx_ * dt;
        y_ += vy_ * dt;

        if ((y_ < ballHalf && vy_ < 0.0) || (y_ > height - ballHalf && vy_ > 0.0))
        {
            y_ = std::clamp(y_, ballHalf, height - ballHalf);
            vy_ = -vy_;
            out.emit(onWallBounce, loudness());
        }

        const auto faceLeft = leftX + 0.15 + ballHalf, faceRight = rightX - 0.15 - ballHalf;
        if (vx_ < 0.0 && before >= faceLeft && x_ < faceLeft)
            hit(left_, faceLeft, 1.0, out);
        else if (vx_ > 0.0 && before <= faceRight && x_ > faceRight)
            hit(right_, faceRight, -1.0, out);

        if (x_ < 0.0 || x_ > width)
        {
            nextServe_ = x_ < 0.0 ? 1.0 : -1.0;
            x_ = std::clamp(x_, 0.0, width);
            inPlay_ = false;
            wait_ = pause;
            out.emit(onScore);
        }
    }

    // Trifft der Ball weiter außen, fliegt er steiler zurück.
    void hit(double paddle, double face, double sign, zockwerk::SignalWriter& out)
    {
        const auto offset = (y_ - paddle) / (paddleHalf + ballHalf);
        if (std::abs(offset) > 1.0)
            return;
        x_ = face;
        speed_ = std::min(speed_ * speedUp, maxSpeed);
        setDirection(sign, offset * 0.95);
        aim_ = (unit() - 0.5) * 1.5 * paddleHalf;
        out.emit(onPaddleHit, loudness());
    }

    uint64_t nextRandom() // SplitMix64
    {
        auto z = (random_ += 0x9e3779b97f4a7c15u);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
        return z ^ (z >> 31);
    }
    double unit() { return static_cast<double>(nextRandom() >> 11) * 0x1.0p-53; }

    static void addRect(zockwerk::DrawList& out, double x, double y, double w, double h, zockwerk::Colour c)
    {
        out.push_back({ zockwerk::Shape::Kind::Rect, static_cast<float>(x / width), static_cast<float>(y / height),
                        static_cast<float>(w / width), static_cast<float>(h / height), c });
    }

    double x_ = 0, y_ = 0, vx_ = 0, vy_ = 0, speed_ = startSpeed;
    double left_ = 0, right_ = 0, aim_ = 0, wait_ = 0, nextServe_ = 1;
    bool inPlay_ = false, computer_ = true;
    uint64_t random_ = 1;
};

} // namespace

ZOCKWERK_SCENE(pong, Pong)

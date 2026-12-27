// SPDX-License-Identifier: AGPL-3.0-or-later
#include <catch2/catch_test_macros.hpp>
#include <zockwerk/Registry.h>

#include <cmath>
#include <set>

using namespace zockwerk;

namespace {

struct Player
{
    std::unique_ptr<IScene> scene;
    SignalWriter writer;
    SignalQueue queue;
    std::map<std::string, float> values;
    std::map<std::string, int> counts;
    std::vector<float> input;

    Player(const std::string& id, Config config, uint64_t seed = 1) : scene(create(id)), writer(scene->signals()), input(scene->actions().size())
    {
        scene->reset(seed, config);
    }

    static std::unique_ptr<IScene> create(const std::string& id)
    {
        for (const auto f : sceneFactories())
            if (auto s = f(); s->info().id == id)
                return s;
        return nullptr;
    }

    void tick()
    {
        scene->step({ input }, 1.0 / 240.0, writer);
        writer.commit(0, queue);
        while (const auto* m = queue.peek())
        {
            const auto& s = scene->signals()[m->signal];
            values[s.id] = m->value;
            if (s.kind == SignalKind::Event) ++counts[s.id];
            queue.pop();
        }
    }
    void run(double seconds) { for (int i = 0; i < std::lround(seconds * 240); ++i) tick(); }
    void press(float x, float y) { input[0] = x; input[1] = y; tick(); input[0] = input[1] = 0; tick(); }
};

Config speed(double s) { Config c; c.values["stepsPerSecond"] = s; return c; }

} // namespace

TEST_CASE("Snake laeuft im Takt, Boost verdoppelt ihn")
{
    Player p("snake", speed(8));
    p.run(10);
    REQUIRE(std::abs(p.counts["snake.onStep"] - 80) <= 1);
    p.input[2] = 1;
    p.run(10);
    REQUIRE(std::abs(p.counts["snake.onStep"] - 240) <= 1);
    REQUIRE(p.values["snake.isBoosting"] == 1.0f);
}

TEST_CASE("Snake lenkt, dreht nicht um und merkt sich zwei schnelle Kurven")
{
    Player p("snake", speed(4));
    p.tick();
    const auto x = p.values["snake.head.x"], y = p.values["snake.head.y"];
    p.press(-1, 0); // Umkehren wird ignoriert
    p.press(0, 1);
    p.press(-1, 0);
    p.run(0.5);
    REQUIRE(p.counts["snake.onTurn"] == 2);
    REQUIRE(p.values["snake.head.x"] == x - 1);
    REQUIRE(p.values["snake.head.y"] == y + 1);
}

TEST_CASE("Snake frisst, waechst, beisst sich und laeuft weiter")
{
    Player p("snake", speed(40));
    float longest = 0;
    for (int i = 0; i < 20000 && p.counts["snake.onBite"] == 0; ++i)
    {
        // Abwechselnd Reihen abfahren, ab Länge 8 enge Kreise drehen.
        if (p.values["snake.length"] >= 8) { p.press(0, 1); p.press(-1, 0); p.run(0.05); p.press(0, -1); p.press(1, 0); p.run(0.05); }
        else { p.run(0.8); p.press(0, 1); p.press(1, 0); }
        longest = std::max(longest, p.values["snake.length"]);
    }
    REQUIRE(longest >= 8);
    REQUIRE(p.counts["snake.onEat"] >= 5);
    REQUIRE(p.counts["snake.onBite"] == 1);
    const auto steps = p.counts["snake.onStep"];
    p.run(1);
    REQUIRE(p.counts["snake.onStep"] > steps);
}

TEST_CASE("Pong: Ballwechsel, Punkte und automatischer Aufschlag")
{
    Player p("pong", {});
    int servesSeen = 0;
    float before = 1, fastest = 0;
    for (int i = 0; i < 240 * 120; ++i)
    {
        // Linker Schläger folgt dem Ball
        const auto difference = p.values["ball.y"] - (0.1f + 0.8f * p.values["paddle.left.y"]);
        p.input[0] = std::fmax(-1.0f, std::fmin(1.0f, difference * 20));
        p.tick();
        const auto now = p.values["ball.inPlay"];
        if (now > before) ++servesSeen;
        before = now;
        fastest = std::fmax(fastest, p.values["ball.speed"]);
    }
    INFO("Treffer " << p.counts["ball.onPaddleHit"] << ", Wand " << p.counts["ball.onWallBounce"] << ", Punkte " << p.counts["game.onScore"] << ", Tempo " << fastest);
    REQUIRE(p.counts["ball.onPaddleHit"] > 20);
    REQUIRE(p.counts["ball.onWallBounce"] > 5);
    REQUIRE(p.counts["game.onScore"] >= 1);
    REQUIRE(servesSeen >= p.counts["game.onScore"] - 1);
    REQUIRE(fastest > 0.5f);
}

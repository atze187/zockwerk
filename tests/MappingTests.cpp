// SPDX-License-Identifier: AGPL-3.0-or-later
#include "AllocationCounter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <zockwerk/MappingEngine.h>

using namespace zockwerk;
using Catch::Approx;

namespace {

enum Signal : uint16_t { x, y, hit, bounce, on, on2 };
enum Param : uint16_t { cutoff, pitch, volume, trigger, gate };

const std::vector<SignalInfo> signals {
    { "x", SignalKind::Continuous, 0, 10 },  { "y", SignalKind::Continuous, 0, 1 },
    { "hit", SignalKind::Event, 0, 1 },      { "bounce", SignalKind::Event, 0, 1 },
    { "on", SignalKind::State, 0, 1 },       { "on2", SignalKind::State, 0, 1 }
};
const std::vector<ParamInfo> params {
    { "cutoff", ParamKind::Continuous, 40, 8000, 1000, "Hz" }, { "pitch", ParamKind::Continuous, 24, 60, 36, "" },
    { "volume", ParamKind::Continuous, 0, 1, 0.5f, "" },       { "trigger", ParamKind::Trigger, 0, 1, 0, "" },
    { "gate", ParamKind::Gate, 0, 1, 0, "" }
};

Connection wire(std::string from, std::string to)
{
    Connection c;
    c.from = std::move(from);
    c.to = std::move(to);
    return c;
}

struct Slice { int offset, length; std::vector<float> values; std::vector<TriggerEvent> events; };

struct Rig
{
    SignalQueue queue;
    CompiledMapping compiled;
    MappingEngine engine;

    explicit Rig(std::vector<Connection> c)
        : compiled(compileMapping(c, {}, signals, params)), engine(compiled.plan, 48000.0) {}

    // 48 Samples entsprechen einer Millisekunde.
    void send(uint16_t signal, float value, double ms = 0) { queue.push({ signal, value, static_cast<int64_t>(ms * 1e6) }); }

    std::vector<Slice> run(int samples = 32, double startMs = 0)
    {
        std::vector<Slice> out;
        engine.process(queue, static_cast<int64_t>(startMs * 1e6), samples,
                       [&](int offset, int n, std::span<const float> v, std::span<const TriggerEvent> e) {
                           out.push_back({ offset, n, { v.begin(), v.end() }, { e.begin(), e.end() } });
                       });
        return out;
    }

    float value(uint16_t param) { return run().back().values[param]; }
};

} // namespace

TEST_CASE("Normalize und Range")
{
    auto c = wire("x", "cutoff");
    c.range = Range { 100, 200 };
    Rig r({ c });
    REQUIRE(r.value(cutoff) == 1000.0f); // Grundwert, solange kein Signal da ist
    r.send(x, 2.5f);
    REQUIRE(r.value(cutoff) == Approx(125));
}

TEST_CASE("Invert")
{
    auto c = wire("x", "volume");
    c.invert = true;
    Rig r({ c });
    r.send(x, 2.0f);
    REQUIRE(r.value(volume) == Approx(0.8));
}

TEST_CASE("Curve: exponentiell teilt Frequenzen gleichmaessig auf")
{
    auto c = wire("x", "cutoff");
    c.curve = Curve::Exponential;
    c.range = Range { 100, 6400 };
    Rig r({ c });
    r.send(x, 5.0f);
    REQUIRE(r.value(cutoff) == Approx(800)); // drei von sechs Oktaven
    for (float v : { 0.0f, 0.3f, 1.0f })
        REQUIRE(applyCurve(Curve::Logarithmic, applyCurve(Curve::Exponential, v, 64), 64) == Approx(v).margin(1e-5));
}

TEST_CASE("Hold uebernimmt den Wert nur beim Ereignis")
{
    auto c = wire("y", "volume");
    c.holdOn = "hit";
    Rig r({ c });
    r.send(y, 0.9f);
    REQUIRE(r.value(volume) == 0.5f);
    r.send(hit, 1);
    REQUIRE(r.value(volume) == Approx(0.9));
    r.send(y, 0.1f);
    REQUIRE(r.value(volume) == Approx(0.9));
}

TEST_CASE("Smooth erreicht nach der eingestellten Zeit 63 Prozent, unabhaengig von der Blockgroesse")
{
    for (int block : { 17, 64, 480 })
    {
        auto c = wire("y", "volume");
        c.smoothMs = 10;
        Rig r({ c });
        r.send(y, 0);
        r.run(1);
        r.send(y, 1);
        float last = 0;
        for (int done = 0; done < 480;)
        {
            const auto n = std::min(block, 480 - done);
            last = r.run(n).back().values[volume];
            done += n;
        }
        REQUIRE(last == Approx(0.632).margin(0.002));
    }
}

TEST_CASE("Quantize trifft nur Toene der Tonleiter und bleibt in Range")
{
    auto c = wire("x", "pitch");
    c.range = Range { 28, 52 };
    c.quantize = Quantize { "E", "minor-pentatonic" };
    Rig r({ c });
    for (float v = 0; v <= 10; v += 0.25f)
    {
        r.send(x, v);
        const auto note = static_cast<int>(r.value(pitch));
        const auto step = (note - 28) % 12;
        REQUIRE((step == 0 || step == 3 || step == 5 || step == 7 || step == 10));
        REQUIRE(note >= 28);
        REQUIRE(note <= 52);
    }
}

TEST_CASE("Ereignis landet auf dem richtigen Sample")
{
    Rig r({ wire("hit", "trigger") });
    r.send(hit, 0.7f, 2.0); // 96 Samples nach Blockbeginn
    int found = -1, total = 0;
    for (const auto& s : r.run(256))
    {
        REQUIRE(s.offset == total);
        REQUIRE(s.length <= MappingEngine::maxSlice);
        total += s.length;
        for (const auto& e : s.events) { found = s.offset; REQUIRE(e.value == Approx(0.7)); }
    }
    REQUIRE(found == 96);
    REQUIRE(total == 256);
}

TEST_CASE("Ereignis nach Blockende bleibt fuer den naechsten Block liegen")
{
    Rig r({ wire("hit", "trigger") });
    r.send(hit, 1, 2.0);
    for (const auto& s : r.run(48)) REQUIRE(s.events.empty());
    const auto next = r.run(96, 1.0);
    int found = -1;
    for (const auto& s : next) if (! s.events.empty()) found = s.offset;
    REQUIRE(found == 48);
}

TEST_CASE("Hold und Trigger beim selben Ereignis: neuer Wert liegt schon an")
{
    auto c = wire("y", "volume");
    c.holdOn = "hit";
    Rig r({ wire("hit", "trigger"), c });
    r.send(y, 0.2f, 1.0);
    r.send(hit, 1, 1.0);
    bool seen = false;
    for (const auto& s : r.run(128))
        if (! s.events.empty()) { seen = true; REQUIRE(s.values[volume] == Approx(0.2)); }
    REQUIRE(seen);
}

TEST_CASE("Gate folgt dem State und bleibt offen, solange einer an ist")
{
    Rig r({ wire("on", "gate"), wire("on2", "gate") });
    const auto events = [&] { return r.run().front().events; };
    r.send(on, 1);
    REQUIRE(events().at(0).value == 1.0f);
    r.send(on2, 1);
    REQUIRE(events().empty());
    r.send(on, 0);
    REQUIRE(events().empty());
    r.send(on2, 0);
    REQUIRE(events().at(0).value == 0.0f);
}

TEST_CASE("Add addiert zum Grundwert, das Ergebnis wird begrenzt")
{
    auto a = wire("y", "volume");
    a.mode = Mode::Add;
    a.range = Range { 0, 0.3f };
    auto b = a;
    b.from = "x";
    b.range = Range { 0, 5 };
    Rig r({ a, b });
    r.send(y, 1);
    REQUIRE(r.value(volume) == Approx(0.8));
    r.send(x, 10);
    REQUIRE(r.value(volume) == 1.0f);
}

TEST_CASE("Fehlerhafte Verbindungen werden gemeldet und uebersprungen")
{
    auto badHold = wire("x", "cutoff");
    badHold.holdOn = "gibtsnicht";
    auto badRange = wire("x", "cutoff");
    badRange.range = Range { 5, 1 };
    auto badScale = wire("x", "pitch");
    badScale.quantize = Quantize { "H", "minor" };
    const std::vector<Connection> all {
        wire("gibtsnicht", "cutoff"), wire("x", "gibtsnicht"), wire("hit", "cutoff"), wire("x", "trigger"),
        badHold, badRange, badScale, wire("x", "volume"), wire("y", "volume")
    };
    const auto result = compileMapping(all, { { "alt", 1.0f } }, signals, params);
    REQUIRE(result.plan.entries.size() == 1);
    REQUIRE(result.issues.size() == 9); // acht Verbindungen und ein Klangparameter
}

TEST_CASE("process fordert keinen Speicher an, auch nicht bei einer Ereignisflut")
{
    std::vector<Connection> c { wire("hit", "trigger"), wire("bounce", "trigger"), wire("on", "gate") };
    auto p = wire("x", "pitch");
    p.quantize = Quantize { "E", "minor" };
    p.smoothMs = 5;
    c.push_back(p);
    Rig r(c);
    for (int i = 0; i < 1000; ++i) { r.send(hit, 1); r.send(x, static_cast<float>(i % 10)); }

    size_t triggers = 0;
    const auto before = allocationCount();
    r.engine.process(r.queue, 0, 512, [&](int, int, std::span<const float>, std::span<const TriggerEvent> e) { triggers += e.size(); });
    const auto after = allocationCount();
    REQUIRE(after == before);
    REQUIRE(triggers == 1000);
}

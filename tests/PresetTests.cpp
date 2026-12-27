// SPDX-License-Identifier: AGPL-3.0-or-later
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <zockwerk/MappingEngine.h>
#include <zockwerk/Preset.h>
#include <zockwerk/Registry.h>

#include <fstream>
#include <sstream>
#include <stdexcept>

using namespace zockwerk;
using Catch::Approx;

namespace {

std::string read(const std::string& name)
{
    std::ifstream file(std::string(ZOCKWERK_PRESET_DIR) + "/" + name, std::ios::binary);
    std::stringstream s;
    s << file.rdbuf();
    return s.str();
}

template <typename Module>
std::unique_ptr<Module> find(const std::vector<std::unique_ptr<Module> (*)()>& factories, const std::string& id)
{
    for (const auto create : factories)
        if (auto m = create(); m->info().id == id)
            return m;
    throw std::runtime_error("Modul fehlt: " + id);
}

const std::vector<SignalInfo> snake = [] { auto s = find(sceneFactories(), "snake"); return std::vector<SignalInfo>(s->signals().begin(), s->signals().end()); }();
const std::vector<SignalInfo> pong = [] { auto s = find(sceneFactories(), "pong"); return std::vector<SignalInfo>(s->signals().begin(), s->signals().end()); }();
const std::vector<ParamInfo> squareBass = [] { auto s = find(soundFactories(), "square-bass"); return std::vector<ParamInfo>(s->params().begin(), s->params().end()); }();

struct Result { std::vector<float> values; std::vector<float> triggers; };

Result play(MappingEngine& engine, SignalQueue& queue)
{
    Result r;
    engine.process(queue, 0, 32, [&](int, int, std::span<const float> v, std::span<const TriggerEvent> e) {
        r.values.assign(v.begin(), v.end());
        for (const auto& t : e) r.triggers.push_back(t.value);
    });
    return r;
}

} // namespace

TEST_CASE("Beide Presets passen zu Szene und Square Bass und ueberstehen Speichern und Laden")
{
    for (const auto& [file, signals] : { std::pair { "snake-bass.json", &snake }, std::pair { "pong-bass.json", &pong } })
    {
        const auto first = parsePreset(read(file));
        INFO(file << ": " << first.error);
        REQUIRE(first.preset);
        const auto text = writePreset(*first.preset);
        const auto second = parsePreset(text);
        REQUIRE(second.preset);
        REQUIRE(writePreset(*second.preset) == text);
        REQUIRE(text.find("0.7") != std::string::npos);
        REQUIRE(text.find("0.69999") == std::string::npos);

        const auto compiled = compileMapping(second.preset->mapping, second.preset->soundParams, *signals, squareBass);
        REQUIRE(compiled.issues.empty());
        REQUIRE(compiled.plan.entries.size() == first.preset->mapping.size());
    }
}

TEST_CASE("Snake Bass: Hoehe spielt die Note, Laenge verengt den Puls")
{
    const auto preset = *parsePreset(read("snake-bass.json")).preset;
    REQUIRE(preset.sceneConfig.number("stepsPerSecond", 0) == 8.0);
    MappingEngine engine(compileMapping(preset.mapping, preset.soundParams, snake, squareBass).plan, 48000);
    SignalQueue q;
    q.push({ 0, 31, 0 });  // rechts
    q.push({ 1, 17, 0 });  // oben
    q.push({ 2, 64, 0 });  // volle Länge
    q.push({ 4, 1, 0 });   // Schritt
    const auto r = play(engine, q);
    REQUIRE(r.values[0] == 52.0f);
    REQUIRE(r.values[1] == Approx(0.1));
    REQUIRE(r.values[3] == Approx(4000));
    REQUIRE(r.values[4] == 180.0f);
    REQUIRE(r.triggers.size() == 1);
    REQUIRE(r.triggers[0] == Approx(0.8));
}

TEST_CASE("Pong Bass: Wandtreffer wiederholt die letzte Note leiser")
{
    const auto preset = *parsePreset(read("pong-bass.json")).preset;
    MappingEngine engine(compileMapping(preset.mapping, preset.soundParams, pong, squareBass).plan, 48000);
    SignalQueue q;
    q.push({ 1, 0, 0 });
    q.push({ 6, 1, 0 });
    const auto hit = play(engine, q);
    q.push({ 1, 1, 0 });
    q.push({ 7, 1, 0 });
    const auto bounce = play(engine, q);
    REQUIRE(hit.values[0] == 28.0f);
    REQUIRE(bounce.values[0] == 28.0f);
    REQUIRE(hit.triggers.at(0) == Approx(1.0));
    REQUIRE(bounce.triggers.at(0) == Approx(0.5));
}

TEST_CASE("Kaputte Presets liefern eine Meldung statt eines Absturzes")
{
    const std::string head = R"({"formatVersion":1,"name":"a","scene":{"id":"s"},"sound":{"id":"k"},"mapping":[)";
    for (const auto& text : { std::string(), std::string("{"), std::string("[]"), std::string(R"({"formatVersion":99})"),
                              head + R"({"from":"a"}]})", head + R"({"from":"a","to":"b","curve":"krumm"}]})",
                              head + R"({"from":"a","to":"b","range":[1]}]})", head + R"({"from":"a","to":"b","range":[0,1e99]}]})",
                              head + R"({"from":"a","to":"b","smoothMs":-1}]})" })
    {
        const auto r = parsePreset(text);
        INFO(text);
        REQUIRE_FALSE(r.preset);
        REQUIRE_FALSE(r.error.empty());
    }
    REQUIRE(parsePreset(head + "]}").preset);
}

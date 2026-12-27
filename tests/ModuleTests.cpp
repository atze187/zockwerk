// SPDX-License-Identifier: AGPL-3.0-or-later
// Diese Prüfungen laufen für jedes angemeldete Modul.
#include "AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <zockwerk/Registry.h>

#include <array>
#include <cmath>
#include <random>
#include <set>

using namespace zockwerk;

namespace {

void checkInfo(const ModuleInfo& info, std::set<std::string>& ids)
{
    INFO("Modul: " << info.id);
    REQUIRE_FALSE(info.id.empty());
    REQUIRE_FALSE(info.name.empty());
    REQUIRE_FALSE(info.license.empty());
    REQUIRE(info.version >= 1);
    REQUIRE(ids.insert(info.id).second);
}

struct Recording { std::vector<SignalEvent> messages; };

Recording record(IScene& scene, uint64_t seed)
{
    scene.reset(seed, {});
    SignalQueue queue;
    SignalWriter writer(scene.signals());
    std::vector<float> input(scene.actions().size());
    std::minstd_rand random(7);
    Recording r;
    for (int i = 0; i < 240 * 20; ++i)
    {
        if (i % 30 == 0)
            for (size_t a = 0; a < input.size(); ++a)
            {
                const auto v = static_cast<float>(random() % 2001) / 1000.0f - 1.0f;
                input[a] = scene.actions()[a].kind == ActionKind::Button ? (v > 0 ? 1.0f : 0.0f) : v;
            }
        scene.step({ input }, 1.0 / 240.0, writer);
        writer.commit(i, queue);
        while (const auto* m = queue.peek()) { r.messages.push_back(*m); queue.pop(); }
    }
    REQUIRE(writer.droppedEvents() == 0);
    return r;
}

} // namespace

TEST_CASE("Szenen: IDs, Grenzen und Wiederholbarkeit")
{
    REQUIRE_FALSE(sceneFactories().empty());
    std::set<std::string> ids;
    for (const auto create : sceneFactories())
    {
        auto a = create(), b = create();
        checkInfo(a->info(), ids);
        std::set<std::string> names;
        for (const auto& s : a->signals()) { INFO(s.id); REQUIRE(names.insert(s.id).second); REQUIRE(s.min < s.max); }
        for (const auto& s : a->actions()) { INFO(s.id); REQUIRE(names.insert(s.id).second); }

        const auto first = record(*a, 42), second = record(*b, 42), again = record(*a, 42);
        REQUIRE_FALSE(first.messages.empty());
        const auto same = [](const Recording& l, const Recording& r) {
            return std::equal(l.messages.begin(), l.messages.end(), r.messages.begin(), r.messages.end(),
                              [](const auto& p, const auto& q) { return p.signal == q.signal && p.value == q.value && p.timeNs == q.timeNs; });
        };
        REQUIRE(same(first, second));
        REQUIRE(same(first, again)); // reset() stellt den Anfang vollständig wieder her

        DrawList shapes;
        a->draw(shapes);
        REQUIRE_FALSE(shapes.empty());
    }
}

TEST_CASE("Klangerzeuger: gueltige Samples, kein Speicher in process")
{
    REQUIRE_FALSE(soundFactories().empty());
    std::set<std::string> ids;
    for (const auto create : soundFactories())
    {
        auto sound = create();
        checkInfo(sound->info(), ids);
        const auto params = sound->params();
        std::set<std::string> names;
        for (const auto& p : params)
        {
            INFO(p.id);
            REQUIRE(names.insert(p.id).second);
            REQUIRE(p.min < p.max);
            REQUIRE(p.def >= p.min);
            REQUIRE(p.def <= p.max);
        }

        for (const double rate : { 44100.0, 48000.0, 96000.0 })
        {
            sound->prepare(rate, 32);
            std::array<float, 32> left {}, right {};
            std::array<float*, 2> channels { left.data(), right.data() };
            std::vector<float> values(params.size());
            std::vector<TriggerEvent> events;
            events.reserve(params.size());
            std::minstd_rand random(3);
            bool valid = true;
            float peak = 0;
            size_t allocations = 0;
            for (int i = 0; i < 20000; ++i)
            {
                events.clear();
                for (size_t p = 0; p < params.size(); ++p)
                {
                    const auto t = static_cast<float>(random() % 1001) / 1000.0f;
                    if (i % 50 == 0) values[p] = params[p].min + t * (params[p].max - params[p].min);
                    if (params[p].kind == ParamKind::Trigger && i % 100 == 0) events.push_back({ static_cast<uint16_t>(p), t });
                    if (params[p].kind == ParamKind::Gate && i % 150 == 0) events.push_back({ static_cast<uint16_t>(p), t > 0.5f ? 1.0f : 0.0f });
                }
                const auto samples = 1 + static_cast<int>(random() % 32);
                const auto before = allocationCount();
                sound->process({}, { channels.data(), 2, samples }, values, events);
                allocations += allocationCount() - before;
                for (int n = 0; n < samples; ++n)
                    for (const auto* c : channels) { valid = valid && std::isfinite(c[n]); peak = std::max(peak, std::abs(c[n])); }
            }
            INFO("Samplerate " << rate << ", Spitze " << peak);
            REQUIRE(valid);
            REQUIRE(allocations == 0);
            REQUIRE(peak > 0.0f);
            REQUIRE(peak <= 2.0f);
        }
    }
}

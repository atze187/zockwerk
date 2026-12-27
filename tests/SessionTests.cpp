// SPDX-License-Identifier: AGPL-3.0-or-later
#include "AllocationCounter.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <zockwerk/Session.h>

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <thread>

using namespace zockwerk;
using Catch::Approx;

namespace {

Preset load(const std::string& name)
{
    std::ifstream file(std::string(ZOCKWERK_PRESET_DIR) + "/" + name, std::ios::binary);
    std::stringstream s;
    s << file.rdbuf();
    return *parsePreset(s.str()).preset;
}

void writeWav(const std::string& path, const std::vector<float>& audio, uint32_t rate)
{
    std::ofstream f(path, std::ios::binary);
    const auto put = [&](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) f.put(static_cast<char>(v >> (8 * i))); };
    const auto size = static_cast<uint32_t>(audio.size() * 2);
    f << "RIFF"; put(36 + size, 4); f << "WAVEfmt "; put(16, 4); put(1, 2); put(1, 2); put(rate, 4); put(rate * 2, 4); put(2, 2); put(16, 2);
    f << "data"; put(size, 4);
    for (const auto s : audio) put(static_cast<uint32_t>(static_cast<int>(std::lround(std::fmax(-1.0f, std::fmin(1.0f, s)) * 32767))), 2);
}

float& at(ControlState& s, Control c) { return s[static_cast<size_t>(c)]; }

} // namespace

TEST_CASE("Beide Presets klingen von der Eingabe bis zum Audio, ohne Speicher im Audio-Thread")
{
    for (const std::string name : { "snake-bass", "pong-bass" })
    {
        INFO(name);
        auto result = Session::create(load(name + ".json"), 48000, sceneFactories(), soundFactories());
        REQUIRE(result.issues.empty());
        REQUIRE(result.session);

        constexpr int block = 128;
        const int blocks = 48000 * 16 / block;
        std::vector<float> audio(static_cast<size_t>(blocks * block));
        double nextStep = 0;
        size_t allocations = 0;
        ControlState controls {};
        for (int b = 0; b < blocks; ++b)
        {
            const auto end = (b + 1) * block * 1e9 / 48000;
            for (; nextStep < end; nextStep += 1e9 / 240)
            {
                const auto t = nextStep * 1e-9;
                at(controls, Control::leftx) = static_cast<float>(std::sin(t * 1.9));
                at(controls, Control::lefty) = static_cast<float>(std::cos(t * 1.3));
                at(controls, Control::south) = std::fmod(t, 8) > 6 ? 1.0f : 0.0f;
                result.session->step(controls, std::llround(nextStep));
            }
            float* channel = audio.data() + b * block;
            const auto before = allocationCount();
            result.session->render({ &channel, 1, block }, std::llround(b * block * 1e9 / 48000));
            allocations += allocationCount() - before;
        }
        REQUIRE(allocations == 0);
        for (const auto load : { result.session->sceneLoad(), result.session->soundLoad() })
        {
            REQUIRE(load.updates > 0);
            REQUIRE(load.average > 0.0f);
            REQUIRE(load.peak >= load.average);
        }

        double sum = 0, mean = 0;
        float peak = 0;
        for (const auto s : audio) { sum += s * s; mean += s; peak = std::max(peak, std::abs(s)); }
        const auto rms = std::sqrt(sum / static_cast<double>(audio.size()));
        INFO("Spitze " << peak << ", RMS " << rms);
        REQUIRE(peak > 0.05f);
        REQUIRE(peak <= 1.0f);
        REQUIRE(rms > 0.005);
        REQUIRE(std::abs(mean / static_cast<double>(audio.size())) < 0.01);

        result.session->publishDrawing();
        REQUIRE_FALSE(result.session->drawing().empty());

        // Zum Anhören: ZOCKWERK_WAV_DIR setzen.
        if (const auto* dir = std::getenv("ZOCKWERK_WAV_DIR"))
            writeWav(std::string(dir) + "/" + name + ".wav", audio, 48000);
    }
}

TEST_CASE("LoadMeter: Durchschnitt und Spitze je halbe Sekunde")
{
    LoadMeter m;
    for (int i = 0; i < 49; ++i) m.add(1.0e6, 1.0e7);
    REQUIRE(m.read().updates == 0);
    m.add(6.0e6, 1.0e7);
    REQUIRE(m.read().updates == 1);
    REQUIRE(m.read().average == Approx(0.11));
    REQUIRE(m.read().peak == Approx(0.6));
    for (int i = 0; i < 50; ++i) m.add(2.0e6, 1.0e7);
    REQUIRE(m.read().peak == Approx(0.2)); // alte Spitze ist vergessen
    m.add(1.0, 0.0); // leerer Block
    REQUIRE(m.read().updates == 2);
}

TEST_CASE("Unbekannte Module ergeben eine Meldung")
{
    auto preset = load("snake-bass.json");
    preset.sceneId = "gibtsnicht";
    const auto result = Session::create(preset, 48000, sceneFactories(), soundFactories());
    REQUIRE_FALSE(result.session);
    REQUIRE(result.issues.size() == 1);
}

TEST_CASE("AudioClock gleicht Schwankungen aus und faengt sich nach einer Pause")
{
    AudioClock clock;
    const double length = 480 * 1e9 / 48000;
    double previous = 0, worst = 0;
    for (int i = 0; i < 1000; ++i)
    {
        const auto jitter = (i % 7) * 0.4e6; // bis 2,4 ms zu spät
        const auto start = static_cast<double>(clock.blockStart(std::llround(i * length + jitter), 480, 48000));
        REQUIRE(start <= i * length + jitter - length);
        if (i > 0) worst = std::max(worst, std::abs(start - previous - length));
        previous = start;
    }
    REQUIRE(worst < 0.05e6);
    const auto late = 60e9;
    REQUIRE(static_cast<double>(clock.blockStart(std::llround(late), 480, 48000)) == Approx(late - length - AudioClock::reserveNs));
}

TEST_CASE("InputMapper: staerkster Ausschlag, Preset vor Standard, Meldungen")
{
    const std::vector<ActionInfo> actions { { "move", ActionKind::Axis, { "leftx", "arrowx" } }, { "jump", ActionKind::Button, { "south" } } };
    ControlState s {};
    InputMapper standard(actions, {});
    at(s, Control::leftx) = 0.3f;
    at(s, Control::arrowx) = -1;
    at(s, Control::south) = 1;
    REQUIRE(standard.map(s)[0] == -1.0f);
    REQUIRE(standard.map(s)[1] == 1.0f);

    InputMapper custom(actions, { { "jump", { "east", "quatsch" } }, { "fliegen", { "south" } } });
    REQUIRE(custom.map(s)[1] == 0.0f);
    REQUIRE(custom.issues().size() == 2);

    REQUIRE(applyDeadZone(0.1f) == 0.0f);
    REQUIRE(applyDeadZone(-1.0f) == -1.0f);
    REQUIRE(controlFromName("space") == Control::space);
}

TEST_CASE("TripleBuffer liefert nie einen halb geschriebenen Stand")
{
    TripleBuffer<std::array<int, 64>> buffer;
    std::atomic<bool> done { false };
    std::thread writer([&] {
        for (int i = 1; i <= 100000; ++i) { buffer.back().fill(i); buffer.publish(); }
        done = true;
    });
    bool consistent = true;
    int last = 0;
    while (! done)
    {
        const auto& v = buffer.latest();
        for (const auto x : v) consistent = consistent && x == v[0];
        consistent = consistent && v[0] >= last;
        last = v[0];
    }
    writer.join();
    REQUIRE(consistent);
    REQUIRE(buffer.latest()[0] == 100000);
}

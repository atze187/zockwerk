// SPDX-License-Identifier: AGPL-3.0-or-later
#include <zockwerk/Registry.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {

// Nähert sich seinem Ziel ohne Sprünge.
struct Smoothed
{
    double value = 0.0, amount = 1.0;
    bool started = false;

    void setTime(double seconds, double sampleRate) { amount = seconds > 0.0 ? 1.0 - std::exp(-1.0 / (seconds * sampleRate)) : 1.0; }
    void start(double target) { if (! started) { value = target; started = true; } }
    double next(double target) { return value += (target - value) * amount; }
};

// Rechteckwelle mit Pulsbreite, Tiefpass und Hüllkurve.
class SquareBass final : public zockwerk::ISoundModule
{
public:
    const zockwerk::ModuleInfo& info() const override
    {
        static const zockwerk::ModuleInfo i { "square-bass", "Square Bass", "Zockwerk", "AGPL-3.0-or-later", 1 };
        return i;
    }

    std::span<const zockwerk::ParamInfo> params() const override
    {
        using enum zockwerk::ParamKind;
        static const std::vector<zockwerk::ParamInfo> p {
            { "osc.pitch", Continuous, 24.0f, 60.0f, 36.0f, "Note" },
            { "osc.width", Continuous, 0.05f, 0.5f, 0.5f, "" },
            { "osc.glide", Continuous, 0.0f, 500.0f, 0.0f, "ms" },
            { "filter.cutoff", Continuous, 40.0f, 8000.0f, 1000.0f, "Hz" },
            { "env.decay", Continuous, 20.0f, 2000.0f, 300.0f, "ms" },
            { "amp.volume", Continuous, 0.0f, 1.0f, 0.7f, "" },
            { "amp.gate", Gate, 0.0f, 1.0f, 0.0f, "" },
            { "env.trigger", Trigger, 0.0f, 1.0f, 0.0f, "" }
        };
        return p;
    }

    void prepare(double sampleRate, int) override
    {
        *this = SquareBass();
        sampleRate_ = sampleRate;
        attack_ = 1.0 - std::exp(-1.0 / (0.0007 * sampleRate));
        attackLength_ = static_cast<int>(0.003 * sampleRate);
        for (auto* s : { &width_, &cutoff_, &volume_ })
            s->setTime(0.003, sampleRate);
    }

    void process(zockwerk::AudioView, zockwerk::AudioView out,
                 std::span<const float> values,
                 std::span<const zockwerk::TriggerEvent> events) noexcept override
    {
        for (const auto& e : events)
        {
            if (e.param == gate)
                gateOpen_ = e.value >= 0.5f;
            if ((e.param == trigger && e.value > 0.0f) || (e.param == gate && gateOpen_))
            {
                peak_ = static_cast<double>(e.value);
                attackLeft_ = attackLength_;
            }
        }

        const auto target = [&](Param p) { return static_cast<double>(values[p]); };
        pitch_.setTime(target(glide) * 0.001, sampleRate_);
        pitch_.start(target(pitch));
        width_.start(target(width));
        cutoff_.start(target(cutoff));
        volume_.start(target(volume));

        // Nach env.decay ist der Ton um 60 dB abgeklungen.
        const auto fall = std::pow(0.001, 1000.0 / (target(decay) * sampleRate_));

        for (int n = 0; n < out.numSamples; ++n)
        {
            if (attackLeft_ > 0)
            {
                --attackLeft_;
                envelope_ += (peak_ - envelope_) * attack_;
            }
            else if (! gateOpen_)
            {
                envelope_ *= fall;
                if (envelope_ < 1.0e-6)
                    envelope_ = 0.0;
            }

            const auto step = 440.0 * std::exp2((pitch_.next(target(pitch)) - 69.0) / 12.0) / sampleRate_;
            const auto w = width_.next(target(width));
            phase_ += step;
            phase_ -= std::floor(phase_);

            // Geglättete Flanken (PolyBLEP) gegen Aliasing, danach den Gleichanteil abziehen.
            auto wave = phase_ < w ? 1.0 : -1.0;
            wave += edge(phase_, step);
            auto fallPhase = phase_ - w;
            fallPhase -= std::floor(fallPhase);
            wave -= edge(fallPhase, step);
            wave -= 2.0 * w - 1.0;

            const auto filtered = lowpass(wave, std::min(cutoff_.next(target(cutoff)), sampleRate_ * 0.45));
            const auto sample = static_cast<float>(filtered * envelope_ * volume_.next(target(volume)) * 0.5);
            for (int c = 0; c < out.numChannels; ++c)
                out.channels[c][n] = sample;
        }
    }

private:
    enum Param { pitch, width, glide, cutoff, decay, volume, gate, trigger }; // wie in params()

    static double edge(double t, double dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    // Zustandsvariables Filter, 12 dB pro Oktave, ohne Resonanz. Bleibt bei schnellen Fahrten stabil.
    double lowpass(double input, double frequency) noexcept
    {
        const auto g = std::tan(std::numbers::pi * frequency / sampleRate_);
        constexpr auto k = std::numbers::sqrt2;
        const auto a1 = 1.0 / (1.0 + g * (g + k));
        const auto v3 = input - state2_;
        const auto v1 = a1 * state1_ + g * a1 * v3;
        const auto v2 = state2_ + g * v1;
        state1_ = 2.0 * v1 - state1_;
        state2_ = 2.0 * v2 - state2_;
        return v2;
    }

    double sampleRate_ = 48000.0, phase_ = 0.0;
    double attack_ = 1.0, envelope_ = 0.0, peak_ = 0.0;
    int attackLength_ = 0, attackLeft_ = 0;
    bool gateOpen_ = false;
    double state1_ = 0.0, state2_ = 0.0;
    Smoothed pitch_, width_, cutoff_, volume_;
};

} // namespace

ZOCKWERK_SOUND(square_bass, SquareBass)

// SPDX-License-Identifier: AGPL-3.0-or-later
// Vorlage für einen Klangerzeuger: ein Sinuston, der nach jedem Trigger ausklingt.
#include <zockwerk/Registry.h>

#include <cmath>
#include <numbers>

namespace {

class TemplateSound final : public zockwerk::ISoundModule
{
public:
    const zockwerk::ModuleInfo& info() const override
    {
        static const zockwerk::ModuleInfo i { "template-sound", "Vorlage", "Dein Name", "AGPL-3.0-or-later", 1 };
        return i;
    }

    std::span<const zockwerk::ParamInfo> params() const override
    {
        static const std::vector<zockwerk::ParamInfo> p {
            { "osc.pitch", zockwerk::ParamKind::Continuous, 24.0f, 96.0f, 60.0f, "Note" },
            { "amp.volume", zockwerk::ParamKind::Continuous, 0.0f, 1.0f, 0.5f, "" },
            { "amp.trigger", zockwerk::ParamKind::Trigger, 0.0f, 1.0f, 0.0f, "" }
        };
        return p;
    }

    void prepare(double sampleRate, int) override
    {
        sampleRate_ = sampleRate;
        decay_ = std::exp(-1.0 / (0.3 * sampleRate));
        phase_ = level_ = target_ = 0.0;
    }

    void process(zockwerk::AudioView, zockwerk::AudioView out,
                 std::span<const float> values,
                 std::span<const zockwerk::TriggerEvent> events) noexcept override
    {
        for (const auto& e : events)
            if (e.param == trigger)
                target_ = e.value;

        const auto frequency = 440.0 * std::pow(2.0, (static_cast<double>(values[pitch]) - 69.0) / 12.0);
        const auto step = frequency / sampleRate_;

        for (int n = 0; n < out.numSamples; ++n)
        {
            target_ *= decay_;
            level_ += (target_ - level_) * 0.01; // kurzer Anstieg gegen Knackser
            phase_ += step;
            phase_ -= std::floor(phase_);
            const auto sample = std::sin(phase_ * 2.0 * std::numbers::pi) * level_ * static_cast<double>(values[volume]);
            for (int c = 0; c < out.numChannels; ++c)
                out.channels[c][n] = static_cast<float>(sample);
        }
    }

private:
    // Gleiche Reihenfolge wie in params().
    enum Param { pitch, volume, trigger };

    double sampleRate_ = 48000.0, decay_ = 0.0, phase_ = 0.0, level_ = 0.0, target_ = 0.0;
};

} // namespace

ZOCKWERK_SOUND(template_sound, TemplateSound)

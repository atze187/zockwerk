// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/MappingEngine.h"

namespace zockwerk {

MappingEngine::MappingEngine(MappingPlan plan, double sampleRate)
    : plan_(std::move(plan)),
      sampleRate_(sampleRate),
      signalValues_(plan_.signals.size(), 0.0f),
      signalKnown_(plan_.signals.size(), false),
      states_(plan_.entries.size()),
      values_(plan_.baseValues),
      replaceValues_(plan_.baseValues),
      addValues_(plan_.params.size(), 0.0f),
      gateCounts_(plan_.params.size(), 0)
{
    std::vector<size_t> perSignal(plan_.signals.size(), 0);
    for (const auto& e : plan_.entries)
        maxTriggersPerSignal_ = std::max(maxTriggersPerSignal_, ++perSignal[e.signal]);
    triggers_.resize(std::max<size_t>(64, maxTriggersPerSignal_));
}

float MappingEngine::shape(const MappingPlan::Entry& e, float signalValue) const noexcept
{
    auto x = std::clamp((signalValue - e.signalMin) * e.signalScale, 0.0f, 1.0f);
    if (e.invert)
        x = 1.0f - x;
    return applyCurve(e.curve, x, e.curveBase);
}

void MappingEngine::receive(const SignalEvent& message) noexcept
{
    if (message.signal >= plan_.signals.size())
        return;

    const auto kind = plan_.signals[message.signal].kind;
    const auto wasOn = signalKnown_[message.signal] && signalValues_[message.signal] >= 0.5f;
    const auto wasKnown = signalKnown_[message.signal];
    signalValues_[message.signal] = message.value;
    signalKnown_[message.signal] = true;

    for (size_t i = 0; i < plan_.entries.size(); ++i)
    {
        const auto& e = plan_.entries[i];
        auto& state = states_[i];

        if (kind == SignalKind::Event && e.hold == message.signal && signalKnown_[e.signal])
        {
            state.held = shape(e, signalValues_[e.signal]);
            state.hasHeld = true;
        }

        if (e.signal != message.signal)
            continue;

        if (e.target == ParamKind::Trigger)
        {
            const auto value = e.range.min + shape(e, message.value) * (e.range.max - e.range.min);
            const auto& p = plan_.params[e.param];
            triggers_[numTriggers_++] = { e.param, std::clamp(value, p.min, p.max) };
        }
        else if (e.target == ParamKind::Gate)
        {
            // Mehrere States auf einem Gate: offen, solange mindestens einer an ist.
            const auto before = wasKnown && wasOn != e.invert;
            const auto now = (message.value >= 0.5f) != e.invert;
            if (before == now)
                continue;
            auto& count = gateCounts_[e.param];
            count += now ? 1 : -1;
            if (count == (now ? 1 : 0))
                triggers_[numTriggers_++] = { e.param, now ? 1.0f : 0.0f };
        }
    }
}

void MappingEngine::updateValues(int numSamples) noexcept
{
    std::copy(plan_.baseValues.begin(), plan_.baseValues.end(), replaceValues_.begin());
    std::fill(addValues_.begin(), addValues_.end(), 0.0f);

    for (size_t i = 0; i < plan_.entries.size(); ++i)
    {
        const auto& e = plan_.entries[i];
        auto& state = states_[i];
        if (e.target != ParamKind::Continuous)
            continue;
        // Ohne Signal oder vor dem ersten Hold-Ereignis bleibt der Grundwert stehen.
        if (e.hold >= 0 ? ! state.hasHeld : ! signalKnown_[e.signal])
            continue;

        auto x = e.hold >= 0 ? state.held : shape(e, signalValues_[e.signal]);

        if (e.smoothSeconds > 0.0f && state.hasSmoothed)
        {
            const auto amount = 1.0f - std::exp(-static_cast<float>(numSamples) / (e.smoothSeconds * static_cast<float>(sampleRate_)));
            x = state.smoothed + (x - state.smoothed) * amount;
        }
        state.smoothed = x;
        state.hasSmoothed = true;

        auto value = e.range.min + x * (e.range.max - e.range.min);
        if (! e.notes.empty())
            value = nearestNote(e.notes, value);

        if (e.mode == Mode::Replace)
            replaceValues_[e.param] = value;
        else
            addValues_[e.param] += value;
    }

    for (size_t p = 0; p < values_.size(); ++p)
        if (plan_.params[p].kind == ParamKind::Continuous)
            values_[p] = std::clamp(replaceValues_[p] + addValues_[p], plan_.params[p].min, plan_.params[p].max);
}

} // namespace zockwerk

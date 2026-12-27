// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/Mapping.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace zockwerk {

namespace {

constexpr float defaultCurveBase = 32.0f;

template <typename Info>
int indexOf(std::span<const Info> infos, const std::string& id)
{
    const auto it = std::find_if(infos.begin(), infos.end(), [&](const auto& i) { return i.id == id; });
    return it == infos.end() ? -1 : static_cast<int>(it - infos.begin());
}

int pitchClass(const std::string& name)
{
    static const std::map<std::string, int> names {
        { "C", 0 }, { "C#", 1 }, { "Db", 1 }, { "D", 2 }, { "D#", 3 }, { "Eb", 3 }, { "E", 4 }, { "F", 5 },
        { "F#", 6 }, { "Gb", 6 }, { "G", 7 }, { "G#", 8 }, { "Ab", 8 }, { "A", 9 }, { "A#", 10 }, { "Bb", 10 }, { "B", 11 }
    };
    const auto it = names.find(name);
    return it == names.end() ? -1 : it->second;
}

const std::vector<int>* scaleSteps(const std::string& name)
{
    static const std::map<std::string, std::vector<int>> scales {
        { "chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
        { "major", { 0, 2, 4, 5, 7, 9, 11 } },
        { "minor", { 0, 2, 3, 5, 7, 8, 10 } },
        { "dorian", { 0, 2, 3, 5, 7, 9, 10 } },
        { "major-pentatonic", { 0, 2, 4, 7, 9 } },
        { "minor-pentatonic", { 0, 3, 5, 7, 10 } }
    };
    const auto it = scales.find(name);
    return it == scales.end() ? nullptr : &it->second;
}

} // namespace

bool canConnect(SignalKind from, ParamKind to) noexcept
{
    switch (to)
    {
        case ParamKind::Continuous: return from != SignalKind::Event;
        case ParamKind::Trigger:    return from == SignalKind::Event;
        case ParamKind::Gate:       return from == SignalKind::State;
    }
    return false;
}

float applyCurve(Curve curve, float x, float base) noexcept
{
    switch (curve)
    {
        case Curve::Linear:      return x;
        case Curve::Exponential: return (std::pow(base, x) - 1.0f) / (base - 1.0f);
        case Curve::Logarithmic: return std::log(1.0f + x * (base - 1.0f)) / std::log(base);
    }
    return x;
}

std::optional<std::vector<float>> notesInScale(const Quantize& quantize, Range range)
{
    const auto root = pitchClass(quantize.root);
    const auto* steps = scaleSteps(quantize.scale);
    if (root < 0 || steps == nullptr)
        return std::nullopt;

    std::vector<float> notes;
    const auto first = static_cast<int>(std::ceil(std::max(range.min, 0.0f)));
    const auto last = static_cast<int>(std::floor(std::min(range.max, 127.0f)));
    for (int note = first; note <= last; ++note)
        if (std::find(steps->begin(), steps->end(), (note - root + 12) % 12) != steps->end())
            notes.push_back(static_cast<float>(note));
    return notes;
}

float nearestNote(std::span<const float> notes, float value) noexcept
{
    if (notes.empty())
        return value;
    const auto upper = std::lower_bound(notes.begin(), notes.end(), value);
    if (upper == notes.begin())
        return notes.front();
    if (upper == notes.end())
        return notes.back();
    const auto lower = upper - 1;
    return value - *lower <= *upper - value ? *lower : *upper;
}

CompiledMapping compileMapping(std::span<const Connection> connections,
                               const std::map<std::string, float>& paramValues,
                               std::span<const SignalInfo> signals,
                               std::span<const ParamInfo> params)
{
    CompiledMapping result;
    auto& plan = result.plan;
    plan.signals.assign(signals.begin(), signals.end());
    plan.params.assign(params.begin(), params.end());
    for (const auto& p : params)
        plan.baseValues.push_back(p.kind == ParamKind::Continuous ? p.def : 0.0f);

    for (const auto& [id, value] : paramValues)
    {
        const auto index = indexOf(params, id);
        if (index < 0 || params[static_cast<size_t>(index)].kind != ParamKind::Continuous)
        {
            result.issues.push_back({ -1, "Unbekannter Klangparameter: " + id });
            continue;
        }
        const auto& p = params[static_cast<size_t>(index)];
        plan.baseValues[static_cast<size_t>(index)] = std::clamp(value, p.min, p.max);
    }

    std::vector<bool> replaced(params.size(), false);

    for (size_t i = 0; i < connections.size(); ++i)
    {
        const auto& c = connections[i];
        const auto reject = [&](std::string message) {
            result.issues.push_back({ static_cast<int>(i), std::move(message) });
        };

        const auto s = indexOf(signals, c.from);
        const auto p = indexOf(params, c.to);
        if (s < 0) { reject("Signal nicht gefunden: " + c.from); continue; }
        if (p < 0) { reject("Parameter nicht gefunden: " + c.to); continue; }

        const auto& signal = signals[static_cast<size_t>(s)];
        const auto& param = params[static_cast<size_t>(p)];
        if (! canConnect(signal.kind, param.kind)) { reject("Signalart passt nicht zum Ziel: " + c.from + " -> " + c.to); continue; }

        MappingPlan::Entry e;
        e.signal = static_cast<uint16_t>(s);
        e.param = static_cast<uint16_t>(p);
        e.mode = c.mode;
        e.target = param.kind;
        e.curve = c.curve;
        e.invert = c.invert;
        e.signalMin = signal.min;
        e.signalScale = signal.max > signal.min ? 1.0f / (signal.max - signal.min) : 0.0f;
        e.range = c.range.value_or(Range { param.min, param.max });

        if (! (e.range.min <= e.range.max)) { reject("Range: Minimum ist größer als Maximum, bitte invert nutzen"); continue; }

        // Mit diesem Exponenten steigt der Zielwert pro Wegstück um denselben Faktor.
        // Bei Frequenzen klingt das gleichmäßig.
        e.curveBase = e.range.min > 0.0f && e.range.max > e.range.min * 1.001f ? e.range.max / e.range.min : defaultCurveBase;

        if (param.kind == ParamKind::Continuous)
        {
            if (! c.holdOn.empty())
            {
                e.hold = indexOf(signals, c.holdOn);
                if (e.hold < 0 || signals[static_cast<size_t>(e.hold)].kind != SignalKind::Event)
                {
                    reject("Hold-Ereignis nicht gefunden: " + c.holdOn);
                    continue;
                }
            }
            e.smoothSeconds = std::max(0.0f, c.smoothMs) * 0.001f;

            if (c.quantize)
            {
                auto notes = notesInScale(*c.quantize, e.range);
                if (! notes) { reject("Unbekannte Tonleiter: " + c.quantize->root + " " + c.quantize->scale); continue; }
                if (notes->empty()) { reject("Range enthält keine Note der Tonleiter"); continue; }
                e.notes = std::move(*notes);
            }

            if (c.mode == Mode::Replace)
            {
                if (replaced[e.param]) { reject("Ziel wird bereits von einer anderen Verbindung ersetzt: " + c.to); continue; }
                replaced[e.param] = true;
            }
        }
        plan.entries.push_back(std::move(e));
    }
    return result;
}

} // namespace zockwerk

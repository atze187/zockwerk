// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Mapping.h"
#include "SpscQueue.h"

#include <algorithm>
#include <cmath>

namespace zockwerk {

// Übersetzt Szenen-Signale in Parameterwerte und Trigger. Der Konstruktor fordert Speicher an,
// process() nie. Ein neues Mapping ist deshalb eine neue Engine, gebaut außerhalb des Audio-Threads.
class MappingEngine
{
public:
    static constexpr int maxSlice = 32;

    MappingEngine(MappingPlan plan, double sampleRate);

    // Verarbeitet einen Audioblock und ruft für jeden Abschnitt auf:
    //   render(int offset, int numSamples, std::span<const float> values, std::span<const TriggerEvent> events)
    // blockStartNs ist die Szenenzeit des ersten Samples. Der Aufrufer zieht davon eine feste
    // Verzögerung ab, damit Ereignisse ohne Zeitschwankung im richtigen Block landen.
    template <typename Render>
    void process(SignalQueue& queue, int64_t blockStartNs, int numSamples, Render&& render) noexcept
    {
        int position = 0;
        while (position < numSamples)
        {
            numTriggers_ = 0;
            auto next = numSamples;
            while (const auto* message = queue.peek())
            {
                const auto offset = std::floor(static_cast<double>(message->timeNs - blockStartNs) * sampleRate_ * 1.0e-9);
                if (offset > position)
                {
                    next = static_cast<int>(std::min<double>(offset, numSamples));
                    break;
                }
                if (numTriggers_ + maxTriggersPerSignal_ > triggers_.size() && numTriggers_ > 0)
                {
                    next = position + 1; // Puffer voll: Rest ein Sample später
                    break;
                }
                receive(*message);
                queue.pop();
            }

            const auto length = std::min(next - position, maxSlice);
            updateValues(length);
            render(position, length, std::span<const float>(values_),
                   std::span<const TriggerEvent>(triggers_.data(), numTriggers_));
            position += length;
        }
    }

    const MappingPlan& plan() const noexcept { return plan_; }

private:
    struct EntryState
    {
        float held = 0.0f, smoothed = 0.0f;
        bool hasHeld = false, hasSmoothed = false;
    };

    void receive(const SignalEvent& message) noexcept;
    void updateValues(int numSamples) noexcept;
    float shape(const MappingPlan::Entry& entry, float signalValue) const noexcept;

    MappingPlan plan_;
    double sampleRate_;
    std::vector<float> signalValues_;
    std::vector<bool> signalKnown_;
    std::vector<EntryState> states_;
    std::vector<float> values_, replaceValues_, addValues_;
    std::vector<TriggerEvent> triggers_;
    std::vector<int> gateCounts_;
    size_t numTriggers_ = 0;
    size_t maxTriggersPerSignal_ = 0;
};

} // namespace zockwerk

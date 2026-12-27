// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "SpscQueue.h"
#include "Types.h"

#include <vector>

namespace zockwerk {

// Nimmt die Signale einer Szene entgegen und gibt sie pro Simulationsschritt gesammelt weiter.
// Werte kommen immer vor den Ereignissen desselben Schritts an, egal in welcher Reihenfolge
// die Szene sie meldet. Dadurch sieht Hold beim Ereignis bereits den aktuellen Wert.
class SignalWriter
{
public:
    explicit SignalWriter(std::span<const SignalInfo> signals);

    // Für Continuous und State.
    void set(size_t signal, float value) noexcept;

    // Für Event. Ereigniswerte liegen im Bereich des Signals, üblich ist 0 bis 1.
    void emit(size_t signal, float value = 1.0f) noexcept;

    // Schickt geänderte Werte und danach alle Ereignisse in die Warteschlange. Ist sie voll,
    // werden Werte im nächsten Schritt erneut versucht, Ereignisse verworfen und gezählt.
    void commit(int64_t timeNs, SignalQueue& queue) noexcept;

    size_t droppedEvents() const noexcept { return dropped_; }

private:
    struct Slot
    {
        SignalInfo info;
        float value = 0.0f, sent = 0.0f;
        bool hasValue = false, wasSent = false;
    };

    static constexpr size_t maxEventsPerStep = 64;

    std::vector<Slot> slots_;
    std::array<SignalEvent, maxEventsPerStep> events_ {};
    size_t numEvents_ = 0;
    size_t dropped_ = 0;
};

} // namespace zockwerk

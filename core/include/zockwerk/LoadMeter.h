// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace zockwerk {

// Misst, welchen Anteil der verfügbaren Zeit ein Modul verbraucht. 1,0 heißt: Die Zeit ist voll
// ausgeschöpft, darüber gibt es Aussetzer. Ein Thread misst, ein anderer darf jederzeit lesen.
class LoadMeter
{
public:
    static constexpr double windowNs = 5.0e8; // Anzeige zweimal pro Sekunde erneuern

    struct Reading
    {
        float average = 0.0f, peak = 0.0f;
        uint32_t updates = 0; // ändert sich nicht mehr, wenn nichts mehr läuft
    };

    // Nur messender Thread.
    void add(double busyNs, double availableNs) noexcept
    {
        if (! (availableNs > 0.0))
            return;
        busy_ += busyNs;
        available_ += availableNs;
        worst_ = std::max(worst_, busyNs / availableNs);
        if (available_ < windowNs)
            return;
        average_.store(static_cast<float>(busy_ / available_), std::memory_order_relaxed);
        peak_.store(static_cast<float>(worst_), std::memory_order_relaxed);
        updates_.fetch_add(1, std::memory_order_release);
        busy_ = available_ = worst_ = 0.0;
    }

    Reading read() const noexcept
    {
        const auto updates = updates_.load(std::memory_order_acquire);
        return { average_.load(std::memory_order_relaxed), peak_.load(std::memory_order_relaxed), updates };
    }

private:
    double busy_ = 0.0, available_ = 0.0, worst_ = 0.0;
    std::atomic<float> average_ { 0.0f }, peak_ { 0.0f };
    std::atomic<uint32_t> updates_ { 0 };
};

// Führt etwas aus und gibt die verbrauchte Zeit in Nanosekunden zurück.
template <typename Work>
double timeNs(Work&& work)
{
    const auto start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count();
}

} // namespace zockwerk

// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Types.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace zockwerk {

// Warteschlange ohne Locks für genau einen schreibenden und einen lesenden Thread.
template <typename T, size_t Capacity>
class SpscQueue
{
    static_assert(Capacity > 1 && (Capacity & (Capacity - 1)) == 0, "Capacity muss eine Zweierpotenz sein");
    static_assert(std::is_trivially_copyable_v<T>);

public:
    // Nur schreibender Thread. Gibt false zurück, wenn kein Platz ist.
    bool push(const T& item) noexcept
    {
        const auto w = write_.load(std::memory_order_relaxed);
        if (w - read_.load(std::memory_order_acquire) == Capacity)
            return false;
        items_[w & (Capacity - 1)] = item;
        write_.store(w + 1, std::memory_order_release);
        return true;
    }

    // Nur lesender Thread. Zeiger bleibt bis pop() gültig, nullptr bedeutet leer.
    const T* peek() const noexcept
    {
        const auto r = read_.load(std::memory_order_relaxed);
        return r == write_.load(std::memory_order_acquire) ? nullptr : &items_[r & (Capacity - 1)];
    }

    // Nur lesender Thread und nur nach erfolgreichem peek().
    void pop() noexcept { read_.store(read_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }

private:
    std::array<T, Capacity> items_ {};
    alignas(64) std::atomic<size_t> write_ { 0 };
    alignas(64) std::atomic<size_t> read_ { 0 };
};

using SignalQueue = SpscQueue<SignalEvent, 4096>;

} // namespace zockwerk

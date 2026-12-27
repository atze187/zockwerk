// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/SignalWriter.h"

#include <algorithm>
#include <cmath>

namespace zockwerk {

SignalWriter::SignalWriter(std::span<const SignalInfo> signals)
{
    slots_.reserve(signals.size());
    for (const auto& info : signals)
        slots_.push_back({ info });
}

void SignalWriter::set(size_t signal, float value) noexcept
{
    if (signal >= slots_.size() || slots_[signal].info.kind == SignalKind::Event || ! std::isfinite(value))
        return;
    auto& slot = slots_[signal];
    slot.value = std::clamp(value, slot.info.min, slot.info.max);
    slot.hasValue = true;
}

void SignalWriter::emit(size_t signal, float value) noexcept
{
    if (signal >= slots_.size() || slots_[signal].info.kind != SignalKind::Event || ! std::isfinite(value))
        return;
    if (numEvents_ == events_.size())
    {
        ++dropped_;
        return;
    }
    const auto& info = slots_[signal].info;
    events_[numEvents_++] = { static_cast<uint16_t>(signal), std::clamp(value, info.min, info.max), 0 };
}

void SignalWriter::commit(int64_t timeNs, SignalQueue& queue) noexcept
{
    for (size_t i = 0; i < slots_.size(); ++i)
    {
        auto& slot = slots_[i];
        if (! slot.hasValue || (slot.wasSent && slot.sent == slot.value))
            continue;
        if (queue.push({ static_cast<uint16_t>(i), slot.value, timeNs }))
        {
            slot.sent = slot.value;
            slot.wasSent = true;
        }
    }
    for (size_t i = 0; i < numEvents_; ++i)
    {
        events_[i].timeNs = timeNs;
        if (! queue.push(events_[i]))
            ++dropped_;
    }
    numEvents_ = 0;
}

} // namespace zockwerk

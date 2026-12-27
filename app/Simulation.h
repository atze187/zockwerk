// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <zockwerk/Session.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>

// Zeit seit Programmstart, gemeinsam für Simulation und Audio.
int64_t nowNs() noexcept;

// Fragt das Gamepad ab und rechnet die Szene mit 240 Schritten pro Sekunde weiter.
class Simulation final : private juce::Thread
{
public:
    Simulation();
    ~Simulation() override;

    void setSession(std::shared_ptr<zockwerk::Session> session);
    std::shared_ptr<zockwerk::Session> session() const;

    juce::String gamepadName() const;
    void setKey(zockwerk::Control control, float value) noexcept;

    std::atomic<bool> playing { false };

private:
    void run() override;

    mutable juce::CriticalSection lock_; // nie im Audio-Thread benutzt
    std::shared_ptr<zockwerk::Session> session_;
    juce::String gamepadName_;
    std::array<std::atomic<float>, zockwerk::numControls> keys_ {};
};

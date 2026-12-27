// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Simulation.h"

#include <GamepadReader.h>

#include <chrono>

int64_t nowNs() noexcept
{
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return duration_cast<nanoseconds>(steady_clock::now() - start).count();
}

Simulation::Simulation() : Thread("zockwerk simulation")
{
    startThread(Priority::high);
}

Simulation::~Simulation() { stopThread(4000); }

void Simulation::setSession(std::shared_ptr<zockwerk::Session> session)
{
    const juce::ScopedLock sl(lock_);
    std::swap(session_, session); // die alte Session wird nach dem Lock freigegeben
}

std::shared_ptr<zockwerk::Session> Simulation::session() const
{
    const juce::ScopedLock sl(lock_);
    return session_;
}

juce::String Simulation::gamepadName() const
{
    const juce::ScopedLock sl(lock_);
    return gamepadName_;
}

void Simulation::setKey(zockwerk::Control control, float value) noexcept
{
    keys_[static_cast<size_t>(control)].store(value, std::memory_order_relaxed);
}

void Simulation::run()
{
    zockwerk::GamepadReader gamepad;
    zockwerk::ControlState controls {};
    constexpr auto tick = 1.0e9 / zockwerk::Session::stepsPerSecond;
    auto next = static_cast<double>(nowNs());
    int count = 0;

    while (! threadShouldExit())
    {
        // Nach einem langen Aussetzer nicht alles nachholen.
        if (static_cast<double>(nowNs()) - next > 2.0e8)
            next = static_cast<double>(nowNs());

        while (next <= static_cast<double>(nowNs()))
        {
            for (auto c = static_cast<size_t>(zockwerk::Control::arrowx); c < zockwerk::numControls; ++c)
                controls[c] = keys_[c].load(std::memory_order_relaxed);
            gamepad.poll(controls);

            const auto current = session();
            if (current != nullptr && playing.load(std::memory_order_relaxed))
            {
                // Der Zeitstempel ist der geplante Zeitpunkt, nicht der des Aufwachens.
                current->step(controls, static_cast<int64_t>(next));
                if (++count % 4 == 0)
                    current->publishDrawing();
            }
            next += tick;
        }

        const juce::String name = juce::String::fromUTF8(gamepad.name().c_str());
        if (name != gamepadName())
        {
            const juce::ScopedLock sl(lock_);
            gamepadName_ = name;
        }
        wait(1);
    }
}

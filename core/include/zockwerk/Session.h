// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Input.h"
#include "LoadMeter.h"
#include "MappingEngine.h"
#include "Preset.h"
#include "Registry.h"

#include <atomic>
#include <memory>

namespace zockwerk {

// Übergibt immer den neuesten Stand von einem Thread an einen anderen, ohne Locks.
template <typename T>
class TripleBuffer
{
public:
    T& back() noexcept { return items_[back_]; }
    void publish() noexcept { back_ = middle_.exchange(back_ | fresh, std::memory_order_acq_rel) & mask; }

    const T& latest() noexcept
    {
        if ((middle_.load(std::memory_order_relaxed) & fresh) != 0)
            front_ = middle_.exchange(front_, std::memory_order_acq_rel) & mask;
        return items_[front_];
    }

private:
    static constexpr unsigned fresh = 4, mask = 3;
    std::array<T, 3> items_ {};
    unsigned back_ = 0, front_ = 2;
    std::atomic<unsigned> middle_ { 1 };
};

// Leitet aus den unregelmäßigen Audio-Aufrufen eine ruhige Zeitachse ab.
class AudioClock
{
public:
    // Gibt die Szenenzeit des ersten Samples zurück. Sie liegt einen Block und eine kleine Reserve
    // zurück: So sind alle Ereignisse des Zeitraums schon da und landen auf ihrem genauen Sample.
    int64_t blockStart(int64_t nowNs, int numSamples, double sampleRate) noexcept;

    static constexpr double reserveNs = 2.0e6;

private:
    double expected_ = 0.0, delay_ = 0.0;
    bool running_ = false;
};

// Ein laufendes Preset: Szene, Mapping und Klangerzeuger. Kennt weder JUCE noch SDL.
class Session
{
public:
    static constexpr double stepsPerSecond = 240.0;

    struct Result
    {
        std::unique_ptr<Session> session; // leer, wenn Szene oder Klangerzeuger fehlen
        std::vector<std::string> issues;
    };

    static Result create(Preset preset, double sampleRate,
                         const std::vector<SceneFactory>& scenes, const std::vector<SoundFactory>& sounds);

    // Simulations-Thread
    void step(const ControlState& controls, int64_t time);
    void publishDrawing();

    // Audio-Thread. Fordert keinen Speicher an.
    void render(AudioView out, int64_t blockStartNs) noexcept;

    // UI-Thread
    const DrawList& drawing() noexcept { return drawings_.latest(); }

    // Anteil der verfügbaren Rechenzeit, nur für das Modul selbst. Aus jedem Thread lesbar.
    LoadMeter::Reading sceneLoad() const noexcept { return sceneLoad_.read(); }
    LoadMeter::Reading soundLoad() const noexcept { return soundLoad_.read(); }

    const Preset& preset() const noexcept { return preset_; }

private:
    Session(Preset, std::unique_ptr<IScene>, std::unique_ptr<ISoundModule>, MappingPlan, InputMapper, double sampleRate);

    Preset preset_;
    std::unique_ptr<IScene> scene_;
    std::unique_ptr<ISoundModule> sound_;
    InputMapper input_;
    SignalWriter writer_;
    SignalQueue queue_;
    MappingEngine engine_;
    TripleBuffer<DrawList> drawings_;
    LoadMeter sceneLoad_, soundLoad_;
    double sampleRate_;
    double drawNs_ = 0.0; // Zeichnen zählt zum nächsten Simulationsschritt
};

} // namespace zockwerk

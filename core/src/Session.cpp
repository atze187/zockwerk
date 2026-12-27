// SPDX-License-Identifier: AGPL-3.0-or-later
#include "zockwerk/Session.h"

#include <cmath>

namespace zockwerk {

int64_t AudioClock::blockStart(int64_t nowNs, int numSamples, double sampleRate) noexcept
{
    const auto now = static_cast<double>(nowNs);
    const auto length = static_cast<double>(numSamples) * 1.0e9 / sampleRate;

    // Große Abweichung: Start, Pause oder anderer Puffer. Sonst nur langsam nachregeln.
    const auto error = now - expected_;
    if (! running_ || std::abs(error) > 5.0e7 || length > delay_)
    {
        running_ = true;
        expected_ = now;
        delay_ = length;
    }
    else
        expected_ += error * 0.01;

    const auto start = expected_ - delay_ - reserveNs;
    expected_ += length;
    return std::llround(start);
}

namespace {

template <typename Module>
std::unique_ptr<Module> findModule(const std::vector<std::unique_ptr<Module> (*)()>& factories, const std::string& id)
{
    for (const auto create : factories)
        if (auto module = create(); module->info().id == id)
            return module;
    return nullptr;
}

} // namespace

Session::Result Session::create(Preset preset, double sampleRate,
                                const std::vector<SceneFactory>& scenes, const std::vector<SoundFactory>& sounds)
{
    Result result;
    auto scene = findModule(scenes, preset.sceneId);
    auto sound = findModule(sounds, preset.soundId);
    if (scene == nullptr)
        result.issues.push_back("Szene nicht gefunden: " + preset.sceneId);
    if (sound == nullptr)
        result.issues.push_back("Klangerzeuger nicht gefunden: " + preset.soundId);
    if (scene == nullptr || sound == nullptr)
        return result;

    auto mapping = compileMapping(preset.mapping, preset.soundParams, scene->signals(), sound->params());
    for (auto& issue : mapping.issues)
        result.issues.push_back(std::move(issue.message));

    InputMapper input(scene->actions(), preset.input);
    result.issues.insert(result.issues.end(), input.issues().begin(), input.issues().end());

    scene->reset(preset.seed, preset.sceneConfig);
    sound->prepare(sampleRate, MappingEngine::maxSlice);
    result.session.reset(new Session(std::move(preset), std::move(scene), std::move(sound),
                                     std::move(mapping.plan), std::move(input), sampleRate));
    result.session->publishDrawing();
    return result;
}

Session::Session(Preset preset, std::unique_ptr<IScene> scene, std::unique_ptr<ISoundModule> sound,
                 MappingPlan plan, InputMapper input, double sampleRate)
    : preset_(std::move(preset)), scene_(std::move(scene)), sound_(std::move(sound)),
      input_(std::move(input)), writer_(scene_->signals()), engine_(std::move(plan), sampleRate), sampleRate_(sampleRate)
{
}

void Session::step(const ControlState& controls, int64_t time)
{
    const InputFrame input { input_.map(controls) };
    const auto busy = timeNs([&] { scene_->step(input, 1.0 / stepsPerSecond, writer_); });
    sceneLoad_.add(busy + drawNs_, 1.0e9 / stepsPerSecond);
    drawNs_ = 0.0;
    writer_.commit(time, queue_);
}

void Session::publishDrawing()
{
    auto& list = drawings_.back();
    list.clear();
    drawNs_ += timeNs([&] { scene_->draw(list); });
    drawings_.publish();
}

void Session::render(AudioView out, int64_t blockStartNs) noexcept
{
    constexpr int maxChannels = 8;
    double busy = 0.0;
    const auto numChannels = std::min(out.numChannels, maxChannels);
    engine_.process(queue_, blockStartNs, out.numSamples,
                    [&](int offset, int length, std::span<const float> values, std::span<const TriggerEvent> events) {
                        std::array<float*, maxChannels> channels {};
                        for (int c = 0; c < numChannels; ++c)
                            channels[static_cast<size_t>(c)] = out.channels[c] + offset;
                        busy += timeNs([&] { sound_->process({}, { channels.data(), numChannels, length }, values, events); });
                    });
    soundLoad_.add(busy, static_cast<double>(out.numSamples) * 1.0e9 / sampleRate_);
}

} // namespace zockwerk

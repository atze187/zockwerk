// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Processor.h"

#include "Editor.h"

#include <PresetData.h>

Processor::Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    loadPreset(juce::String::fromUTF8(PresetData::snakebass_json, PresetData::snakebass_jsonSize));
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Processor::prepareToPlay(double sampleRate, int)
{
    const juce::ScopedLock sl(loadLock_);
    if (juce::approximatelyEqual(sampleRate, sampleRate_) || active_ == nullptr)
    {
        sampleRate_ = sampleRate;
        return;
    }
    sampleRate_ = sampleRate;
    activate(active_->preset());
}

void Processor::activate(zockwerk::Preset preset)
{
    auto result = zockwerk::Session::create(std::move(preset), sampleRate_, zockwerk::sceneFactories(), zockwerk::soundFactories());
    issues_.clear();
    for (const auto& issue : result.issues)
        issues_.add(juce::String::fromUTF8(issue.c_str()));
    if (result.session == nullptr)
        return;

    std::shared_ptr<zockwerk::Session> next = std::move(result.session);
    simulation.setSession(next);
    {
        const juce::ScopedLock callback(getCallbackLock());
        std::swap(active_, next);
    }
    // `next` hält jetzt die alte Session und gibt sie hier frei, außerhalb des Audio-Threads.
}

void Processor::loadPreset(const juce::String& json)
{
    auto parsed = zockwerk::parsePreset(json.toStdString());
    const juce::ScopedLock sl(loadLock_);
    if (parsed.preset)
        activate(std::move(*parsed.preset));
    else
        issues_ = juce::StringArray { juce::String::fromUTF8(parsed.error.c_str()) };
}

juce::String Processor::presetName() const
{
    const juce::ScopedLock sl(loadLock_);
    return active_ != nullptr ? juce::String::fromUTF8(active_->preset().name.c_str()) : juce::String();
}

juce::StringArray Processor::issues() const
{
    const juce::ScopedLock sl(loadLock_);
    return issues_;
}

void Processor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    midi.clear();
    audio.clear();
    if (active_ == nullptr || audio.getNumSamples() == 0)
        return;
    const auto start = clock_.blockStart(nowNs(), audio.getNumSamples(), sampleRate_);
    active_->render({ audio.getArrayOfWritePointers(), audio.getNumChannels(), audio.getNumSamples() }, start);
}

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    const juce::ScopedLock sl(loadLock_);
    if (active_ == nullptr)
        return;
    const auto text = zockwerk::writePreset(active_->preset());
    data.replaceAll(text.data(), text.size());
}

void Processor::setStateInformation(const void* data, int size)
{
    loadPreset(juce::String::fromUTF8(static_cast<const char*>(data), size));
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }

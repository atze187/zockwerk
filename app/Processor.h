// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Simulation.h"

#include <juce_audio_processors/juce_audio_processors.h>

class Processor final : public juce::AudioProcessor
{
public:
    Processor();

    void prepareToPlay(double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // Liest ein Preset und tauscht es aus. Bei einem Fehler bleibt das bisherige aktiv.
    // Nicht aus dem Audio-Thread aufrufen.
    void loadPreset(const juce::String& json);

    juce::String presetName() const;
    juce::StringArray issues() const;

    Simulation simulation;

private:
    void activate(zockwerk::Preset preset);

    mutable juce::CriticalSection loadLock_; // schützt Laden und Meldungen, nie im Audio-Thread
    juce::StringArray issues_;
    double sampleRate_ = 48000.0;

    std::shared_ptr<zockwerk::Session> active_; // Austausch nur unter getCallbackLock()
    zockwerk::AudioClock clock_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};

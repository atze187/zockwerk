// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "Processor.h"

// Balken für den Durchschnitt, Strich für die Spitze der letzten halben Sekunde.
class LoadDisplay final : public juce::Component
{
public:
    explicit LoadDisplay(juce::String title);
    void update(const zockwerk::Session* session, zockwerk::LoadMeter::Reading reading);
    void paint(juce::Graphics&) override;

private:
    juce::String title_;
    const zockwerk::Session* session_ = nullptr; // nur zum Vergleichen
    zockwerk::LoadMeter::Reading reading_;
    juce::uint32 lastUpdate_ = 0;
    bool active_ = false;
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor&);
    ~Editor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void readKeyboard();
    juce::Rectangle<int> sceneArea() const;

    Processor& processor_;
    juce::ComboBox presets_;
    juce::TextButton play_;
    juce::Label status_;
    LoadDisplay soundLoad_ { "Erzeuger" }, sceneLoad_ { "Szene" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};

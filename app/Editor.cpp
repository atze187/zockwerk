// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Editor.h"

#include <PresetData.h>

namespace {
constexpr int barHeight = 44, meterHeight = 32;

juce::String presetText(int index)
{
    return index == 0 ? juce::String::fromUTF8(PresetData::snakebass_json, PresetData::snakebass_jsonSize)
                      : juce::String::fromUTF8(PresetData::pongbass_json, PresetData::pongbass_jsonSize);
}
} // namespace

LoadDisplay::LoadDisplay(juce::String title) : title_(std::move(title)) { setInterceptsMouseClicks(false, false); }

void LoadDisplay::update(const zockwerk::Session* session, zockwerk::LoadMeter::Reading reading)
{
    const auto now = juce::Time::getMillisecondCounter();
    const auto isNew = session != session_ || reading.updates != reading_.updates;
    if (isNew)
        lastUpdate_ = now;
    // Kommen keine neuen Werte, läuft das Modul gerade nicht.
    const auto active = reading.updates > 0 && now - lastUpdate_ < 1200;
    if (! isNew && active == active_)
        return;
    session_ = session;
    reading_ = reading;
    active_ = active;
    repaint();
}

void LoadDisplay::paint(juce::Graphics& g)
{
    auto area = getLocalBounds();
    g.setFont(juce::FontOptions(13.0f));
    g.setColour(juce::Colours::lightgrey);
    g.drawText(title_, area.removeFromLeft(62), juce::Justification::centredLeft);

    const auto percent = [](float v) { return juce::String(v * 100.0f, 1).replaceCharacter('.', ',') + " %"; };
    g.drawText(active_ ? percent(reading_.average) + "  max " + percent(reading_.peak) : juce::String("-"),
               area.removeFromRight(130), juce::Justification::centredRight);

    const auto bar = area.withSizeKeepingCentre(area.getWidth() - 8, 8).toFloat();
    g.setColour(juce::Colour(0xff0d0f12));
    g.fillRect(bar);
    if (! active_)
        return;

    const auto average = juce::jlimit(0.0f, 1.0f, reading_.average), peak = juce::jlimit(0.0f, 1.0f, reading_.peak);
    g.setColour(juce::Colour(peak < 0.5f ? 0xff7abe3e : peak < 0.8f ? 0xffffaa5a : 0xffff5a4a));
    g.fillRect(bar.withWidth(bar.getWidth() * average));
    g.fillRect(bar.getX() + (bar.getWidth() - 2.0f) * peak, bar.getY() - 2.0f, 2.0f, bar.getHeight() + 4.0f);
}

Editor::Editor(Processor& p) : AudioProcessorEditor(p), processor_(p)
{
    presets_.addItem("Snake Bass", 1);
    presets_.addItem("Pong Bass", 2);
    presets_.onChange = [this] {
        if (presets_.getSelectedId() > 0 && presets_.getText() != processor_.presetName())
            processor_.loadPreset(presetText(presets_.getSelectedId() - 1));
    };
    play_.onClick = [this] { processor_.simulation.playing = ! processor_.simulation.playing; };
    status_.setJustificationType(juce::Justification::centredLeft);
    status_.setMinimumHorizontalScale(0.7f);

    // Tasten sollen immer beim Spiel ankommen, nie bei den Bedienelementen.
    for (auto* c : std::initializer_list<juce::Component*> { &presets_, &play_, &status_, &soundLoad_, &sceneLoad_ })
    {
        c->setWantsKeyboardFocus(false);
        c->setMouseClickGrabsKeyboardFocus(false);
        addAndMakeVisible(c);
    }
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(480, 270 + barHeight + meterHeight, 2560, 1440 + barHeight + meterHeight);
    setSize(800, 450 + barHeight + meterHeight);
    timerCallback();
    startTimerHz(60);
}

Editor::~Editor()
{
    for (const auto c : { zockwerk::Control::arrowx, zockwerk::Control::arrowy, zockwerk::Control::wasdx, zockwerk::Control::wasdy, zockwerk::Control::space })
        processor_.simulation.setKey(c, 0.0f);
}

juce::Rectangle<int> Editor::sceneArea() const
{
    const auto area = getLocalBounds().withTrimmedTop(barHeight).withTrimmedBottom(meterHeight);
    const auto scale = std::min(area.getWidth() / 16.0, area.getHeight() / 9.0);
    return area.withSizeKeepingCentre(juce::roundToInt(scale * 16.0), juce::roundToInt(scale * 9.0));
}

void Editor::resized()
{
    auto bar = getLocalBounds().removeFromTop(barHeight).reduced(8);
    presets_.setBounds(bar.removeFromLeft(150));
    bar.removeFromLeft(8);
    play_.setBounds(bar.removeFromLeft(90));
    bar.removeFromLeft(8);
    status_.setBounds(bar);

    auto meters = getLocalBounds().removeFromBottom(meterHeight).reduced(10, 4).withTrimmedRight(14);
    soundLoad_.setBounds(meters.removeFromLeft(meters.getWidth() / 2).withTrimmedRight(8));
    sceneLoad_.setBounds(meters.withTrimmedLeft(8));
}

void Editor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff23272e));
    const auto area = sceneArea();
    g.setColour(juce::Colour(0xff0d0f12));
    g.fillRect(area);

    const auto session = processor_.simulation.session();
    if (session == nullptr)
        return;

    g.reduceClipRegion(area);
    const auto f = area.toFloat();
    for (const auto& s : session->drawing())
    {
        const juce::Rectangle<float> r(f.getX() + (s.x - s.width * 0.5f) * f.getWidth(),
                                       f.getBottom() - (s.y + s.height * 0.5f) * f.getHeight(),
                                       s.width * f.getWidth(), s.height * f.getHeight());
        g.setColour(juce::Colour(s.colour.r, s.colour.g, s.colour.b));
        if (s.kind == zockwerk::Shape::Kind::Circle)
            g.fillEllipse(r);
        else
            g.fillRect(r);
    }
}

bool Editor::keyPressed(const juce::KeyPress& key)
{
    using K = juce::KeyPress;
    const auto code = key.getKeyCode();
    for (const auto used : { K::leftKey, K::rightKey, K::upKey, K::downKey, K::spaceKey, int { 'W' }, int { 'A' }, int { 'S' }, int { 'D' } })
        if (code == used)
            return true; // sonst löst die DAW damit eigene Befehle aus
    return false;
}

void Editor::readKeyboard()
{
    const auto focused = hasKeyboardFocus(true);
    const auto down = [&](int code) { return focused && juce::KeyPress::isKeyCurrentlyDown(code) ? 1.0f : 0.0f; };
    using K = juce::KeyPress;
    auto& s = processor_.simulation;
    s.setKey(zockwerk::Control::arrowx, down(K::rightKey) - down(K::leftKey));
    s.setKey(zockwerk::Control::arrowy, down(K::upKey) - down(K::downKey));
    s.setKey(zockwerk::Control::wasdx, down('D') - down('A'));
    s.setKey(zockwerk::Control::wasdy, down('W') - down('S'));
    s.setKey(zockwerk::Control::space, down(K::spaceKey));
}

void Editor::timerCallback()
{
    readKeyboard();
    play_.setButtonText(processor_.simulation.playing ? "Pause" : "Start");
    presets_.setText(processor_.presetName(), juce::dontSendNotification);

    const auto issues = processor_.issues();
    const auto pad = processor_.simulation.gamepadName();
    status_.setColour(juce::Label::textColourId, issues.isEmpty() ? juce::Colours::lightgrey : juce::Colours::orange);
    status_.setText(! issues.isEmpty() ? issues.joinIntoString(" | ")
                    : pad.isNotEmpty() ? pad
                                       : juce::String::fromUTF8("Kein Gamepad: Pfeiltasten, WASD, Leertaste"),
                    juce::dontSendNotification);

    const auto session = processor_.simulation.session();
    if (session != nullptr)
    {
        soundLoad_.update(session.get(), session->soundLoad());
        sceneLoad_.update(session.get(), session->sceneLoad());
    }
    repaint(sceneArea());
}

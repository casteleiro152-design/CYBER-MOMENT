#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CyberMomentsEngine.h"
#include "CyberLookAndFeel.h"

namespace cyber
{

class FloatingLyricsCanvas : public juce::Component
{
public:
    FloatingLyricsCanvas (CyberMomentsEngine& eng);

    void setFontScale (float scale) { fontScale = juce::jlimit (16.0f, 54.0f, scale); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    CyberMomentsEngine& engine;
    float fontScale = 30.0f;
};

class FloatingLyricsContent : public juce::Component, private juce::Timer
{
public:
    FloatingLyricsContent (CyberMomentsEngine& eng, juce::DocumentWindow& parentWin);
    ~FloatingLyricsContent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    CyberMomentsEngine& engine;
    juce::DocumentWindow& ownerWindow;
    CyberLookAndFeel lookAndFeel;

    juce::ToggleButton onTopToggle { "SIEMPRE VISIBLE" };
    juce::Slider fontSizeSlider;
    juce::Label  fontSizeLabel;
    FloatingLyricsCanvas canvas;
};

class FloatingLyricsWindow : public juce::DocumentWindow
{
public:
    FloatingLyricsWindow (CyberMomentsEngine& eng, std::function<void()> onClosedCallback);
    ~FloatingLyricsWindow() override = default;

    void closeButtonPressed() override;

private:
    std::function<void()> onClosed;
};

} // namespace cyber

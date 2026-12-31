#include "FloatingLyricsWindow.h"

namespace cyber
{

FloatingLyricsCanvas::FloatingLyricsCanvas (CyberMomentsEngine& eng)
    : engine (eng)
{
}

void FloatingLyricsCanvas::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (14.0f);
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b, 10.0f, 1.4f);

    auto words = engine.getWordsSnapshot();
    const int playingId = engine.activePlayingWordId.load();

    if (words.empty())
    {
        g.setColour (Palette::textMuted);
        g.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
        g.drawText ("SIN LETRA TODAVIA — CAPTURA Y PRESIONA TRANSCRIBE", b, juce::Justification::centred);
        return;
    }

    auto textArea = b.reduced (22.0f, 20.0f);
    juce::Font f (juce::FontOptions (fontScale).withStyle ("Bold"));
    g.setFont (f);

    float curX = textArea.getX();
    float curY = textArea.getY();
    const float lineH = fontScale * 1.65f;
    const float spaceW = fontScale * 0.45f;

    for (const auto& w : words)
    {
        float wordW = juce::jmax (36.0f, f.getStringWidthFloat (w.text) + 18.0f);
        if (curX + wordW > textArea.getRight())
        {
            curX = textArea.getX();
            curY += lineH;
        }
        if (curY + lineH > textArea.getBottom())
            break;

        auto pill = juce::Rectangle<float> (curX, curY, wordW, fontScale * 1.32f);
        bool isPlaying = (w.id == playingId);

        // Determine effect accent if word has FX
        juce::Colour fxCol = Palette::neonCyan;
        bool hasFx = false;
        for (int e = 0; e < kNumEffects; ++e)
        {
            if (w.fxStack[static_cast<size_t>(e)].enabled)
            {
                fxCol = getEffectColour (static_cast<EffectType>(e));
                hasFx = true;
                break;
            }
        }

        if (isPlaying)
        {
            // Bright Karaoke Neon Glow on the active word!
            g.setColour (Palette::neonCyan.withAlpha (0.32f));
            g.fillRoundedRectangle (pill.expanded (5.0f), 9.0f);
            g.setColour (Palette::neonCyan.withAlpha (0.85f));
            g.fillRoundedRectangle (pill, 7.0f);
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (pill, 7.0f, 2.2f);
            g.setColour (Palette::bgDark);
            g.drawText (w.text, pill, juce::Justification::centred);
        }
        else if (hasFx)
        {
            g.setColour (fxCol.withAlpha (0.20f));
            g.fillRoundedRectangle (pill, 6.0f);
            g.setColour (fxCol.withAlpha (0.75f));
            g.drawRoundedRectangle (pill, 6.0f, 1.4f);
            g.setColour (Palette::textPrimary);
            g.drawText (w.text, pill, juce::Justification::centred);
        }
        else
        {
            g.setColour (Palette::textPrimary.withAlpha (0.78f));
            g.drawText (w.text, pill, juce::Justification::centred);
        }

        curX += wordW + spaceW;
        if (w.lineBreakAfter)
        {
            curX = textArea.getX();
            curY += lineH;
        }
    }
}

FloatingLyricsContent::FloatingLyricsContent (CyberMomentsEngine& eng, juce::DocumentWindow& parentWin)
    : engine (eng), ownerWindow (parentWin), canvas (eng)
{
    setLookAndFeel (&lookAndFeel);

    onTopToggle.setToggleState (true, juce::dontSendNotification);
    onTopToggle.onClick = [this]
    {
        ownerWindow.setAlwaysOnTop (onTopToggle.getToggleState());
    };
    addAndMakeVisible (onTopToggle);

    fontSizeLabel.setText ("TAMANO TEXTO:", juce::dontSendNotification);
    fontSizeLabel.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    fontSizeLabel.setColour (juce::Label::textColourId, Palette::textMuted);
    addAndMakeVisible (fontSizeLabel);

    fontSizeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    fontSizeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 22);
    fontSizeSlider.setRange (16.0, 54.0, 1.0);
    fontSizeSlider.setValue (30.0, juce::dontSendNotification);
    fontSizeSlider.onValueChange = [this] { canvas.setFontScale (static_cast<float>(fontSizeSlider.getValue())); };
    addAndMakeVisible (fontSizeSlider);

    addAndMakeVisible (canvas);
    startTimerHz (30);
}

FloatingLyricsContent::~FloatingLyricsContent()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FloatingLyricsContent::timerCallback()
{
    canvas.repaint();
}

void FloatingLyricsContent::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bgDark);
}

void FloatingLyricsContent::resized()
{
    auto area = getLocalBounds();
    auto topBar = area.removeFromTop (44).reduced (14, 6);
    onTopToggle.setBounds (topBar.removeFromLeft (155));
    topBar.removeFromLeft (16);
    fontSizeLabel.setBounds (topBar.removeFromLeft (105));
    fontSizeSlider.setBounds (topBar.removeFromLeft (200));
    canvas.setBounds (area);
}

FloatingLyricsWindow::FloatingLyricsWindow (CyberMomentsEngine& eng, std::function<void()> onClosedCallback)
    : juce::DocumentWindow ("CYBER PAINTER MOMENTS — LETRA EN VIVO",
                            Palette::bgDark,
                            juce::DocumentWindow::allButtons),
      onClosed (std::move (onClosedCallback))
{
    setUsingNativeTitleBar (true);
    setResizable (true, true);
    setResizeLimits (480, 260, 1920, 1080);
    setAlwaysOnTop (true);
    setContentOwned (new FloatingLyricsContent (eng, *this), true);
    centreWithSize (860, 440);
    setVisible (true);
}

void FloatingLyricsWindow::closeButtonPressed()
{
    if (onClosed) onClosed();
}

} // namespace cyber

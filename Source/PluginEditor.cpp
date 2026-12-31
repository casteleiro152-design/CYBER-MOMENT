#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace cyber
{

// ==============================================================================
// StereoLedMeter
// ==============================================================================
void StereoLedMeter::setLevels (float leftLin, float rightLin)
{
    levelL = juce::jmax (leftLin, levelL * 0.84f);
    levelR = juce::jmax (rightLin, levelR * 0.84f);
    repaint();
}

void StereoLedMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);

    auto drawBar = [&] (juce::Rectangle<float> area, float lin)
    {
        float db = juce::Decibels::gainToDecibels (lin, -60.0f);
        float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const int numSegs = 18;
        float segW = (area.getWidth() - static_cast<float>(numSegs - 1) * 1.5f) / static_cast<float>(numSegs);

        for (int i = 0; i < numSegs; ++i)
        {
            float segNorm = static_cast<float>(i + 1) / static_cast<float>(numSegs);
            auto segRect = juce::Rectangle<float> (area.getX() + static_cast<float>(i) * (segW + 1.5f),
                                                   area.getY(), segW, area.getHeight());
            juce::Colour col = (segNorm < 0.6f) ? Palette::neonCyan
                             : (segNorm < 0.85f) ? Palette::neonPurple
                                                 : Palette::neonMagenta;
            g.setColour (norm >= segNorm ? col : col.withAlpha (0.14f));
            g.fillRoundedRectangle (segRect, 1.2f);
        }
    };

    auto inner = b.reduced (4.0f, 3.0f);
    float halfH = (inner.getHeight() - 2.0f) * 0.5f;
    drawBar (inner.withHeight (halfH), levelL);
    drawBar (inner.withY (inner.getY() + halfH + 2.0f).withHeight (halfH), levelR);
}

// ==============================================================================
// LyricsMomentsPanel
// ==============================================================================
LyricsMomentsPanel::LyricsMomentsPanel (CyberMomentsEngine& eng)
    : engine (eng)
{
    auto w = engine.getWordsSnapshot();
    if (! w.empty())
        selectedIds.push_back (w.front().id);
}

void LyricsMomentsPanel::selectWordIds (const std::vector<int>& ids)
{
    selectedIds = ids;
    if (onSelectionChanged) onSelectionChanged();
    repaint();
}

void LyricsMomentsPanel::selectAllWords()
{
    selectedIds.clear();
    for (const auto& w : engine.getWordsSnapshot())
        selectedIds.push_back (w.id);
    if (onSelectionChanged) onSelectionChanged();
    repaint();
}

void LyricsMomentsPanel::selectWordsWithFx()
{
    selectedIds.clear();
    for (const auto& w : engine.getWordsSnapshot())
        if (w.hasAnyEffect())
            selectedIds.push_back (w.id);
    if (onSelectionChanged) onSelectionChanged();
    repaint();
}

void LyricsMomentsPanel::clearSelection()
{
    selectedIds.clear();
    if (onSelectionChanged) onSelectionChanged();
    repaint();
}

void LyricsMomentsPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b, 8.0f, 1.3f);

    // Subtle header inside panel
    g.setColour (Palette::textMuted);
    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    g.drawText ("LETRA TRANSCRITA — CLIC O SHIFT+CLIC PARA SELECCIONAR PALABRAS",
                14, 8, getWidth() - 28, 18, juce::Justification::centredLeft);

    auto words = engine.getWordsSnapshot();
    const int playingId = engine.activePlayingWordId.load();
    hitRects.clear();

    if (words.empty())
    {
        g.setColour (Palette::textMuted.withAlpha (0.8f));
        g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
        g.drawText ("PRESIONA [CAPTURE] Y LUEGO [TRANSCRIBE]", b.reduced (20.0f), juce::Justification::centred);
        return;
    }

    auto area = b.reduced (16.0f, 34.0f);
    juce::Font wordFont (juce::FontOptions (21.0f).withStyle ("Bold"));
    g.setFont (wordFont);

    float curX = area.getX();
    float curY = area.getY() + 10.0f;
    const float pillH = 34.0f;
    const float lineH = 52.0f;
    const float gapX  = 8.0f;

    for (const auto& w : words)
    {
        float wWidth = juce::jmax (38.0f, wordFont.getStringWidthFloat (w.text) + 18.0f);
        if (curX + wWidth > area.getRight())
        {
            curX = area.getX();
            curY += lineH;
        }
        if (curY + pillH > area.getBottom())
            break;

        auto pill = juce::Rectangle<float> (curX, curY, wWidth, pillH);
        hitRects.push_back ({ w.id, pill });

        bool isSel = std::find (selectedIds.begin(), selectedIds.end(), w.id) != selectedIds.end();
        bool isPlaying = (w.id == playingId);
        bool matchesSearch = searchQuery.isNotEmpty() && w.text.toLowerCase().contains (searchQuery);

        // Gather active FX colors on this word
        std::vector<juce::Colour> fxCols;
        juce::String firstFxName;
        for (int e = 0; e < kNumEffects; ++e)
        {
            if (w.fxStack[static_cast<size_t>(e)].enabled)
            {
                auto et = static_cast<EffectType>(e);
                fxCols.push_back (getEffectColour (et));
                if (firstFxName.isEmpty())
                    firstFxName = getEffectDescriptor (et).name;
            }
        }

        if (isPlaying)
        {
            // Live word illumination during playback!
            g.setColour (Palette::neonCyan.withAlpha (0.35f));
            g.fillRoundedRectangle (pill.expanded (4.0f), 8.0f);
            g.setColour (Palette::neonCyan.withAlpha (0.90f));
            g.fillRoundedRectangle (pill, 6.0f);
        }
        else if (! fxCols.empty())
        {
            if (fxCols.size() == 1)
            {
                g.setColour (fxCols[0].withAlpha (isSel ? 0.42f : 0.24f));
                g.fillRoundedRectangle (pill, 6.0f);
            }
            else
            {
                juce::ColourGradient grad (fxCols.front().withAlpha (isSel ? 0.45f : 0.28f), pill.getX(), pill.getY(),
                                           fxCols.back().withAlpha (isSel ? 0.45f : 0.28f), pill.getRight(), pill.getY(), false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (pill, 6.0f);
            }

            // Tiny FX tag above word
            auto tagRect = juce::Rectangle<float> (pill.getX(), pill.getY() - 13.0f, juce::jmin (pill.getWidth() + 18.0f, 88.0f), 12.0f);
            g.setColour (fxCols.front().withAlpha (0.9f));
            g.fillRoundedRectangle (tagRect, 3.0f);
            g.setColour (Palette::bgDark);
            g.setFont (juce::Font (juce::FontOptions (8.5f).withStyle ("Bold")));
            juce::String tagTxt = firstFxName + (fxCols.size() > 1 ? (" +" + juce::String (static_cast<int>(fxCols.size()) - 1)) : "");
            g.drawText (tagTxt, tagRect, juce::Justification::centred, false);
            g.setFont (wordFont);
        }
        else if (isSel || matchesSearch)
        {
            g.setColour ((matchesSearch ? Palette::neonGold : Palette::neonBlue).withAlpha (0.28f));
            g.fillRoundedRectangle (pill, 6.0f);
        }

        // Border / Selection brackets
        if (isSel)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (pill, 6.0f, 2.0f);
        }
        else if (! fxCols.empty())
        {
            g.setColour (fxCols.front().withAlpha (0.8f));
            g.drawRoundedRectangle (pill, 6.0f, 1.3f);
        }
        else if (matchesSearch)
        {
            g.setColour (Palette::neonGold);
            g.drawRoundedRectangle (pill, 6.0f, 1.6f);
        }

        g.setColour (isPlaying ? Palette::bgDark : Palette::textPrimary);
        g.drawText (w.text, pill, juce::Justification::centred);

        curX += wWidth + gapX;
        if (w.lineBreakAfter)
        {
            curX = area.getX();
            curY += lineH;
        }
    }
}

void LyricsMomentsPanel::mouseDown (const juce::MouseEvent& e)
{
    int hitId = -1;
    for (const auto& hr : hitRects)
    {
        if (hr.bounds.contains (e.position))
        {
            hitId = hr.wordId;
            break;
        }
    }

    if (hitId < 0)
        return;

    auto words = engine.getWordsSnapshot();

    if (e.mods.isShiftDown() && lastClickedWordId >= 0)
    {
        int i1 = -1, i2 = -1;
        for (int i = 0; i < static_cast<int>(words.size()); ++i)
        {
            if (words[static_cast<size_t>(i)].id == lastClickedWordId) i1 = i;
            if (words[static_cast<size_t>(i)].id == hitId) i2 = i;
        }
        if (i1 >= 0 && i2 >= 0)
        {
            if (i1 > i2) std::swap (i1, i2);
            selectedIds.clear();
            for (int i = i1; i <= i2; ++i)
                selectedIds.push_back (words[static_cast<size_t>(i)].id);
        }
    }
    else if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        auto it = std::find (selectedIds.begin(), selectedIds.end(), hitId);
        if (it != selectedIds.end()) selectedIds.erase (it);
        else selectedIds.push_back (hitId);
        lastClickedWordId = hitId;
    }
    else
    {
        selectedIds.clear();
        selectedIds.push_back (hitId);
        lastClickedWordId = hitId;
    }

    // Jump playhead to start of clicked word for quick audition
    for (const auto& w : words)
        if (w.id == hitId)
            engine.setPlayheadNorm (w.startNorm);

    if (onSelectionChanged) onSelectionChanged();
    repaint();
}

// ==============================================================================
// EffectCardComponent
// ==============================================================================
EffectCardComponent::EffectCardComponent (EffectSlot slot,
                                          std::function<void(const EffectSlot&)> onChanged,
                                          std::function<void(EffectType)> onRemove)
    : currentSlot (slot), changeCb (std::move (onChanged)), removeCb (std::move (onRemove))
{
    const auto& desc = getEffectDescriptor (slot.type);
    auto col = getEffectColour (slot.type);

    addAndMakeVisible (closeBtn);
    closeBtn.onClick = [this] { if (removeCb) removeCb (currentSlot.type); };

    modeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionA, 1);
    modeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionB, 2);
    modeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionC, 3);
    modeBox.setSelectedId (juce::jlimit (1, 3, slot.mode + 1), juce::dontSendNotification);
    modeBox.onChange = [this] { notifyChange(); };
    addAndMakeVisible (modeBox);

    keyBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    keyBox.setSelectedId (juce::jlimit (1, 12, slot.keyRoot + 1), juce::dontSendNotification);
    keyBox.onChange = [this] { notifyChange(); };
    keyBox.setVisible (slot.type == EffectType::Harmony);
    addAndMakeVisible (keyBox);

    auto initKnob = [this, col] (juce::Slider& s, juce::Label& l, const char* title, double mn, double mx, double val)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (mn, mx, 0.01);
        s.setValue (val, juce::dontSendNotification);
        s.setColour (juce::Slider::rotarySliderFillColourId, col);
        s.onValueChange = [this] { notifyChange(); };
        addAndMakeVisible (s);

        l.setText (title, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
        l.setColour (juce::Label::textColourId, Palette::textMuted);
        addAndMakeVisible (l);
    };

    initKnob (p1Slider,  p1Lbl,  desc.param1Name, 0.0, 1.0, slot.param1);
    initKnob (p2Slider,  p2Lbl,  desc.param2Name, 0.0, 1.0, slot.param2);
    initKnob (mixSlider, mixLbl, "AMOUNT",        0.0, 1.0, slot.mix);
    initKnob (lvlSlider, lvlLbl, "LEVEL",       -18.0, 12.0, slot.levelDb);
}

void EffectCardComponent::notifyChange()
{
    currentSlot.param1  = static_cast<float>(p1Slider.getValue());
    currentSlot.param2  = static_cast<float>(p2Slider.getValue());
    currentSlot.mix     = static_cast<float>(mixSlider.getValue());
    currentSlot.levelDb = static_cast<float>(lvlSlider.getValue());
    currentSlot.mode    = juce::jmax (0, modeBox.getSelectedId() - 1);
    currentSlot.keyRoot = juce::jmax (0, keyBox.getSelectedId() - 1);
    if (changeCb) changeCb (currentSlot);
}

void EffectCardComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    auto col = getEffectColour (currentSlot.type);
    const auto& desc = getEffectDescriptor (currentSlot.type);

    g.setColour (col.withAlpha (0.10f));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (col.withAlpha (0.80f));
    g.drawRoundedRectangle (b, 8.0f, 1.4f);

    // Top bar
    auto hdr = b.withHeight (26.0f);
    g.setColour (col.withAlpha (0.20f));
    g.fillRoundedRectangle (hdr, 7.0f);

    g.setColour (col.brighter (0.2f));
    g.setFont (juce::Font (juce::FontOptions (12.5f).withStyle ("Bold")));
    g.drawText (desc.name, hdr.reduced (10.0f, 0.0f), juce::Justification::centredLeft);
}

void EffectCardComponent::resized()
{
    auto area = getLocalBounds().reduced (6);
    auto top = area.removeFromTop (22);
    closeBtn.setBounds (top.removeFromRight (24));
    if (keyBox.isVisible())
    {
        top.removeFromRight (4);
        keyBox.setBounds (top.removeFromRight (52));
    }
    top.removeFromRight (4);
    modeBox.setBounds (top.removeFromRight (115));

    area.removeFromTop (4);
    int w = area.getWidth() / 4;
    auto lay = [&] (int idx, juce::Slider& s, juce::Label& l)
    {
        auto c = juce::Rectangle<int> (area.getX() + idx * w, area.getY(), w, area.getHeight());
        l.setBounds (c.removeFromBottom (16));
        s.setBounds (c.reduced (4, 1));
    };
    lay (0, p1Slider, p1Lbl);
    lay (1, p2Slider, p2Lbl);
    lay (2, mixSlider, mixLbl);
    lay (3, lvlSlider, lvlLbl);
}

// ==============================================================================
// MomentsWaveformStrip
// ==============================================================================
MomentsWaveformStrip::MomentsWaveformStrip (CyberMomentsEngine& eng)
    : engine (eng)
{
}

float MomentsWaveformStrip::xToNorm (float x) const
{
    return juce::jlimit (0.0f, 1.0f, (x - 8.0f) / static_cast<float>(juce::jmax (1, getWidth() - 16)));
}

float MomentsWaveformStrip::normToX (float norm) const
{
    return 8.0f + juce::jlimit (0.0f, 1.0f, norm) * static_cast<float>(juce::jmax (1, getWidth() - 16));
}

float MomentsWaveformStrip::yToDb (float y) const
{
    float top = 8.0f, bot = static_cast<float>(getHeight()) - 8.0f;
    float norm = 1.0f - juce::jlimit (0.0f, 1.0f, (y - top) / juce::jmax (1.0f, bot - top));
    return -24.0f + norm * 36.0f;
}

float MomentsWaveformStrip::dbToY (float db) const
{
    float top = 8.0f, bot = static_cast<float>(getHeight()) - 8.0f;
    float norm = juce::jlimit (0.0f, 1.0f, (db + 24.0f) / 36.0f);
    return bot - norm * (bot - top);
}

void MomentsWaveformStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 8.0f);

    float midY = b.getCentreY();
    float amp = b.getHeight() * 0.42f;

    // Draw waveform
    if (engine.getCapturedLengthSamples() > 0)
    {
        int numPts = juce::jlimit (64, 640, getWidth() - 16);
        engine.copyWaveformOverview (minL, maxL, minR, maxR, numPts);
        for (int i = 0; i < numPts; ++i)
        {
            float x = 8.0f + (static_cast<float>(i) / static_cast<float>(numPts)) * static_cast<float>(getWidth() - 16);
            float hi = juce::jmax (maxL[static_cast<size_t>(i)], maxR[static_cast<size_t>(i)]);
            float lo = juce::jmin (minL[static_cast<size_t>(i)], minR[static_cast<size_t>(i)]);
            g.setColour (juce::Colour (0xFF5D7BA6).withAlpha (0.78f));
            g.drawVerticalLine (static_cast<int>(x), midY - hi * amp, midY - lo * amp + 1.0f);
        }
    }
    else
    {
        g.setColour (Palette::textMuted.withAlpha (0.5f));
        g.drawHorizontalLine (static_cast<int>(midY), 10.0f, b.getRight() - 10.0f);
    }

    // Highlight selected word range + two vertical draggable handles
    auto words = engine.getWordsSnapshot();
    float selMin = 1.0f, selMax = 0.0f;
    bool hasSelRange = false;
    for (const auto& w : words)
    {
        if (std::find (selectedIds.begin(), selectedIds.end(), w.id) != selectedIds.end())
        {
            selMin = juce::jmin (selMin, w.startNorm);
            selMax = juce::jmax (selMax, w.endNorm);
            hasSelRange = true;
        }
    }

    if (hasSelRange && selMax > selMin)
    {
        float x1 = normToX (selMin);
        float x2 = normToX (selMax);
        g.setColour (Palette::neonGold.withAlpha (0.20f));
        g.fillRect (x1, b.getY() + 2.0f, x2 - x1, b.getHeight() - 4.0f);

        g.setColour (Palette::neonGold);
        g.drawVerticalLine (static_cast<int>(x1), b.getY() + 2.0f, b.getBottom() - 2.0f);
        g.drawVerticalLine (static_cast<int>(x2), b.getY() + 2.0f, b.getBottom() - 2.0f);
        g.fillEllipse (x1 - 5.0f, b.getY() + 3.0f, 10.0f, 10.0f);
        g.fillEllipse (x2 - 5.0f, b.getY() + 3.0f, 10.0f, 10.0f);
    }

    // Volume automation curve
    auto volNodes = engine.getVolumeNodesSnapshot();
    if (! volNodes.empty())
    {
        juce::Path vp;
        for (int i = 0; i <= 100; ++i)
        {
            float t = static_cast<float>(i) / 100.0f;
            float px = normToX (t);
            float py = dbToY (CyberMomentsEngine::evaluateVolumeDb (volNodes, t));
            if (i == 0) vp.startNewSubPath (px, py);
            else        vp.lineTo (px, py);
        }
        g.setColour (Palette::neonCyan.withAlpha (volEditMode ? 0.95f : 0.55f));
        g.strokePath (vp, juce::PathStrokeType (volEditMode ? 2.4f : 1.5f));

        for (const auto& n : volNodes)
        {
            float nx = normToX (n.timeNorm);
            float ny = dbToY (n.gainDb);
            float r = volEditMode ? 5.0f : 3.0f;
            g.setColour (Palette::bgDark);
            g.fillEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f);
            g.setColour (volEditMode ? juce::Colours::white : Palette::neonCyan);
            g.drawEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f, 1.6f);
        }
    }

    // Playhead
    float phX = normToX (engine.getPlayheadNorm());
    g.setColour (juce::Colours::white);
    g.drawVerticalLine (static_cast<int>(phX), b.getY() + 2.0f, b.getBottom() - 2.0f);

    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.3f);
}

void MomentsWaveformStrip::mouseDown (const juce::MouseEvent& e)
{
    float normX = xToNorm (e.position.x);

    if (volEditMode)
    {
        workingVolNodes = engine.getVolumeNodesSnapshot();
        int hit = -1;
        for (size_t i = 0; i < workingVolNodes.size(); ++i)
        {
            float nx = normToX (workingVolNodes[i].timeNorm);
            float ny = dbToY (workingVolNodes[i].gainDb);
            if (e.position.getDistanceFrom ({ nx, ny }) <= 12.0f) { hit = static_cast<int>(i); break; }
        }
        if (e.mods.isRightButtonDown())
        {
            if (hit > 0 && hit < static_cast<int>(workingVolNodes.size()) - 1)
            {
                workingVolNodes.erase (workingVolNodes.begin() + hit);
                engine.setVolumeNodes (workingVolNodes);
                repaint();
            }
            return;
        }
        if (hit >= 0) draggingVolNodeIdx = hit;
        else
        {
            VolumeNode n { normX, yToDb (e.position.y) };
            workingVolNodes.push_back (n);
            std::sort (workingVolNodes.begin(), workingVolNodes.end(),
                       [] (const VolumeNode& a, const VolumeNode& b) { return a.timeNorm < b.timeNorm; });
            engine.setVolumeNodes (workingVolNodes);
            for (size_t i = 0; i < workingVolNodes.size(); ++i)
                if (std::abs (workingVolNodes[i].timeNorm - n.timeNorm) < 1e-4f)
                    draggingVolNodeIdx = static_cast<int>(i);
            repaint();
        }
        return;
    }

    // Check if dragging left or right handle of selected word
    if (selectedIds.size() == 1)
    {
        auto words = engine.getWordsSnapshot();
        for (const auto& w : words)
        {
            if (w.id == selectedIds.front())
            {
                float x1 = normToX (w.startNorm);
                float x2 = normToX (w.endNorm);
                if (std::abs (e.position.x - x1) < 10.0f) { draggingHandle = 1; handleWordId = w.id; return; }
                if (std::abs (e.position.x - x2) < 10.0f) { draggingHandle = 2; handleWordId = w.id; return; }
            }
        }
    }

    engine.setPlayheadNorm (normX);
    repaint();
}

void MomentsWaveformStrip::mouseDrag (const juce::MouseEvent& e)
{
    float normX = xToNorm (e.position.x);

    if (draggingVolNodeIdx >= 0 && draggingVolNodeIdx < static_cast<int>(workingVolNodes.size()))
    {
        if (draggingVolNodeIdx == 0) workingVolNodes[0].timeNorm = 0.0f;
        else if (draggingVolNodeIdx == static_cast<int>(workingVolNodes.size()) - 1) workingVolNodes.back().timeNorm = 1.0f;
        else workingVolNodes[static_cast<size_t>(draggingVolNodeIdx)].timeNorm = juce::jlimit (0.01f, 0.99f, normX);

        workingVolNodes[static_cast<size_t>(draggingVolNodeIdx)].gainDb = yToDb (e.position.y);
        engine.setVolumeNodes (workingVolNodes);
        repaint();
        return;
    }

    if (draggingHandle > 0 && handleWordId >= 0)
    {
        auto words = engine.getWordsSnapshot();
        for (const auto& w : words)
        {
            if (w.id == handleWordId)
            {
                if (draggingHandle == 1) engine.updateWordTiming (handleWordId, normX, w.endNorm);
                else                     engine.updateWordTiming (handleWordId, w.startNorm, normX);
                repaint();
                return;
            }
        }
    }

    engine.setPlayheadNorm (normX);
    repaint();
}

void MomentsWaveformStrip::mouseUp (const juce::MouseEvent&)
{
    draggingHandle = 0;
    handleWordId = -1;
    draggingVolNodeIdx = -1;
}

// ==============================================================================
// DragExportButton
// ==============================================================================
DragExportButton::DragExportButton (const juce::String& labelText, bool fxOnlyMode)
    : text (labelText), fxOnly (fxOnlyMode)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragExportButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    auto accent = fxOnly ? Palette::neonPurple : Palette::neonCyan;
    g.setColour (hovered ? accent.withAlpha (0.24f) : Palette::bgPanel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (hovered ? accent : accent.withAlpha (0.65f));
    g.drawRoundedRectangle (b, 6.0f, 1.4f);

    g.setColour (Palette::textPrimary);
    g.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    g.drawText (text, b, juce::Justification::centred);
}

void DragExportButton::mouseDown (const juce::MouseEvent& e)
{
    dragStartPos = e.getPosition();
    dragStarted = false;
}

void DragExportButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragStarted && e.getPosition().getDistanceFrom (dragStartPos) > 6)
    {
        dragStarted = true;
        if (onRequestRender)
        {
            auto wavFile = onRequestRender (fxOnly);
            if (wavFile.existsAsFile())
            {
                juce::StringArray files;
                files.add (wavFile.getFullPathName());
                juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);
            }
        }
    }
}

} // namespace cyber

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
CyberMomentsAudioProcessorEditor::CyberMomentsAudioProcessorEditor (CyberMomentsAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      lyricsPanel (p.getEngine()),
      waveStrip (p.getEngine())
{
    setLookAndFeel (&lookAndFeel);



    workingStack = cyber::CyberMomentsEngine::createDefaultEffectStack();
    clipboardStack = workingStack;

    // Top bar
    findWordsBox.setTextToShowWhenEmpty ("Find words...", cyber::Palette::textMuted);
    findWordsBox.onTextChange = [this] { lyricsPanel.setSearchFilter (findWordsBox.getText()); };
    addAndMakeVisible (findWordsBox);

    selectMenuBox.addItem ("SELECT...", 1);
    selectMenuBox.addItem ("Seleccionar todas", 2);
    selectMenuBox.addItem ("Solo con efectos", 3);
    selectMenuBox.addItem ("Limpiar seleccion", 4);
    selectMenuBox.setSelectedId (1, juce::dontSendNotification);
    selectMenuBox.onChange = [this]
    {
        int id = selectMenuBox.getSelectedId();
        if (id == 2)      lyricsPanel.selectAllWords();
        else if (id == 3) lyricsPanel.selectWordsWithFx();
        else if (id == 4) lyricsPanel.clearSelection();
        selectMenuBox.setSelectedId (1, juce::dontSendNotification);
    };
    addAndMakeVisible (selectMenuBox);

    addAndMakeVisible (muteDryToggle);
    muteDryAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processorRef.getAPVTS(), "muteDry", muteDryToggle);

    langBox.addItemList ({ "AUTO", "ES", "EN" }, 1);
    langBox.setSelectedId (1, juce::dontSendNotification);
    langBox.onChange = [this]
    {
        int id = langBox.getSelectedId();
        processorRef.getTranscriber().setLanguageCode (id == 2 ? "es" : (id == 3 ? "en" : "auto"));
    };
    addAndMakeVisible (langBox);

    addAndMakeVisible (loadModelBtn);
    loadModelBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Seleccionar modelo Whisper (.bin)",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.bin");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f.existsAsFile())
                                          processorRef.getTranscriber().setModelFile (f);
                                  });
    };

    transcribeBtn.setColour (juce::TextButton::buttonColourId, cyber::Palette::neonBlue.withAlpha (0.35f));
    addAndMakeVisible (transcribeBtn);
    transcribeBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        auto& tr  = processorRef.getTranscriber();

        if (eng.getCapturedLengthSamples() <= 0)
        {
            statusLabel.setText ("PRIMERO CAPTURA AUDIO CON [CAPTURE]", juce::dontSendNotification);
            return;
        }

        if (! tr.hasValidModel())
        {
            // Fallback to automatic energy-based word segmentation
            eng.autoSegmentWordsByEnergy();
            lyricsPanel.selectAllWords();
            statusLabel.setText ("AUTO-CORTE APLICADO (CARGA ggml-tiny.bin EN [MODELO IA] PARA TEXTO REAL)", juce::dontSendNotification);
            return;
        }

        std::vector<float> mono;
        double sr = 44100.0;
        eng.copyCaptureBufferMono (mono, sr);
        tr.startTranscription (mono, sr, [this] (std::vector<cyber::WordMoment> newWords, juce::String msg)
        {
            if (! newWords.empty())
            {
                processorRef.getEngine().setWords (newWords);
                lyricsPanel.selectWordIds ({ newWords.front().id });
            }
            statusLabel.setText (msg, juce::dontSendNotification);
        });
    };

    floatLyricsBtn.setColour (juce::TextButton::buttonColourId, cyber::Palette::neonPurple.withAlpha (0.35f));
    addAndMakeVisible (floatLyricsBtn);
    floatLyricsBtn.onClick = [this] { toggleFloatingLyricsWindow(); };

    removeAllBtn.setColour (juce::TextButton::buttonColourId, cyber::Palette::neonMagenta.withAlpha (0.28f));
    addAndMakeVisible (removeAllBtn);
    removeAllBtn.onClick = [this]
    {
        processorRef.getEngine().removeAllEffects();
        loadWorkingStackFromSelection();
        lyricsPanel.repaint();
    };

    addAndMakeVisible (meterIn);
    addAndMakeVisible (meterOut);

    auto initGainKnob = [this] (juce::Slider& s, juce::Colour col)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::rotarySliderFillColourId, col);
        addAndMakeVisible (s);
    };
    initGainKnob (inGainSlider, cyber::Palette::neonCyan);
    initGainKnob (outGainSlider, cyber::Palette::neonPurple);
    inGainAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), "inGain", inGainSlider);
    outGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), "outGain", outGainSlider);

    // Status & Presets bar
    statusLabel.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    statusLabel.setColour (juce::Label::textColourId, cyber::Palette::neonCyan);
    addAndMakeVisible (statusLabel);

    auto& pm = processorRef.getPresetManager();
    for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
        presetBox.addItem (pm.getFactoryPresetName (i), i + 1);
    presetBox.setSelectedId (1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
        {
            workingStack = processorRef.getPresetManager().getPresetStack (idx);
            processorRef.getEngine().setLiveStack (workingStack);
            updateFxToggleButtons();
            rebuildEffectCards();
        }
    };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (savePresetBtn);
    addAndMakeVisible (loadPresetBtn);

    savePresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Guardar Proyecto CYBER PAINTER MOMENTS",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.xml");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f != juce::File())
                                          processorRef.getPresetManager().savePresetToFile (f.withFileExtension (".xml"));
                                  });
    };
    loadPresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Cargar Proyecto CYBER PAINTER MOMENTS",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.xml");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f.existsAsFile())
                                      {
                                          processorRef.getPresetManager().loadPresetFromFile (f);
                                          loadWorkingStackFromSelection();
                                          lyricsPanel.repaint();
                                      }
                                  });
    };

    // Left: Lyrics Panel
    addAndMakeVisible (lyricsPanel);
    lyricsPanel.onSelectionChanged = [this]
    {
        waveStrip.setSelectedWordIds (lyricsPanel.getSelectedWordIds());
        loadWorkingStackFromSelection();
    };

    // Center-Right: 14 Effect Toggle Buttons
    for (int i = 0; i < cyber::kNumEffects; ++i)
    {
        auto fx = static_cast<cyber::EffectType>(i);
        const auto& desc = cyber::getEffectDescriptor (fx);
        auto btn = std::make_unique<juce::TextButton> (desc.name);
        btn->setClickingTogglesState (true);
        btn->setColour (juce::TextButton::buttonOnColourId, cyber::getEffectColour (fx).withAlpha (0.45f));
        btn->onClick = [this, i]
        {
            workingStack[static_cast<size_t>(i)].enabled = fxToggleButtons[static_cast<size_t>(i)]->getToggleState();
            processorRef.getEngine().setLiveStack (workingStack);
            rebuildEffectCards();
        };
        addAndMakeVisible (*btn);
        fxToggleButtons.push_back (std::move (btn));
    }

    // Right: Scrollable Cards Viewport
    cardsViewport.setViewedComponent (&cardsContainer, false);
    cardsViewport.setScrollBarsShown (true, false);
    addAndMakeVisible (cardsViewport);

    applyBtn.setColour (juce::TextButton::buttonColourId, cyber::Palette::neonCyan.withAlpha (0.30f));
    removeBtn.setColour (juce::TextButton::buttonColourId, cyber::Palette::neonMagenta.withAlpha (0.28f));
    for (auto* b : { &applyBtn, &copyBtn, &pasteBtn, &removeBtn })
        addAndMakeVisible (*b);

    applyBtn.onClick = [this]
    {
        auto ids = lyricsPanel.getSelectedWordIds();
        if (! ids.empty())
        {
            processorRef.getEngine().applyEffectStackToWords (ids, workingStack);
            lyricsPanel.repaint();
        }
    };
    copyBtn.onClick = [this]
    {
        clipboardStack = workingStack;
        hasClipboard = true;
    };
    pasteBtn.onClick = [this]
    {
        if (hasClipboard)
        {
            workingStack = clipboardStack;
            auto ids = lyricsPanel.getSelectedWordIds();
            if (! ids.empty())
                processorRef.getEngine().applyEffectStackToWords (ids, workingStack);
            updateFxToggleButtons();
            rebuildEffectCards();
            lyricsPanel.repaint();
        }
    };
    removeBtn.onClick = [this]
    {
        auto ids = lyricsPanel.getSelectedWordIds();
        if (! ids.empty())
        {
            processorRef.getEngine().removeEffectsFromWords (ids);
            loadWorkingStackFromSelection();
            lyricsPanel.repaint();
        }
    };

    // Bottom Waveform + Transport
    addAndMakeVisible (waveStrip);
    volModeBtn.setClickingTogglesState (true);
    volModeBtn.onClick = [this] { waveStrip.setVolumeEditMode (volModeBtn.getToggleState()); };
    addAndMakeVisible (volModeBtn);

    captureBtn.setColour (juce::TextButton::buttonOnColourId, cyber::Palette::neonMagenta.withAlpha (0.55f));
    playBtn.setColour    (juce::TextButton::buttonOnColourId, cyber::Palette::neonCyan.withAlpha (0.45f));
    liveBtn.setColour    (juce::TextButton::buttonOnColourId, cyber::Palette::neonPurple.withAlpha (0.45f));
    for (auto* b : { &captureBtn, &newTakeBtn, &playBtn, &liveBtn })
        addAndMakeVisible (*b);

    captureBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        eng.setTransportMode (eng.getTransportMode() == cyber::TransportMode::Capture ? cyber::TransportMode::Idle : cyber::TransportMode::Capture);
        updateTransportButtons();
    };
    newTakeBtn.onClick = [this]
    {
        processorRef.getEngine().startNewTake();
        updateTransportButtons();
    };
    playBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        eng.setTransportMode (eng.getTransportMode() == cyber::TransportMode::Play ? cyber::TransportMode::Idle : cyber::TransportMode::Play);
        updateTransportButtons();
    };
    liveBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        eng.setTransportMode (eng.getTransportMode() == cyber::TransportMode::Live ? cyber::TransportMode::Idle : cyber::TransportMode::Live);
        updateTransportButtons();
    };

    addAndMakeVisible (dragToDawBtn);
    addAndMakeVisible (dragFxBtn);
    auto renderCb = [this] (bool fxOnly)
    {
        float sm = processorRef.getAPVTS().getRawParameterValue ("smoothMs")->load();
        float og = processorRef.getAPVTS().getRawParameterValue ("outGain")->load();
        return processorRef.getEngine().renderToTempWav (fxOnly, sm, processorRef.getLastKnownBpm(), og);
    };
    dragToDawBtn.onRequestRender = renderCb;
    dragFxBtn.onRequestRender    = renderCb;

    bufferInfoLabel.setJustificationType (juce::Justification::centredRight);
    bufferInfoLabel.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    bufferInfoLabel.setColour (juce::Label::textColourId, cyber::Palette::textMuted);
    addAndMakeVisible (bufferInfoLabel);

    loadWorkingStackFromSelection();

    // Wide, comfortable window for REAPER + resizable
    // (Must be called AFTER all child components including fxToggleButtons are created!)
    setResizable (true, true);
    setResizeLimits (1100, 660, 1920, 1150);
    setSize (1320, 780);

    startTimerHz (30);
}

CyberMomentsAudioProcessorEditor::~CyberMomentsAudioProcessorEditor()
{
    stopTimer();
    floatingWindow.reset();
    setLookAndFeel (nullptr);
}

void CyberMomentsAudioProcessorEditor::toggleFloatingLyricsWindow()
{
    if (floatingWindow != nullptr)
    {
        floatingWindow.reset();
        floatLyricsBtn.setToggleState (false, juce::dontSendNotification);
    }
    else
    {
        floatingWindow = std::make_unique<cyber::FloatingLyricsWindow> (processorRef.getEngine(), [this]
        {
            floatingWindow.reset();
            floatLyricsBtn.setToggleState (false, juce::dontSendNotification);
        });
        floatLyricsBtn.setToggleState (true, juce::dontSendNotification);
    }
}

void CyberMomentsAudioProcessorEditor::loadWorkingStackFromSelection()
{
    auto ids = lyricsPanel.getSelectedWordIds();
    auto words = processorRef.getEngine().getWordsSnapshot();
    bool loaded = false;

    if (! ids.empty())
    {
        for (const auto& w : words)
        {
            if (w.id == ids.front())
            {
                workingStack = w.fxStack;
                loaded = true;
                break;
            }
        }
    }
    if (! loaded)
        workingStack = cyber::CyberMomentsEngine::createDefaultEffectStack();

    processorRef.getEngine().setLiveStack (workingStack);
    updateFxToggleButtons();
    rebuildEffectCards();
}

void CyberMomentsAudioProcessorEditor::updateFxToggleButtons()
{
    for (int i = 0; i < cyber::kNumEffects; ++i)
        fxToggleButtons[static_cast<size_t>(i)]->setToggleState (workingStack[static_cast<size_t>(i)].enabled,
                                                                juce::dontSendNotification);
}

void CyberMomentsAudioProcessorEditor::rebuildEffectCards()
{
    cardsContainer.removeAllChildren();
    activeCards.clear();

    int cardW = juce::jmax (260, cardsViewport.getWidth() - 18);
    int y = 4;
    const int cardH = 114;

    for (int i = 0; i < cyber::kNumEffects; ++i)
    {
        if (workingStack[static_cast<size_t>(i)].enabled)
        {
            auto card = std::make_unique<cyber::EffectCardComponent> (
                workingStack[static_cast<size_t>(i)],
                [this] (const cyber::EffectSlot& updated)
                {
                    workingStack[static_cast<size_t>(updated.type)] = updated;
                    processorRef.getEngine().setLiveStack (workingStack);
                    auto ids = lyricsPanel.getSelectedWordIds();
                    if (! ids.empty())
                        processorRef.getEngine().applyEffectStackToWords (ids, workingStack);
                },
                [this] (cyber::EffectType toRemove)
                {
                    workingStack[static_cast<size_t>(toRemove)].enabled = false;
                    updateFxToggleButtons();
                    rebuildEffectCards();
                });
            card->setBounds (2, y, cardW, cardH);
            cardsContainer.addAndMakeVisible (*card);
            activeCards.push_back (std::move (card));
            y += cardH + 6;
        }
    }

    cardsContainer.setSize (cardW + 4, juce::jmax (cardsViewport.getHeight(), y + 10));
}

void CyberMomentsAudioProcessorEditor::updateTransportButtons()
{
    auto m = processorRef.getEngine().getTransportMode();
    captureBtn.setToggleState (m == cyber::TransportMode::Capture, juce::dontSendNotification);
    playBtn.setToggleState    (m == cyber::TransportMode::Play,    juce::dontSendNotification);
    liveBtn.setToggleState    (m == cyber::TransportMode::Live,    juce::dontSendNotification);
}

void CyberMomentsAudioProcessorEditor::timerCallback()
{
    auto& eng = processorRef.getEngine();
    meterIn.setLevels  (eng.inputPeakL.load(), eng.inputPeakR.load());
    meterOut.setLevels (eng.outputPeakL.load(), eng.outputPeakR.load());

    statusLabel.setText (processorRef.getTranscriber().getStatusText(), juce::dontSendNotification);
    bufferInfoLabel.setText ("BUF: " + juce::String (eng.getCapturedSeconds(), 1) + "s  •  "
                             + juce::String (processorRef.getLastKnownBpm(), 1) + " BPM",
                             juce::dontSendNotification);

    updateTransportButtons();
    lyricsPanel.repaint();
    waveStrip.repaint();
}

void CyberMomentsAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cyber::Palette::bgDark);

    // Header bar background
    auto hdr = juce::Rectangle<float> (10.0f, 10.0f, static_cast<float>(getWidth()) - 20.0f, 58.0f);
    g.setColour (cyber::Palette::bgPanel);
    g.fillRoundedRectangle (hdr, 8.0f);
    g.setColour (cyber::Palette::borderMetal);
    g.drawRoundedRectangle (hdr, 8.0f, 1.2f);

    juce::ColourGradient grad (cyber::Palette::neonCyan, 20.0f, 18.0f,
                               cyber::Palette::neonPurple, 215.0f, 18.0f, false);
    g.setGradientFill (grad);
    g.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
    g.drawText ("CYBER PAINTER", 20, 14, 190, 24, juce::Justification::centredLeft);

    g.setColour (cyber::Palette::neonMagenta);
    g.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    g.drawText ("MOMENTS  •  WHISPER IA", 21, 39, 190, 16, juce::Justification::centredLeft);
}

void CyberMomentsAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    // 1. Top Header (58 px)
    auto header = area.removeFromTop (58).reduced (8, 10);
    header.removeFromLeft (206); // Title space

    findWordsBox.setBounds  (header.removeFromLeft (145).reduced (2));
    selectMenuBox.setBounds (header.removeFromLeft (95).reduced (2));
    muteDryToggle.setBounds (header.removeFromLeft (94).reduced (2));
    header.removeFromLeft (6);
    langBox.setBounds        (header.removeFromLeft (66).reduced (2));
    loadModelBtn.setBounds   (header.removeFromLeft (86).reduced (2));
    transcribeBtn.setBounds  (header.removeFromLeft (96).reduced (2));
    floatLyricsBtn.setBounds (header.removeFromLeft (112).reduced (2));
    removeAllBtn.setBounds   (header.removeFromLeft (88).reduced (2));

    auto io = header.removeFromRight (250);
    outGainSlider.setBounds (io.removeFromRight (38));
    inGainSlider.setBounds  (io.removeFromRight (38));
    auto mArea = io.reduced (4, 0);
    meterIn.setBounds  (mArea.removeFromTop (mArea.getHeight() / 2).reduced (1));
    meterOut.setBounds (mArea.reduced (1));

    area.removeFromTop (6);

    // 2. Status & Preset Strip (28 px)
    auto statusRow = area.removeFromTop (28);
    loadPresetBtn.setBounds (statusRow.removeFromRight (52).reduced (2));
    savePresetBtn.setBounds (statusRow.removeFromRight (52).reduced (2));
    presetBox.setBounds     (statusRow.removeFromRight (240).reduced (2));
    statusLabel.setBounds   (statusRow.reduced (4, 0));

    area.removeFromTop (6);

    // 3. Bottom Transport Bar (38 px)
    auto transport = area.removeFromBottom (38);
    captureBtn.setBounds   (transport.removeFromLeft (92).reduced (2));
    newTakeBtn.setBounds   (transport.removeFromLeft (88).reduced (2));
    playBtn.setBounds      (transport.removeFromLeft (84).reduced (2));
    liveBtn.setBounds      (transport.removeFromLeft (78).reduced (2));
    volModeBtn.setBounds   (transport.removeFromLeft (94).reduced (2));
    transport.removeFromLeft (12);
    dragToDawBtn.setBounds (transport.removeFromLeft (120).reduced (2));
    dragFxBtn.setBounds    (transport.removeFromLeft (120).reduced (2));
    bufferInfoLabel.setBounds (transport.reduced (4, 0));

    area.removeFromBottom (6);

    // 4. Bottom Waveform Strip (106 px)
    waveStrip.setBounds (area.removeFromBottom (106));
    area.removeFromBottom (8);

    // 5. Main Split: Left Lyrics (50%) | Center 14 FX Toggles (126 px) | Right Active FX Cards (rest)
    auto leftLyrics = area.removeFromLeft (area.getWidth() / 2);
    lyricsPanel.setBounds (leftLyrics);

    area.removeFromLeft (8);
    auto rightPanel = area;

    auto bottomActions = rightPanel.removeFromBottom (36);
    applyBtn.setBounds  (bottomActions.removeFromLeft (120).reduced (2));
    removeBtn.setBounds (bottomActions.removeFromRight (88).reduced (2));
    pasteBtn.setBounds  (bottomActions.removeFromRight (78).reduced (2));
    copyBtn.setBounds   (bottomActions.removeFromRight (78).reduced (2));

    rightPanel.removeFromBottom (6);

    auto fxCol = rightPanel.removeFromLeft (118);
    int btnH = juce::jmax (22, fxCol.getHeight() / cyber::kNumEffects);
    for (int i = 0; i < static_cast<int>(fxToggleButtons.size()); ++i)
        if (fxToggleButtons[static_cast<size_t>(i)] != nullptr)
            fxToggleButtons[static_cast<size_t>(i)]->setBounds (fxCol.getX(), fxCol.getY() + i * btnH, fxCol.getWidth(), btnH - 2);

    rightPanel.removeFromLeft (8);
    cardsViewport.setBounds (rightPanel);
    rebuildEffectCards();
}

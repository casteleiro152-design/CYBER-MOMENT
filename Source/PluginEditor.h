#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "CyberLookAndFeel.h"
#include "FloatingLyricsWindow.h"

namespace cyber
{

class StereoLedMeter : public juce::Component
{
public:
    void setLevels (float leftLin, float rightLin);
    void paint (juce::Graphics& g) override;

private:
    float levelL = 0.0f;
    float levelR = 0.0f;
};

// ==============================================================================
// Interactive Word-by-Word Lyrics Panel (with Live Playback Illumination!)
// ==============================================================================
class LyricsMomentsPanel : public juce::Component
{
public:
    LyricsMomentsPanel (CyberMomentsEngine& eng);

    void setSearchFilter (const juce::String& query) { searchQuery = query.trim().toLowerCase(); repaint(); }
    void selectWordIds (const std::vector<int>& ids);
    void selectAllWords();
    void selectWordsWithFx();
    void clearSelection();
    const std::vector<int>& getSelectedWordIds() const { return selectedIds; }

    std::function<void()> onSelectionChanged;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    struct WordRect { int wordId; juce::Rectangle<float> bounds; };

    CyberMomentsEngine& engine;
    std::vector<WordRect> hitRects;
    std::vector<int> selectedIds;
    int lastClickedWordId = -1;
    juce::String searchQuery;
};

// ==============================================================================
// Single Active Effect Card inside the Right Stack
// ==============================================================================
class EffectCardComponent : public juce::Component
{
public:
    EffectCardComponent (EffectSlot slot,
                         std::function<void(const EffectSlot&)> onChanged,
                         std::function<void(EffectType)> onRemove);

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void notifyChange();

    EffectSlot currentSlot;
    std::function<void(const EffectSlot&)> changeCb;
    std::function<void(EffectType)> removeCb;

    juce::TextButton closeBtn { "X" };
    juce::ComboBox modeBox;
    juce::ComboBox keyBox;
    juce::Slider p1Slider, p2Slider, mixSlider, lvlSlider;
    juce::Label  p1Lbl, p2Lbl, mixLbl, lvlLbl;
};

// ==============================================================================
// Bottom Waveform Strip with Synced Word Range Handles + Drawable Volume Curve
// ==============================================================================
class MomentsWaveformStrip : public juce::Component
{
public:
    MomentsWaveformStrip (CyberMomentsEngine& eng);

    void setSelectedWordIds (const std::vector<int>& ids) { selectedIds = ids; repaint(); }
    void setVolumeEditMode (bool active) { volEditMode = active; repaint(); }
    bool isVolumeEditMode() const { return volEditMode; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    float xToNorm (float x) const;
    float normToX (float norm) const;
    float yToDb (float y) const;
    float dbToY (float db) const;

    CyberMomentsEngine& engine;
    std::vector<int> selectedIds;
    bool volEditMode = false;

    int draggingHandle = 0; // 1 = start, 2 = end
    int handleWordId = -1;
    int draggingVolNodeIdx = -1;
    std::vector<VolumeNode> workingVolNodes;

    std::vector<float> minL, maxL, minR, maxR;
};

// ==============================================================================
// Drag-to-DAW Export Button
// ==============================================================================
class DragExportButton : public juce::Component
{
public:
    DragExportButton (const juce::String& labelText, bool fxOnlyMode);

    std::function<juce::File(bool)> onRequestRender;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

private:
    juce::String text;
    bool fxOnly = false;
    bool hovered = false;
    bool dragStarted = false;
    juce::Point<int> dragStartPos;
};

} // namespace cyber

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
class CyberMomentsAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::DragAndDropContainer,
                                         private juce::Timer
{
public:
    explicit CyberMomentsAudioProcessorEditor (CyberMomentsAudioProcessor&);
    ~CyberMomentsAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void loadWorkingStackFromSelection();
    void rebuildEffectCards();
    void updateFxToggleButtons();
    void updateTransportButtons();
    void toggleFloatingLyricsWindow();

    CyberMomentsAudioProcessor& processorRef;
    cyber::CyberLookAndFeel lookAndFeel;

    // Top bar
    juce::TextEditor findWordsBox;
    juce::ComboBox selectMenuBox;
    juce::ToggleButton muteDryToggle { "MUTE DRY" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteDryAtt;

    juce::ComboBox langBox;
    juce::TextButton loadModelBtn  { "MODELO IA" };
    juce::TextButton transcribeBtn { "TRANSCRIBE" };
    juce::TextButton floatLyricsBtn { "PANTALLA LETRA" };
    juce::TextButton removeAllBtn  { "REMOVE ALL" };

    cyber::StereoLedMeter meterIn, meterOut;
    juce::Slider inGainSlider, outGainSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inGainAtt, outGainAtt;

    // Status strip
    juce::Label statusLabel;
    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn { "SAVE" }, loadPresetBtn { "LOAD" };

    // Left: Lyrics Moments Panel
    cyber::LyricsMomentsPanel lyricsPanel;

    // Right-Left: 14 Effect toggle buttons
    std::vector<std::unique_ptr<juce::TextButton>> fxToggleButtons;

    // Right-Right: Scrollable stacked Effect Cards + Apply/Copy/Paste/Remove
    juce::Viewport cardsViewport;
    juce::Component cardsContainer;
    std::vector<std::unique_ptr<cyber::EffectCardComponent>> activeCards;

    juce::TextButton applyBtn  { "APPLY" };
    juce::TextButton copyBtn   { "COPY" };
    juce::TextButton pasteBtn  { "PASTE" };
    juce::TextButton removeBtn { "REMOVE" };

    // Bottom: Waveform strip + Transport + Export
    cyber::MomentsWaveformStrip waveStrip;
    juce::TextButton volModeBtn  { "VOL CURVE" };
    juce::TextButton captureBtn  { "CAPTURE" };
    juce::TextButton newTakeBtn  { "NEW TAKE" };
    juce::TextButton playBtn     { "PLAY" };
    juce::TextButton liveBtn     { "LIVE" };
    cyber::DragExportButton dragToDawBtn { "DRAG TO DAW", false };
    cyber::DragExportButton dragFxBtn    { "DRAG FX ONLY", true };
    juce::Label bufferInfoLabel;

    cyber::EffectStack workingStack;
    cyber::EffectStack clipboardStack;
    bool hasClipboard = false;

    std::unique_ptr<cyber::FloatingLyricsWindow> floatingWindow;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CyberMomentsAudioProcessorEditor)
};

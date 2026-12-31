#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CyberMomentsEngine.h"

namespace cyber
{

struct MomentPreset
{
    juce::String name;
    float smoothMs;
    std::vector<EffectType> enabledEffects;
};

class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState& apvts, CyberMomentsEngine& engine);

    int getNumFactoryPresets() const { return static_cast<int>(presets.size()); }
    juce::String getFactoryPresetName (int index) const;
    EffectStack getPresetStack (int index) const;
    int getCurrentPresetIndex() const { return currentIdx; }
    void setCurrentPresetIndex (int idx) { currentIdx = idx; }

    void savePresetToFile (const juce::File& file);
    bool loadPresetFromFile (const juce::File& file);

private:
    juce::AudioProcessorValueTreeState& apvts;
    CyberMomentsEngine& engine;
    std::vector<MomentPreset> presets;
    int currentIdx = 0;
};

} // namespace cyber

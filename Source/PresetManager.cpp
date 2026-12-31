#include "PresetManager.h"

namespace cyber
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, CyberMomentsEngine& eng)
    : apvts (state), engine (eng)
{
    presets = {
        { "NEON POP STACK (DBL+DLY+REV)", 6.0f, { EffectType::Doubler, EffectType::Delay, EffectType::Reverb } },
        { "CHORUS HARMONY WIDE",          8.0f, { EffectType::Doubler, EffectType::Harmony, EffectType::Reverb } },
        { "80S TAPE STOP THROW",          5.0f, { EffectType::Tape, EffectType::Delay } },
        { "RADIO PHONE HOOK",             5.0f, { EffectType::Phone, EffectType::Delay } },
        { "GLITCH STUTTER DROP",          4.0f, { EffectType::Stutter, EffectType::Crush } },
        { "REVERSE SWELL BUILD",          8.0f, { EffectType::Swell, EffectType::Reverse, EffectType::Reverb } },
        { "OCTAVE PITCH LAYER",           6.0f, { EffectType::Pitch, EffectType::Doubler } },
        { "TRANCE GATE AUTOPAN",          4.0f, { EffectType::Gate, EffectType::Pan } },
        { "DUCKING SPACE ECHO",           8.0f, { EffectType::Delay, EffectType::Reverb } },
        { "CYBER VOCAL HARMONIZER",       7.0f, { EffectType::Harmony, EffectType::Pan, EffectType::Reverb } },
        { "LO-FI MEGAPHONE CRUSH",        5.0f, { EffectType::Phone, EffectType::Crush, EffectType::Filter } },
        { "CLEAN (NO FX)",                5.0f, {} }
    };
}

juce::String PresetManager::getFactoryPresetName (int index) const
{
    if (index >= 0 && index < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(index)].name;
    return "INIT";
}

EffectStack PresetManager::getPresetStack (int index) const
{
    auto st = CyberMomentsEngine::createDefaultEffectStack();
    if (index >= 0 && index < static_cast<int>(presets.size()))
    {
        for (auto fx : presets[static_cast<size_t>(index)].enabledEffects)
            st[static_cast<size_t>(fx)].enabled = true;
    }
    return st;
}

void PresetManager::savePresetToFile (const juce::File& file)
{
    juce::ValueTree root ("CyberMomentsPreset");
    root.addChild (apvts.copyState(), -1, nullptr);
    root.addChild (engine.saveMomentsState(), -1, nullptr);
    if (auto xml = root.createXml())
        xml->writeTo (file);
}

bool PresetManager::loadPresetFromFile (const juce::File& file)
{
    if (! file.existsAsFile()) return false;
    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto root = juce::ValueTree::fromXml (*xml);
        if (root.isValid() && root.hasType ("CyberMomentsPreset"))
        {
            if (auto pTree = root.getChildWithName (apvts.state.getType()); pTree.isValid())
                apvts.replaceState (pTree);
            if (auto mTree = root.getChildWithName ("CyberMomentsData"); mTree.isValid())
                engine.loadMomentsState (mTree);
            return true;
        }
    }
    return false;
}

} // namespace cyber

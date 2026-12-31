#include "PluginProcessor.h"
#include "PluginEditor.h"

CyberMomentsAudioProcessor::CyberMomentsAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager (apvts, engine)
{
}

juce::AudioProcessorValueTreeState::ParameterLayout CyberMomentsAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("inGain", 1), "Input Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("outGain", 1), "Output Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("smoothMs", 1), "Smooth Crossfade",
        juce::NormalisableRange<float> (2.0f, 50.0f, 0.5f), 6.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("muteDry", 1), "Mute Dry", false));

    return { params.begin(), params.end() };
}

void CyberMomentsAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void CyberMomentsAudioProcessor::releaseResources()
{
    engine.reset();
}

bool CyberMomentsAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != mainOut)
        return false;

    return true;
}

void CyberMomentsAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto totalIn  = getTotalNumInputChannels();
    auto totalOut = getTotalNumOutputChannels();
    for (auto i = totalIn; i < totalOut; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto hostBpm = pos->getBpm())
                if (*hostBpm >= 40.0 && *hostBpm <= 240.0)
                    bpm = *hostBpm;
    lastBpm.store (bpm);

    float inGain   = apvts.getRawParameterValue ("inGain")->load();
    float outGain  = apvts.getRawParameterValue ("outGain")->load();
    float smoothMs = apvts.getRawParameterValue ("smoothMs")->load();
    bool  muteDry  = apvts.getRawParameterValue ("muteDry")->load() > 0.5f;

    engine.processBlock (buffer, bpm, inGain, outGain, smoothMs, muteDry);
}

int CyberMomentsAudioProcessor::getNumPrograms() { return presetManager.getNumFactoryPresets(); }
int CyberMomentsAudioProcessor::getCurrentProgram() { return presetManager.getCurrentPresetIndex(); }
void CyberMomentsAudioProcessor::setCurrentProgram (int index) { presetManager.setCurrentPresetIndex (index); }
const juce::String CyberMomentsAudioProcessor::getProgramName (int index) { return presetManager.getFactoryPresetName (index); }

void CyberMomentsAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("CyberMomentsState");
    root.addChild (apvts.copyState(), -1, nullptr);
    root.addChild (engine.saveMomentsState(), -1, nullptr);
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void CyberMomentsAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto root = juce::ValueTree::fromXml (*xml);
        if (root.isValid() && root.hasType ("CyberMomentsState"))
        {
            if (auto pTree = root.getChildWithName (apvts.state.getType()); pTree.isValid())
                apvts.replaceState (pTree);
            if (auto mTree = root.getChildWithName ("CyberMomentsData"); mTree.isValid())
                engine.loadMomentsState (mTree);
        }
    }
}

juce::AudioProcessorEditor* CyberMomentsAudioProcessor::createEditor()
{
    return new CyberMomentsAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CyberMomentsAudioProcessor();
}

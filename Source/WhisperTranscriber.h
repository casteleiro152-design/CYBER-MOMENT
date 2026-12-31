#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "CyberMomentsEngine.h"
#include <atomic>
#include <functional>

namespace cyber
{

class WhisperTranscriber : private juce::Thread
{
public:
    WhisperTranscriber();
    ~WhisperTranscriber() override;

    void setModelFile (const juce::File& file);
    juce::File getModelFile() const;
    bool hasValidModel() const;
    void autoDetectDefaultModel();

    void setLanguageCode (const juce::String& langCode); // "auto", "es", "en"
    juce::String getLanguageCode() const { return languageCode; }

    bool isTranscribing() const { return busy.load(); }
    juce::String getStatusText() const;

    void startTranscription (const std::vector<float>& monoAudio,
                             double sourceSampleRate,
                             std::function<void(std::vector<WordMoment>, juce::String)> onFinishedCallback);

private:
    void run() override;
    static std::vector<float> resampleTo16kHz (const std::vector<float>& input, double srcRate);

    mutable juce::CriticalSection lock;
    juce::File modelFile;
    juce::String languageCode { "auto" };
    juce::String statusText { "SIN MODELO (CARGA ggml-tiny.bin O USA AUTO-CORTE)" };

    std::vector<float> pendingAudio;
    double pendingSampleRate = 44100.0;
    std::function<void(std::vector<WordMoment>, juce::String)> finishedCb;
    std::atomic<bool> busy { false };
};

} // namespace cyber

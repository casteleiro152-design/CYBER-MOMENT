#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <atomic>
#include <vector>

namespace cyber
{

enum class EffectType : int
{
    Swell = 0,
    Stutter,
    Reverse,
    Tape,
    Delay,
    Reverb,
    Pan,
    Filter,
    Phone,
    Crush,
    Pitch,
    Gate,
    Doubler,
    Harmony,
    Count
};

static constexpr int kNumEffects = static_cast<int>(EffectType::Count);

struct EffectDescriptor
{
    EffectType type;
    const char* name;
    const char* subtitle;
    uint32_t colourHex;
    const char* param1Name;
    const char* param2Name;
    const char* modeLabel;
    const char* modeOptionA;
    const char* modeOptionB;
    const char* modeOptionC;
};

const EffectDescriptor& getEffectDescriptor (EffectType t);
juce::Colour getEffectColour (EffectType t);

struct EffectSlot
{
    EffectType type = EffectType::Doubler;
    bool enabled    = false;
    float param1    = 0.55f;  // 0..1 contextual
    float param2    = 0.45f;  // 0..1 contextual
    float mix       = 0.65f;  // 0..1 amount/wet
    float levelDb   = 0.0f;   // -18..+12 dB
    int   mode      = 0;      // contextual mode
    int   keyRoot   = 0;      // 0..11 for Harmony
};

using EffectStack = std::array<EffectSlot, kNumEffects>;

struct WordMoment
{
    int id = 0;
    juce::String text;
    float startNorm = 0.0f;   // 0..1 relative to captured audio
    float endNorm   = 0.1f;   // 0..1 relative to captured audio
    bool  lineBreakAfter = false;
    EffectStack fxStack;

    bool hasAnyEffect() const
    {
        for (const auto& s : fxStack)
            if (s.enabled) return true;
        return false;
    }

    int countActiveEffects() const
    {
        int c = 0;
        for (const auto& s : fxStack)
            if (s.enabled) ++c;
        return c;
    }
};

struct VolumeNode
{
    float timeNorm = 0.0f;
    float gainDb   = 0.0f;
};

enum class TransportMode : int
{
    Idle = 0,
    Capture,
    Play,
    Live
};

class SimplePitchShifter
{
public:
    void prepare (double sr);
    void reset();
    float processSample (float input, float semitones);

private:
    static constexpr int kBufSize = 8192;
    static constexpr int kBufMask = kBufSize - 1;
    std::array<float, kBufSize> buffer {};
    int writePos = 0;
    float phase = 0.0f;
    double sampleRate = 44100.0;
};

class CyberMomentsEngine
{
public:
    static constexpr int kMaxCaptureSeconds = 45;

    CyberMomentsEngine();

    static EffectStack createDefaultEffectStack();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void processBlock (juce::AudioBuffer<float>& buffer,
                       double hostBpm,
                       float inputGainDb,
                       float outputGainDb,
                       float smoothMs,
                       bool muteDry);

    // Transport
    void setTransportMode (TransportMode mode);
    TransportMode getTransportMode() const { return static_cast<TransportMode>(transportMode.load()); }
    void startNewTake();
    void setPlayheadNorm (float norm);
    float getPlayheadNorm() const { return playheadNorm.load(); }

    // Capture buffer access
    int getCapturedLengthSamples() const { return capturedLength.load(); }
    double getSampleRate() const { return currentSampleRate; }
    float getCapturedSeconds() const;
    void copyCaptureBufferMono (std::vector<float>& outMono, double& outSampleRate) const;
    void copyWaveformOverview (std::vector<float>& minL, std::vector<float>& maxL,
                               std::vector<float>& minR, std::vector<float>& maxR,
                               int numPoints) const;

    // Word Moments management (thread-safe)
    void setWords (const std::vector<WordMoment>& newWords);
    std::vector<WordMoment> getWordsSnapshot() const;
    void updateWordTiming (int wordId, float newStartNorm, float newEndNorm);
    void applyEffectStackToWords (const std::vector<int>& wordIds, const EffectStack& stack);
    void removeEffectsFromWords (const std::vector<int>& wordIds);
    void removeAllEffects();
    void autoSegmentWordsByEnergy();
    void loadDemoLyrics();

    // Live stack (when in LIVE mode)
    void setLiveStack (const EffectStack& stack);
    EffectStack getLiveStack() const;

    // Volume automation
    std::vector<VolumeNode> getVolumeNodesSnapshot() const;
    void setVolumeNodes (const std::vector<VolumeNode>& nodes);
    void resetVolumeNodes();
    static float evaluateVolumeDb (const std::vector<VolumeNode>& nodes, float timeNorm);

    // Offline render for Drag to DAW / Drag FX Only
    juce::File renderToTempWav (bool fxOnly, float smoothMs, double hostBpm, float outputGainDb);

    // State serialization
    juce::ValueTree saveMomentsState() const;
    void loadMomentsState (const juce::ValueTree& state);

    // Lock-free UI atomics
    std::atomic<float> inputPeakL  { 0.0f };
    std::atomic<float> inputPeakR  { 0.0f };
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };
    std::atomic<int>   activePlayingWordId { -1 };

private:
    struct DspState
    {
        static constexpr int kDelayMax = 192000;
        std::vector<float> delayL, delayR;
        int delayWritePos = 0;

        static constexpr int kDoublerMax = 8192;
        std::vector<float> dblL, dblR;
        int dblWritePos = 0;
        float dblPhase = 0.0f;

        juce::Reverb reverb;
        juce::dsp::StateVariableTPTFilter<float> svfL, svfR;
        juce::dsp::StateVariableTPTFilter<float> phoneHpL, phoneHpR;
        juce::dsp::StateVariableTPTFilter<float> phoneLpL, phoneLpR;

        float crushHoldL = 0.0f, crushHoldR = 0.0f;
        int crushCounter = 0;

        SimplePitchShifter pitchL, pitchR;
        std::array<SimplePitchShifter, 3> harmL, harmR;

        float panPhase = 0.0f;
        float gateEnv = 1.0f;
        float duckEnv = 0.0f;
        double tapeReadPos = 0.0;
        bool tapeActive = false;
        int lastTapeWordId = -1;

        void prepare (double sr, int maxBlock);
        void reset();
    };

    void processSingleSlot (float inL, float inR,
                            float& outL, float& outR,
                            const EffectSlot& slot,
                            float startNorm, float endNorm,
                            int wordId,
                            float localProgress,
                            int playPosSample,
                            int capLen,
                            double bpm,
                            DspState& st,
                            const juce::AudioBuffer<float>& sourceBuf,
                            bool isBufferPlayback);

    static float readInterpolated (const juce::AudioBuffer<float>& buf, int ch, double pos, int maxLen);
    static float softClip (float x);

    double currentSampleRate = 44100.0;
    int maxSamplesCapacity = 44100 * kMaxCaptureSeconds;

    juce::AudioBuffer<float> captureBuffer;
    std::atomic<int> capturedLength { 0 };
    std::atomic<int> captureWritePos { 0 };
    std::atomic<int> playheadSample { 0 };
    std::atomic<float> playheadNorm { 0.0f };
    std::atomic<int> transportMode { static_cast<int>(TransportMode::Idle) };

    mutable juce::CriticalSection dataLock;
    std::vector<WordMoment> words;
    std::vector<VolumeNode> volumeNodes;
    EffectStack liveStack;
    int nextWordId = 1;

    DspState realtimeDsp;
    juce::SmoothedValue<float> smoothInGain;
    juce::SmoothedValue<float> smoothOutGain;
    juce::SmoothedValue<float> smoothVolAuto;
};

} // namespace cyber

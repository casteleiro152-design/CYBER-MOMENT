#include "CyberMomentsEngine.h"
#include <algorithm>
#include <cmath>

namespace cyber
{

static const std::array<EffectDescriptor, kNumEffects> kDescriptors = {{
    { EffectType::Swell,   "SWELL",   "VOLUME SWELL",      0xFF22E4FF, "CURVE",     "DEPTH",    "SHAPE", "EXP",   "LIN",   "LOG"   },
    { EffectType::Stutter, "STUTTER", "RHYTHMIC STUTTER",  0xFFFF2EA6, "RATE",      "GATE",     "SYNC",  "BPM",   "TRIP",  "FREE"  },
    { EffectType::Reverse, "REVERSE", "AUDIO REVERSE",     0xFF9B5CFF, "SMOOTH",    "TONE",     "MODE",  "FULL",  "SLICE", "ECHO"  },
    { EffectType::Tape,    "TAPE",    "TAPE SPEED BRAKE",  0xFFFF8C24, "CURVE",     "DURATION", "MODE",  "STOP",  "START", "WOBBLE"},
    { EffectType::Delay,   "DELAY",   "STEREO ECHO",       0xFF2D9CFF, "NOTE/TIME", "FEEDBACK", "MODE",  "STEREO","DUCK",  "PING"  },
    { EffectType::Reverb,  "REVERB",  "CYBER HALL REVERB", 0xFF4F7BFF, "DECAY",     "DAMPING",  "MODE",  "HALL",  "DUCK",  "FREEZE"},
    { EffectType::Pan,     "PAN",     "STEREO AUTO-PAN",   0xFF1CE6B5, "RATE/POS",  "DEPTH",    "MODE",  "AUTO",  "STATIC","SWEEP" },
    { EffectType::Filter,  "FILTER",  "RESONANT FILTER",   0xFF25D9C7, "CUTOFF",    "RESO",     "TYPE",  "LP",    "HP",    "BP"    },
    { EffectType::Phone,   "PHONE",   "LO-FI TELEPHONE",   0xFFB645FF, "DRIVE",     "BAND",     "STYLE", "PHONE", "RADIO", "MEGA"  },
    { EffectType::Crush,   "CRUSH",   "BIT & RATE CRUSH",  0xFFFF3864, "BITS",      "DOWNSAMP", "MODE",  "RETRO", "HARD",  "ALIAS" },
    { EffectType::Pitch,   "PITCH",   "PITCH SHIFTER",     0xFF22E58B, "SEMITONES", "FINE",     "RANGE", "+/-12", "+/-24", "OCT"   },
    { EffectType::Gate,    "GATE",    "TRANCE RHYTHM GATE",0xFFFFB82E, "RATE",      "DUTY",     "SYNC",  "1/16",  "1/8",   "1/32"  },
    { EffectType::Doubler, "DOUBLER", "STEREO DOUBLER",    0xFF3FA9FF, "DELAY",     "DETUNE",   "WIDTH", "WIDE",  "TIGHT", "CHORUS"},
    { EffectType::Harmony, "HARMONY", "VOCAL HARMONIZER",  0xFFFFB020, "VOICES",    "INTERVAL", "SCALE", "MINOR", "MAJOR", "PENTA" }
}};

const EffectDescriptor& getEffectDescriptor (EffectType t)
{
    int idx = juce::jlimit (0, kNumEffects - 1, static_cast<int>(t));
    return kDescriptors[static_cast<size_t>(idx)];
}

juce::Colour getEffectColour (EffectType t)
{
    return juce::Colour (getEffectDescriptor (t).colourHex);
}

EffectStack CyberMomentsEngine::createDefaultEffectStack()
{
    EffectStack st;
    for (int i = 0; i < kNumEffects; ++i)
    {
        EffectSlot s;
        s.type    = static_cast<EffectType>(i);
        s.enabled = false;
        s.param1  = 0.50f;
        s.param2  = 0.45f;
        s.mix     = 0.75f;
        s.levelDb = 0.0f;
        s.mode    = 0;
        s.keyRoot = 0;

        if (s.type == EffectType::Doubler)      { s.param1 = 0.35f; s.param2 = 0.40f; s.mix = 0.70f; }
        else if (s.type == EffectType::Delay)   { s.param1 = 0.50f; s.param2 = 0.55f; s.mix = 0.50f; s.mode = 2; }
        else if (s.type == EffectType::Reverb)  { s.param1 = 0.65f; s.param2 = 0.40f; s.mix = 0.45f; }
        else if (s.type == EffectType::Harmony) { s.param1 = 0.75f; s.param2 = 0.55f; s.mix = 0.50f; }
        else if (s.type == EffectType::Swell || s.type == EffectType::Stutter || s.type == EffectType::Tape || s.type == EffectType::Reverse)
            s.mix = 1.0f;

        st[static_cast<size_t>(i)] = s;
    }
    return st;
}

// ==============================================================================
// SimplePitchShifter
// ==============================================================================
void SimplePitchShifter::prepare (double sr)
{
    sampleRate = (sr > 0.0) ? sr : 44100.0;
    reset();
}

void SimplePitchShifter::reset()
{
    buffer.fill (0.0f);
    writePos = 0;
    phase = 0.0f;
}

float SimplePitchShifter::processSample (float input, float semitones)
{
    buffer[static_cast<size_t>(writePos)] = input;

    const float ratio = std::pow (2.0f, semitones / 12.0f);
    const float windowSamples = static_cast<float>(juce::jlimit (512.0, 2048.0, sampleRate * 0.035));
    const float phaseInc = (1.0f - ratio) / windowSamples;

    phase += phaseInc;
    while (phase >= 1.0f) phase -= 1.0f;
    while (phase < 0.0f)  phase += 1.0f;

    auto readTap = [&] (float p) -> float
    {
        float delay = p * windowSamples + 2.0f;
        float readPos = static_cast<float>(writePos) - delay;
        while (readPos < 0.0f) readPos += static_cast<float>(kBufSize);
        int i0 = static_cast<int>(readPos) & kBufMask;
        int i1 = (i0 + 1) & kBufMask;
        float frac = readPos - std::floor (readPos);
        float sample = buffer[static_cast<size_t>(i0)] * (1.0f - frac)
                     + buffer[static_cast<size_t>(i1)] * frac;
        float win = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * p));
        return sample * win;
    };

    float p2 = phase + 0.5f;
    if (p2 >= 1.0f) p2 -= 1.0f;

    float out = readTap (phase) + readTap (p2);
    writePos = (writePos + 1) & kBufMask;
    return out;
}

// ==============================================================================
// DspState
// ==============================================================================
void CyberMomentsEngine::DspState::prepare (double sr, int maxBlock)
{
    delayL.assign (kDelayMax, 0.0f);
    delayR.assign (kDelayMax, 0.0f);
    dblL.assign (kDoublerMax, 0.0f);
    dblR.assign (kDoublerMax, 0.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sr;
    spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax (1, maxBlock));
    spec.numChannels = 1;

    svfL.prepare (spec);
    svfR.prepare (spec);
    phoneHpL.prepare (spec);
    phoneHpR.prepare (spec);
    phoneLpL.prepare (spec);
    phoneLpR.prepare (spec);

    phoneHpL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    phoneHpR.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    phoneLpL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    phoneLpR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    reverb.setSampleRate (sr);
    pitchL.prepare (sr);
    pitchR.prepare (sr);
    for (int i = 0; i < 3; ++i)
    {
        harmL[static_cast<size_t>(i)].prepare (sr);
        harmR[static_cast<size_t>(i)].prepare (sr);
    }
    reset();
}

void CyberMomentsEngine::DspState::reset()
{
    std::fill (delayL.begin(), delayL.end(), 0.0f);
    std::fill (delayR.begin(), delayR.end(), 0.0f);
    std::fill (dblL.begin(), dblL.end(), 0.0f);
    std::fill (dblR.begin(), dblR.end(), 0.0f);
    delayWritePos = 0;
    dblWritePos = 0;
    dblPhase = 0.0f;
    reverb.reset();
    svfL.reset();
    svfR.reset();
    phoneHpL.reset();
    phoneHpR.reset();
    phoneLpL.reset();
    phoneLpR.reset();
    crushHoldL = crushHoldR = 0.0f;
    crushCounter = 0;
    pitchL.reset();
    pitchR.reset();
    for (int i = 0; i < 3; ++i)
    {
        harmL[static_cast<size_t>(i)].reset();
        harmR[static_cast<size_t>(i)].reset();
    }
    panPhase = 0.0f;
    gateEnv = 1.0f;
    duckEnv = 0.0f;
    tapeReadPos = 0.0;
    tapeActive = false;
    lastTapeWordId = -1;
}

// ==============================================================================
// CyberMomentsEngine
// ==============================================================================
CyberMomentsEngine::CyberMomentsEngine()
{
    liveStack = createDefaultEffectStack();
    liveStack[static_cast<size_t>(EffectType::Doubler)].enabled = true;
    resetVolumeNodes();
    loadDemoLyrics();
    realtimeDsp.prepare (44100.0, 512);
}

void CyberMomentsEngine::loadDemoLyrics()
{
    const juce::ScopedLock sl (dataLock);
    words.clear();
    nextWordId = 1;

    struct DemoW { const char* w; bool br; int fx1; int fx2; };
    const DemoW demo[] = {
        { "Captura", false, -1, -1 }, { "tu", false, -1, -1 }, { "voz", false, (int)EffectType::Swell, -1 },
        { "en", false, -1, -1 }, { "REAPER", true, (int)EffectType::Doubler, -1 },
        { "presiona", false, -1, -1 }, { "TRANSCRIBE", false, (int)EffectType::Delay, (int)EffectType::Reverb },
        { "para", false, -1, -1 }, { "iluminar", false, (int)EffectType::Pitch, -1 }, { "cada", false, -1, -1 }, { "palabra", true, -1, -1 },
        { "y", false, -1, -1 }, { "apila", false, (int)EffectType::Stutter, -1 }, { "efectos", false, (int)EffectType::Harmony, (int)EffectType::Doubler },
        { "sobre", false, -1, -1 }, { "momentos", false, (int)EffectType::Tape, -1 }, { "exactos", false, (int)EffectType::Reverb, -1 }
    };

    const int n = static_cast<int>(sizeof (demo) / sizeof (demo[0]));
    for (int i = 0; i < n; ++i)
    {
        WordMoment wm;
        wm.id = nextWordId++;
        wm.text = demo[i].w;
        wm.startNorm = static_cast<float>(i) / static_cast<float>(n);
        wm.endNorm   = static_cast<float>(i + 1) / static_cast<float>(n);
        wm.lineBreakAfter = demo[i].br;
        wm.fxStack = createDefaultEffectStack();
        if (demo[i].fx1 >= 0) wm.fxStack[static_cast<size_t>(demo[i].fx1)].enabled = true;
        if (demo[i].fx2 >= 0) wm.fxStack[static_cast<size_t>(demo[i].fx2)].enabled = true;
        words.push_back (wm);
    }
}

void CyberMomentsEngine::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    maxSamplesCapacity = static_cast<int>(currentSampleRate * kMaxCaptureSeconds);
    if (captureBuffer.getNumSamples() < maxSamplesCapacity || captureBuffer.getNumChannels() != 2)
    {
        captureBuffer.setSize (2, maxSamplesCapacity, false, true, true);
        captureBuffer.clear();
        capturedLength.store (0);
        captureWritePos.store (0);
        playheadSample.store (0);
        playheadNorm.store (0.0f);
    }

    realtimeDsp.prepare (currentSampleRate, maxBlockSize);

    smoothInGain.reset (currentSampleRate, 0.015);
    smoothOutGain.reset (currentSampleRate, 0.015);
    smoothVolAuto.reset (currentSampleRate, 0.010);
    smoothInGain.setCurrentAndTargetValue (1.0f);
    smoothOutGain.setCurrentAndTargetValue (1.0f);
    smoothVolAuto.setCurrentAndTargetValue (1.0f);
}

void CyberMomentsEngine::reset()
{
    realtimeDsp.reset();
}

float CyberMomentsEngine::getCapturedSeconds() const
{
    return static_cast<float>(capturedLength.load()) / static_cast<float>(juce::jmax (1.0, currentSampleRate));
}

void CyberMomentsEngine::setTransportMode (TransportMode mode)
{
    auto prev = getTransportMode();
    if (mode == TransportMode::Capture && prev != TransportMode::Capture)
    {
        captureWritePos.store (0);
        capturedLength.store (0);
        playheadSample.store (0);
        playheadNorm.store (0.0f);
        activePlayingWordId.store (-1);
    }
    else if (mode == TransportMode::Play && prev != TransportMode::Play)
    {
        if (capturedLength.load() <= 0)
            return;
        realtimeDsp.reset();
    }
    else if (mode == TransportMode::Idle)
    {
        activePlayingWordId.store (-1);
    }
    transportMode.store (static_cast<int>(mode));
}

void CyberMomentsEngine::startNewTake()
{
    captureWritePos.store (0);
    capturedLength.store (0);
    playheadSample.store (0);
    playheadNorm.store (0.0f);
    activePlayingWordId.store (-1);
    transportMode.store (static_cast<int>(TransportMode::Capture));
}

void CyberMomentsEngine::setPlayheadNorm (float norm)
{
    float clamped = juce::jlimit (0.0f, 1.0f, norm);
    playheadNorm.store (clamped);
    int capLen = capturedLength.load();
    if (capLen > 0)
        playheadSample.store (juce::jlimit (0, capLen - 1, static_cast<int>(clamped * static_cast<float>(capLen))));
}

void CyberMomentsEngine::copyCaptureBufferMono (std::vector<float>& outMono, double& outSampleRate) const
{
    int capLen = capturedLength.load();
    outSampleRate = currentSampleRate;
    outMono.resize (static_cast<size_t>(juce::jmax (0, capLen)));
    if (capLen <= 0)
        return;

    const float* chL = captureBuffer.getReadPointer (0);
    const float* chR = captureBuffer.getReadPointer (1);
    for (int i = 0; i < capLen; ++i)
        outMono[static_cast<size_t>(i)] = 0.5f * (chL[i] + chR[i]);
}

void CyberMomentsEngine::copyWaveformOverview (std::vector<float>& minL, std::vector<float>& maxL,
                                               std::vector<float>& minR, std::vector<float>& maxR,
                                               int numPoints) const
{
    minL.assign (static_cast<size_t>(numPoints), 0.0f);
    maxL.assign (static_cast<size_t>(numPoints), 0.0f);
    minR.assign (static_cast<size_t>(numPoints), 0.0f);
    maxR.assign (static_cast<size_t>(numPoints), 0.0f);

    int capLen = capturedLength.load();
    if (capLen <= 0 || numPoints <= 0)
        return;

    const float* chL = captureBuffer.getReadPointer (0);
    const float* chR = captureBuffer.getReadPointer (1);
    double samplesPerBin = static_cast<double>(capLen) / static_cast<double>(numPoints);

    for (int i = 0; i < numPoints; ++i)
    {
        int start = static_cast<int>(i * samplesPerBin);
        int end   = juce::jmin (capLen, static_cast<int>((i + 1) * samplesPerBin));
        if (end <= start) end = juce::jmin (capLen, start + 1);

        int step = juce::jmax (1, (end - start) / 32);
        float loL = 0.0f, hiL = 0.0f, loR = 0.0f, hiR = 0.0f;
        for (int s = start; s < end; s += step)
        {
            float vL = chL[s];
            float vR = chR[s];
            if (vL < loL) loL = vL;
            if (vL > hiL) hiL = vL;
            if (vR < loR) loR = vR;
            if (vR > hiR) hiR = vR;
        }
        minL[static_cast<size_t>(i)] = loL;
        maxL[static_cast<size_t>(i)] = hiL;
        minR[static_cast<size_t>(i)] = loR;
        maxR[static_cast<size_t>(i)] = hiR;
    }
}

void CyberMomentsEngine::setWords (const std::vector<WordMoment>& newWords)
{
    const juce::ScopedLock sl (dataLock);
    words = newWords;
    int maxId = 0;
    for (size_t i = 0; i < words.size(); ++i)
    {
        if (words[i].id <= 0) words[i].id = static_cast<int>(i + 1);
        if (words[i].id > maxId) maxId = words[i].id;
    }
    nextWordId = maxId + 1;
}

std::vector<WordMoment> CyberMomentsEngine::getWordsSnapshot() const
{
    const juce::ScopedLock sl (dataLock);
    return words;
}

void CyberMomentsEngine::updateWordTiming (int wordId, float newStartNorm, float newEndNorm)
{
    const juce::ScopedLock sl (dataLock);
    for (auto& w : words)
    {
        if (w.id == wordId)
        {
            w.startNorm = juce::jlimit (0.0f, 0.99f, newStartNorm);
            w.endNorm   = juce::jlimit (w.startNorm + 0.005f, 1.0f, newEndNorm);
            break;
        }
    }
}

void CyberMomentsEngine::applyEffectStackToWords (const std::vector<int>& wordIds, const EffectStack& stack)
{
    const juce::ScopedLock sl (dataLock);
    for (auto& w : words)
    {
        if (std::find (wordIds.begin(), wordIds.end(), w.id) != wordIds.end())
            w.fxStack = stack;
    }
}

void CyberMomentsEngine::removeEffectsFromWords (const std::vector<int>& wordIds)
{
    const juce::ScopedLock sl (dataLock);
    auto emptyStack = createDefaultEffectStack();
    for (auto& w : words)
    {
        if (std::find (wordIds.begin(), wordIds.end(), w.id) != wordIds.end())
            w.fxStack = emptyStack;
    }
}

void CyberMomentsEngine::removeAllEffects()
{
    const juce::ScopedLock sl (dataLock);
    auto emptyStack = createDefaultEffectStack();
    for (auto& w : words)
        w.fxStack = emptyStack;
}

void CyberMomentsEngine::autoSegmentWordsByEnergy()
{
    std::vector<float> mono;
    double sr = 44100.0;
    copyCaptureBufferMono (mono, sr);
    if (mono.empty())
        return;

    const int hop = juce::jmax (128, static_cast<int>(sr * 0.020)); // 20 ms frames
    const int numFrames = static_cast<int>(mono.size()) / hop;
    std::vector<float> rms (static_cast<size_t>(numFrames), 0.0f);
    float peakRms = 0.0f;

    for (int f = 0; f < numFrames; ++f)
    {
        double sum = 0.0;
        for (int k = 0; k < hop; ++k)
        {
            float v = mono[static_cast<size_t>(f * hop + k)];
            sum += static_cast<double>(v * v);
        }
        float r = std::sqrt (static_cast<float>(sum / hop));
        rms[static_cast<size_t>(f)] = r;
        peakRms = juce::jmax (peakRms, r);
    }

    float thresh = juce::jmax (0.012f, peakRms * 0.14f);
    std::vector<WordMoment> detected;
    bool inWord = false;
    int startF = 0;
    int silCount = 0;
    int idx = 1;

    for (int f = 0; f < numFrames; ++f)
    {
        if (rms[static_cast<size_t>(f)] >= thresh)
        {
            if (! inWord) { inWord = true; startF = f; }
            silCount = 0;
        }
        else if (inWord)
        {
            if (++silCount >= 5) // 100 ms silence ends word
            {
                int endF = f - silCount + 1;
                if (endF - startF >= 3)
                {
                    WordMoment wm;
                    wm.id = idx;
                    wm.text = "Palabra_" + juce::String (idx);
                    wm.startNorm = static_cast<float>(startF) / static_cast<float>(numFrames);
                    wm.endNorm   = static_cast<float>(endF)   / static_cast<float>(numFrames);
                    wm.lineBreakAfter = (idx % 7 == 0);
                    wm.fxStack = createDefaultEffectStack();
                    detected.push_back (wm);
                    ++idx;
                }
                inWord = false;
            }
        }
    }
    if (inWord && numFrames - startF >= 3)
    {
        WordMoment wm;
        wm.id = idx;
        wm.text = "Palabra_" + juce::String (idx);
        wm.startNorm = static_cast<float>(startF) / static_cast<float>(numFrames);
        wm.endNorm   = 1.0f;
        wm.fxStack = createDefaultEffectStack();
        detected.push_back (wm);
    }

    if (! detected.empty())
        setWords (detected);
}

void CyberMomentsEngine::setLiveStack (const EffectStack& stack)
{
    const juce::ScopedLock sl (dataLock);
    liveStack = stack;
}

EffectStack CyberMomentsEngine::getLiveStack() const
{
    const juce::ScopedLock sl (dataLock);
    return liveStack;
}

std::vector<VolumeNode> CyberMomentsEngine::getVolumeNodesSnapshot() const
{
    const juce::ScopedLock sl (dataLock);
    return volumeNodes;
}

void CyberMomentsEngine::setVolumeNodes (const std::vector<VolumeNode>& nodes)
{
    const juce::ScopedLock sl (dataLock);
    volumeNodes = nodes;
    std::sort (volumeNodes.begin(), volumeNodes.end(),
               [] (const VolumeNode& a, const VolumeNode& b) { return a.timeNorm < b.timeNorm; });
    if (volumeNodes.empty())
    {
        volumeNodes.push_back ({ 0.0f, 0.0f });
        volumeNodes.push_back ({ 1.0f, 0.0f });
    }
}

void CyberMomentsEngine::resetVolumeNodes()
{
    const juce::ScopedLock sl (dataLock);
    volumeNodes.clear();
    volumeNodes.push_back ({ 0.0f, 0.0f });
    volumeNodes.push_back ({ 1.0f, 0.0f });
}

float CyberMomentsEngine::evaluateVolumeDb (const std::vector<VolumeNode>& nodes, float timeNorm)
{
    if (nodes.empty()) return 0.0f;
    if (nodes.size() == 1 || timeNorm <= nodes.front().timeNorm) return nodes.front().gainDb;
    if (timeNorm >= nodes.back().timeNorm) return nodes.back().gainDb;

    for (size_t i = 0; i + 1 < nodes.size(); ++i)
    {
        if (timeNorm >= nodes[i].timeNorm && timeNorm <= nodes[i + 1].timeNorm)
        {
            float span = juce::jmax (1e-5f, nodes[i + 1].timeNorm - nodes[i].timeNorm);
            float t = (timeNorm - nodes[i].timeNorm) / span;
            float st = t * t * (3.0f - 2.0f * t);
            return nodes[i].gainDb + (nodes[i + 1].gainDb - nodes[i].gainDb) * st;
        }
    }
    return 0.0f;
}

float CyberMomentsEngine::readInterpolated (const juce::AudioBuffer<float>& buf, int ch, double pos, int maxLen)
{
    if (maxLen <= 1) return 0.0f;
    pos = juce::jlimit (0.0, static_cast<double>(maxLen - 1), pos);
    int i0 = static_cast<int>(pos);
    int i1 = juce::jmin (maxLen - 1, i0 + 1);
    float frac = static_cast<float>(pos - static_cast<double>(i0));
    const float* ptr = buf.getReadPointer (ch);
    return ptr[i0] * (1.0f - frac) + ptr[i1] * frac;
}

float CyberMomentsEngine::softClip (float x)
{
    if (x > 1.2f || x < -1.2f)
        return std::tanh (x * 0.85f) * 1.15f;
    return x;
}

void CyberMomentsEngine::processSingleSlot (float inL, float inR,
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
                                            bool isBufferPlayback)
{
    float wetL = inL;
    float wetR = inR;
    const float sr = static_cast<float>(currentSampleRate);
    const float safeBpm = static_cast<float>(juce::jlimit (40.0, 240.0, bpm));
    const float samplesPerBeat = (60.0f / safeBpm) * sr;

    switch (slot.type)
    {
        case EffectType::Swell:
        {
            float curveExp = (slot.mode == 0) ? (1.0f + slot.param1 * 3.5f)
                           : (slot.mode == 1) ? 1.0f
                           : (0.25f + (1.0f - slot.param1) * 0.65f);
            float env = std::pow (juce::jlimit (0.0f, 1.0f, localProgress), curveExp);
            float depth = 1.0f - slot.param2 * (1.0f - env);
            wetL = inL * depth;
            wetR = inR * depth;
            break;
        }
        case EffectType::Stutter:
        {
            float div = (slot.param1 < 0.25f) ? 1.0f : (slot.param1 < 0.5f) ? 2.0f : (slot.param1 < 0.75f) ? 4.0f : 8.0f;
            if (slot.mode == 1) div *= 1.5f;
            int sliceLen = juce::jmax (128, static_cast<int>(samplesPerBeat / div));

            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(startNorm * static_cast<float>(capLen));
                int offset = juce::jmax (0, playPosSample - blockStart);
                int slicePos = offset % sliceLen;
                int readIdx = juce::jlimit (0, capLen - 1, blockStart + slicePos);
                float gateDuty = juce::jlimit (0.2f, 1.0f, 1.0f - slot.param2 * 0.7f);
                float normSlice = static_cast<float>(slicePos) / static_cast<float>(sliceLen);
                float win = (normSlice < gateDuty) ? 1.0f : 0.0f;
                if (slicePos < 48) win *= static_cast<float>(slicePos) / 48.0f;
                if (sliceLen - slicePos < 48) win *= static_cast<float>(sliceLen - slicePos) / 48.0f;
                wetL = sourceBuf.getSample (0, readIdx) * win;
                wetR = sourceBuf.getSample (1, readIdx) * win;
            }
            break;
        }
        case EffectType::Reverse:
        {
            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(startNorm * static_cast<float>(capLen));
                int blockEnd   = static_cast<int>(endNorm * static_cast<float>(capLen));
                int revPos = juce::jlimit (0, capLen - 1, blockEnd - (playPosSample - blockStart));
                wetL = sourceBuf.getSample (0, revPos);
                wetR = sourceBuf.getSample (1, revPos);
            }
            break;
        }
        case EffectType::Tape:
        {
            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(startNorm * static_cast<float>(capLen));
                if (! st.tapeActive || st.lastTapeWordId != wordId)
                {
                    st.tapeReadPos = static_cast<double>(blockStart);
                    st.tapeActive = true;
                    st.lastTapeWordId = wordId;
                }
                float curve = 0.5f + slot.param1 * 2.5f;
                float durScale = juce::jlimit (0.15f, 1.0f, slot.param2 + 0.2f);
                float t = juce::jlimit (0.0f, 1.0f, localProgress / durScale);
                float speed = (slot.mode == 0) ? std::pow (1.0f - t, curve)
                            : (slot.mode == 1) ? std::pow (t, curve)
                                               : 1.0f + 0.12f * std::sin (localProgress * 25.0f * (0.5f + slot.param1));
                wetL = readInterpolated (sourceBuf, 0, st.tapeReadPos, capLen);
                wetR = readInterpolated (sourceBuf, 1, st.tapeReadPos, capLen);
                st.tapeReadPos += static_cast<double>(speed);
                if (speed < 0.01f) { wetL *= speed * 100.0f; wetR *= speed * 100.0f; }
            }
            break;
        }
        case EffectType::Delay:
        {
            float beats = (slot.param1 < 0.25f) ? 0.25f : (slot.param1 < 0.5f) ? 0.5f : (slot.param1 < 0.75f) ? 0.75f : 1.0f;
            int delaySamples = juce::jlimit (64, DspState::kDelayMax - 1, static_cast<int>(samplesPerBeat * beats));
            int readPos = (st.delayWritePos - delaySamples + DspState::kDelayMax) % DspState::kDelayMax;
            float dL = st.delayL[static_cast<size_t>(readPos)];
            float dR = st.delayR[static_cast<size_t>(readPos)];
            float fb = juce::jlimit (0.0f, 0.85f, slot.param2 * 0.82f);

            if (slot.mode == 2)
            {
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL + dR * fb;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR * 0.25f + dL * fb;
            }
            else
            {
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL + dL * fb;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR + dR * fb;
            }
            st.delayWritePos = (st.delayWritePos + 1) % DspState::kDelayMax;

            float duck = 1.0f;
            if (slot.mode == 1)
            {
                float dryLvl = 0.5f * (std::abs (inL) + std::abs (inR));
                st.duckEnv = 0.995f * st.duckEnv + 0.005f * dryLvl;
                duck = juce::jlimit (0.15f, 1.0f, 1.0f - st.duckEnv * 4.5f);
            }
            wetL = inL + dL * duck;
            wetR = inR + dR * duck;
            break;
        }
        case EffectType::Reverb:
        {
            juce::Reverb::Parameters rp;
            rp.roomSize   = juce::jlimit (0.1f, 0.98f, slot.param1);
            rp.damping    = juce::jlimit (0.05f, 0.95f, slot.param2);
            rp.wetLevel   = 0.85f;
            rp.dryLevel   = 0.0f;
            rp.width      = 1.0f;
            rp.freezeMode = (slot.mode == 2) ? 1.0f : 0.0f;
            st.reverb.setParameters (rp);

            float rL = inL, rR = inR;
            st.reverb.processStereo (&rL, &rR, 1);

            float duck = 1.0f;
            if (slot.mode == 1)
            {
                float dryLvl = 0.5f * (std::abs (inL) + std::abs (inR));
                st.duckEnv = 0.995f * st.duckEnv + 0.005f * dryLvl;
                duck = juce::jlimit (0.15f, 1.0f, 1.0f - st.duckEnv * 4.0f);
            }
            wetL = inL + rL * duck;
            wetR = inR + rR * duck;
            break;
        }
        case EffectType::Pan:
        {
            float panPos = 0.0f;
            if (slot.mode == 0)
            {
                float hz = (safeBpm / 60.0f) * (0.25f + slot.param1 * 3.75f);
                st.panPhase += hz / sr;
                if (st.panPhase >= 1.0f) st.panPhase -= 1.0f;
                panPos = std::sin (juce::MathConstants<float>::twoPi * st.panPhase) * slot.param2;
            }
            else if (slot.mode == 1) panPos = (slot.param1 * 2.0f - 1.0f) * slot.param2;
            else                     panPos = (localProgress * 2.0f - 1.0f) * slot.param2;

            float angle = (panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            wetL = inL * std::cos (angle) * 1.414f;
            wetR = inR * std::sin (angle) * 1.414f;
            break;
        }
        case EffectType::Filter:
        {
            auto fType = (slot.mode == 0) ? juce::dsp::StateVariableTPTFilterType::lowpass
                       : (slot.mode == 1) ? juce::dsp::StateVariableTPTFilterType::highpass
                                          : juce::dsp::StateVariableTPTFilterType::bandpass;
            st.svfL.setType (fType);
            st.svfR.setType (fType);
            float cutoff = 80.0f * std::pow (160.0f, juce::jlimit (0.0f, 1.0f, slot.param1));
            float reso   = 0.707f + slot.param2 * 6.5f;
            st.svfL.setCutoffFrequency (juce::jlimit (40.0f, 18000.0f, cutoff));
            st.svfR.setCutoffFrequency (juce::jlimit (40.0f, 18000.0f, cutoff));
            st.svfL.setResonance (reso);
            st.svfR.setResonance (reso);
            wetL = st.svfL.processSample (0, inL);
            wetR = st.svfR.processSample (0, inR);
            break;
        }
        case EffectType::Phone:
        {
            float hp = (slot.mode == 0) ? 380.0f : (slot.mode == 1) ? 550.0f : 700.0f;
            float lp = 2200.0f + slot.param2 * 2400.0f;
            st.phoneHpL.setCutoffFrequency (hp);
            st.phoneHpR.setCutoffFrequency (hp);
            st.phoneLpL.setCutoffFrequency (lp);
            st.phoneLpR.setCutoffFrequency (lp);

            float pL = st.phoneLpL.processSample (0, st.phoneHpL.processSample (0, inL));
            float pR = st.phoneLpR.processSample (0, st.phoneHpR.processSample (0, inR));
            float drive = 1.5f + slot.param1 * 8.0f;
            wetL = std::tanh (pL * drive) * 0.85f;
            wetR = std::tanh (pR * drive) * 0.85f;
            break;
        }
        case EffectType::Crush:
        {
            float bits = 16.0f - slot.param1 * 13.0f;
            float steps = std::pow (2.0f, bits);
            int downsample = 1 + static_cast<int>(slot.param2 * 24.0f);
            if (++st.crushCounter >= downsample)
            {
                st.crushCounter = 0;
                st.crushHoldL = std::round (inL * steps) / steps;
                st.crushHoldR = std::round (inR * steps) / steps;
            }
            wetL = st.crushHoldL;
            wetR = st.crushHoldR;
            break;
        }
        case EffectType::Pitch:
        {
            float range = (slot.mode == 0) ? 12.0f : 24.0f;
            float semi = (slot.param1 * 2.0f - 1.0f) * range + (slot.param2 - 0.5f);
            if (slot.mode == 2) semi = (slot.param1 >= 0.5f) ? 12.0f : -12.0f;
            wetL = st.pitchL.processSample (inL, semi);
            wetR = st.pitchR.processSample (inR, semi);
            break;
        }
        case EffectType::Gate:
        {
            float div = (slot.mode == 0) ? 4.0f : (slot.mode == 1) ? 2.0f : 8.0f;
            float hz = (safeBpm / 60.0f) * div * (0.5f + slot.param1);
            st.panPhase += hz / sr;
            if (st.panPhase >= 1.0f) st.panPhase -= 1.0f;
            float duty = juce::jlimit (0.15f, 0.9f, 0.2f + slot.param2 * 0.7f);
            float target = (st.panPhase < duty) ? 1.0f : 0.0f;
            st.gateEnv += (target - st.gateEnv) * 0.08f;
            wetL = inL * st.gateEnv;
            wetR = inR * st.gateEnv;
            break;
        }
        case EffectType::Doubler:
        {
            st.dblL[static_cast<size_t>(st.dblWritePos)] = inL;
            st.dblR[static_cast<size_t>(st.dblWritePos)] = inR;
            st.dblPhase += (0.6f + slot.param2 * 2.4f) / sr;
            if (st.dblPhase >= 1.0f) st.dblPhase -= 1.0f;

            float baseDelayMs = 8.0f + slot.param1 * 24.0f;
            float mod = std::sin (juce::MathConstants<float>::twoPi * st.dblPhase) * (1.0f + slot.param2 * 4.5f);
            int dL = juce::jlimit (8, DspState::kDoublerMax - 2, static_cast<int>((baseDelayMs + mod) * 0.001f * sr));
            int dR = juce::jlimit (8, DspState::kDoublerMax - 2, static_cast<int>((baseDelayMs * 1.28f - mod) * 0.001f * sr));

            int rL = (st.dblWritePos - dL + DspState::kDoublerMax) % DspState::kDoublerMax;
            int rR = (st.dblWritePos - dR + DspState::kDoublerMax) % DspState::kDoublerMax;
            st.dblWritePos = (st.dblWritePos + 1) % DspState::kDoublerMax;

            wetL = 0.65f * inL + 0.65f * st.dblL[static_cast<size_t>(rL)];
            wetR = 0.65f * inR + 0.65f * st.dblR[static_cast<size_t>(rR)];
            break;
        }
        case EffectType::Harmony:
        {
            int numVoices = (slot.param1 < 0.33f) ? 1 : (slot.param1 < 0.66f) ? 2 : 3;
            float third = (slot.mode == 0) ? 3.0f : (slot.mode == 1) ? 4.0f : 3.0f;
            float fifth = 7.0f;
            float high  = (slot.param2 < 0.33f) ? -12.0f : (slot.param2 < 0.66f) ? 12.0f : (slot.mode == 0 ? 10.0f : 11.0f);

            float intervals[3] = { third, fifth, high };
            float panL[3] = { 0.85f, 0.35f, 0.65f };
            float panR[3] = { 0.35f, 0.85f, 0.65f };

            float sumL = 0.0f, sumR = 0.0f;
            for (int v = 0; v < numVoices; ++v)
            {
                float vL = st.harmL[static_cast<size_t>(v)].processSample (inL, intervals[v]);
                float vR = st.harmR[static_cast<size_t>(v)].processSample (inR, intervals[v]);
                sumL += vL * panL[v];
                sumR += vR * panR[v];
            }
            float norm = 1.0f / static_cast<float>(numVoices);
            wetL = inL * 0.55f + sumL * norm * 0.85f;
            wetR = inR * 0.55f + sumR * norm * 0.85f;
            break;
        }
        default: break;
    }

    float g = juce::Decibels::decibelsToGain (slot.levelDb);
    float m = juce::jlimit (0.0f, 1.0f, slot.mix);
    outL = (inL * (1.0f - m) + wetL * m) * g;
    outR = (inR * (1.0f - m) + wetR * m) * g;
}

void CyberMomentsEngine::processBlock (juce::AudioBuffer<float>& buffer,
                                       double hostBpm,
                                       float inputGainDb,
                                       float outputGainDb,
                                       float smoothMs,
                                       bool muteDry)
{
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numSamples <= 0 || numCh <= 0)
        return;

    smoothInGain.setTargetValue (juce::Decibels::decibelsToGain (inputGainDb));
    smoothOutGain.setTargetValue (juce::Decibels::decibelsToGain (outputGainDb));

    float* chL = buffer.getWritePointer (0);
    float* chR = (numCh > 1) ? buffer.getWritePointer (1) : chL;

    float inPkL = 0.0f, inPkR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float g = smoothInGain.getNextValue();
        chL[i] *= g;
        if (numCh > 1) chR[i] *= g;
        inPkL = juce::jmax (inPkL, std::abs (chL[i]));
        inPkR = juce::jmax (inPkR, std::abs (chR[i]));
    }
    inputPeakL.store (inPkL);
    inputPeakR.store (inPkR);

    auto mode = getTransportMode();

    std::vector<WordMoment> localWords;
    std::vector<VolumeNode> localVolNodes;
    EffectStack localLiveStack;
    {
        const juce::ScopedTryLock tl (dataLock);
        if (tl.isLocked())
        {
            localWords = words;
            localVolNodes = volumeNodes;
            localLiveStack = liveStack;
        }
    }

    if (mode == TransportMode::Capture)
    {
        int wPos = captureWritePos.load();
        float* capL = captureBuffer.getWritePointer (0);
        float* capR = captureBuffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            if (wPos < maxSamplesCapacity)
            {
                capL[wPos] = chL[i];
                capR[wPos] = chR[i];
                ++wPos;
            }
            else
            {
                transportMode.store (static_cast<int>(TransportMode::Idle));
                break;
            }
        }
        captureWritePos.store (wPos);
        capturedLength.store (wPos);
        playheadSample.store (wPos);
        playheadNorm.store (1.0f);
    }
    else if (mode == TransportMode::Play)
    {
        int capLen = capturedLength.load();
        if (capLen > 0)
        {
            int pPos = playheadSample.load();
            const float* capL = captureBuffer.getReadPointer (0);
            const float* capR = captureBuffer.getReadPointer (1);
            const float fadeSamples = juce::jmax (16.0f, smoothMs * 0.001f * static_cast<float>(currentSampleRate));
            int lastWordId = -1;

            for (int i = 0; i < numSamples; ++i)
            {
                if (pPos >= capLen)
                {
                    pPos = 0;
                    realtimeDsp.tapeActive = false;
                }

                float dryL = capL[pPos];
                float dryR = capR[pPos];
                float normT = static_cast<float>(pPos) / static_cast<float>(capLen);

                const WordMoment* activeWord = nullptr;
                for (const auto& w : localWords)
                {
                    if (normT >= w.startNorm && normT <= w.endNorm)
                    {
                        activeWord = &w;
                        lastWordId = w.id;
                        break;
                    }
                }

                float outL = dryL;
                float outR = dryR;

                if (activeWord != nullptr && activeWord->hasAnyEffect())
                {
                    float span = juce::jmax (1e-5f, activeWord->endNorm - activeWord->startNorm);
                    float localProg = (normT - activeWord->startNorm) / span;
                    float curL = dryL, curR = dryR;

                    // Process ALL stacked enabled effects in series!
                    for (int e = 0; e < kNumEffects; ++e)
                    {
                        const auto& slot = activeWord->fxStack[static_cast<size_t>(e)];
                        if (slot.enabled)
                        {
                            float nextL = curL, nextR = curR;
                            processSingleSlot (curL, curR, nextL, nextR, slot,
                                               activeWord->startNorm, activeWord->endNorm, activeWord->id,
                                               localProg, pPos, capLen, hostBpm, realtimeDsp, captureBuffer, true);
                            curL = nextL;
                            curR = nextR;
                        }
                    }

                    float distStart = (normT - activeWord->startNorm) * static_cast<float>(capLen);
                    float distEnd   = (activeWord->endNorm - normT) * static_cast<float>(capLen);
                    float edgeEnv = juce::jlimit (0.0f, 1.0f, juce::jmin (distStart, distEnd) / fadeSamples);

                    outL = dryL * (1.0f - edgeEnv) + curL * edgeEnv;
                    outR = dryR * (1.0f - edgeEnv) + curR * edgeEnv;
                }
                else
                {
                    realtimeDsp.tapeActive = false;
                }

                if (muteDry)
                {
                    outL = outL - dryL;
                    outR = outR - dryR;
                }

                float volDb = evaluateVolumeDb (localVolNodes, normT);
                smoothVolAuto.setTargetValue (juce::Decibels::decibelsToGain (volDb));
                float volGain = smoothVolAuto.getNextValue();
                outL *= volGain;
                outR *= volGain;

                chL[i] = outL;
                if (numCh > 1) chR[i] = outR;
                ++pPos;
            }

            playheadSample.store (pPos);
            playheadNorm.store (static_cast<float>(pPos) / static_cast<float>(capLen));
            activePlayingWordId.store (lastWordId);
        }
    }
    else if (mode == TransportMode::Live)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float dryL = chL[i], dryR = chR[i];
            float curL = dryL, curR = dryR;
            for (int e = 0; e < kNumEffects; ++e)
            {
                const auto& slot = localLiveStack[static_cast<size_t>(e)];
                if (slot.enabled)
                {
                    float nextL = curL, nextR = curR;
                    processSingleSlot (curL, curR, nextL, nextR, slot, 0.0f, 1.0f, 0, 0.5f,
                                       0, 0, hostBpm, realtimeDsp, captureBuffer, false);
                    curL = nextL;
                    curR = nextR;
                }
            }
            if (muteDry) { curL -= dryL; curR -= dryR; }
            chL[i] = curL;
            if (numCh > 1) chR[i] = curR;
        }
    }

    float outPkL = 0.0f, outPkR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float g = smoothOutGain.getNextValue();
        chL[i] = softClip (chL[i] * g);
        if (numCh > 1) chR[i] = softClip (chR[i] * g);
        outPkL = juce::jmax (outPkL, std::abs (chL[i]));
        outPkR = juce::jmax (outPkR, std::abs (chR[i]));
    }
    outputPeakL.store (outPkL);
    outputPeakR.store (outPkR);
}

juce::File CyberMomentsEngine::renderToTempWav (bool fxOnly, float smoothMs, double hostBpm, float outputGainDb)
{
    int capLen = capturedLength.load();
    if (capLen <= 0)
        return {};

    auto localWords = getWordsSnapshot();
    auto localVolNodes = getVolumeNodesSnapshot();

    juce::AudioBuffer<float> rendered (2, capLen);
    rendered.clear();

    DspState offlineDsp;
    offlineDsp.prepare (currentSampleRate, 512);

    const float* capL = captureBuffer.getReadPointer (0);
    const float* capR = captureBuffer.getReadPointer (1);
    float* outBufL = rendered.getWritePointer (0);
    float* outBufR = rendered.getWritePointer (1);

    const float fadeSamples = juce::jmax (16.0f, smoothMs * 0.001f * static_cast<float>(currentSampleRate));
    const float outGain = juce::Decibels::decibelsToGain (outputGainDb);

    for (int pPos = 0; pPos < capLen; ++pPos)
    {
        float dryL = capL[pPos];
        float dryR = capR[pPos];
        float normT = static_cast<float>(pPos) / static_cast<float>(capLen);

        const WordMoment* activeWord = nullptr;
        for (const auto& w : localWords)
        {
            if (normT >= w.startNorm && normT <= w.endNorm)
            {
                activeWord = &w;
                break;
            }
        }

        float procL = dryL, procR = dryR;
        if (activeWord != nullptr && activeWord->hasAnyEffect())
        {
            float span = juce::jmax (1e-5f, activeWord->endNorm - activeWord->startNorm);
            float localProg = (normT - activeWord->startNorm) / span;
            float curL = dryL, curR = dryR;

            for (int e = 0; e < kNumEffects; ++e)
            {
                const auto& slot = activeWord->fxStack[static_cast<size_t>(e)];
                if (slot.enabled)
                {
                    float nextL = curL, nextR = curR;
                    processSingleSlot (curL, curR, nextL, nextR, slot,
                                       activeWord->startNorm, activeWord->endNorm, activeWord->id,
                                       localProg, pPos, capLen, hostBpm, offlineDsp, captureBuffer, true);
                    curL = nextL;
                    curR = nextR;
                }
            }

            float distStart = (normT - activeWord->startNorm) * static_cast<float>(capLen);
            float distEnd   = (activeWord->endNorm - normT) * static_cast<float>(capLen);
            float edgeEnv = juce::jlimit (0.0f, 1.0f, juce::jmin (distStart, distEnd) / fadeSamples);

            procL = dryL * (1.0f - edgeEnv) + curL * edgeEnv;
            procR = dryR * (1.0f - edgeEnv) + curR * edgeEnv;
        }
        else
        {
            offlineDsp.tapeActive = false;
        }

        float volGain = juce::Decibels::decibelsToGain (evaluateVolumeDb (localVolNodes, normT));
        procL *= volGain;
        procR *= volGain;

        if (fxOnly)
        {
            outBufL[pPos] = softClip ((procL - dryL) * outGain);
            outBufR[pPos] = softClip ((procR - dryR) * outGain);
        }
        else
        {
            outBufL[pPos] = softClip (procL * outGain);
            outBufR[pPos] = softClip (procR * outGain);
        }
    }

    auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("CyberMomentsExports");
    tempDir.createDirectory();
    juce::String suffix = fxOnly ? "_FX_ONLY_" : "_MIX_";
    juce::File wavFile = tempDir.getChildFile ("CyberMoments" + suffix + juce::String (juce::Time::currentTimeMillis()) + ".wav");

    juce::WavAudioFormat wavFormat;
    if (auto outStream = std::unique_ptr<juce::FileOutputStream> (wavFile.createOutputStream()))
    {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (
                wavFormat.createWriterFor (outStream.get(), currentSampleRate, 2, 32, {}, 0)))
        {
            outStream.release();
            writer->writeFromAudioSampleBuffer (rendered, 0, capLen);
            return wavFile;
        }
    }
    return {};
}

juce::ValueTree CyberMomentsEngine::saveMomentsState() const
{
    const juce::ScopedLock sl (dataLock);
    juce::ValueTree root ("CyberMomentsData");

    juce::ValueTree wordsTree ("Words");
    for (const auto& w : words)
    {
        juce::ValueTree wt ("Word");
        wt.setProperty ("id", w.id, nullptr);
        wt.setProperty ("text", w.text, nullptr);
        wt.setProperty ("s", w.startNorm, nullptr);
        wt.setProperty ("e", w.endNorm, nullptr);
        wt.setProperty ("br", w.lineBreakAfter, nullptr);

        for (int i = 0; i < kNumEffects; ++i)
        {
            const auto& slot = w.fxStack[static_cast<size_t>(i)];
            if (slot.enabled)
            {
                juce::ValueTree st ("Slot");
                st.setProperty ("type", i, nullptr);
                st.setProperty ("p1", slot.param1, nullptr);
                st.setProperty ("p2", slot.param2, nullptr);
                st.setProperty ("mix", slot.mix, nullptr);
                st.setProperty ("lvl", slot.levelDb, nullptr);
                st.setProperty ("mode", slot.mode, nullptr);
                st.setProperty ("key", slot.keyRoot, nullptr);
                wt.addChild (st, -1, nullptr);
            }
        }
        wordsTree.addChild (wt, -1, nullptr);
    }
    root.addChild (wordsTree, -1, nullptr);

    juce::ValueTree volTree ("VolumeNodes");
    for (const auto& n : volumeNodes)
    {
        juce::ValueTree nt ("Node");
        nt.setProperty ("t", n.timeNorm, nullptr);
        nt.setProperty ("db", n.gainDb, nullptr);
        volTree.addChild (nt, -1, nullptr);
    }
    root.addChild (volTree, -1, nullptr);
    return root;
}

void CyberMomentsEngine::loadMomentsState (const juce::ValueTree& state)
{
    if (! state.isValid() || ! state.hasType ("CyberMomentsData"))
        return;

    const juce::ScopedLock sl (dataLock);
    words.clear();
    int maxId = 0;

    if (auto wordsTree = state.getChildWithName ("Words"); wordsTree.isValid())
    {
        for (int i = 0; i < wordsTree.getNumChildren(); ++i)
        {
            auto wt = wordsTree.getChild (i);
            WordMoment w;
            w.id = static_cast<int>(wt.getProperty ("id", i + 1));
            w.text = wt.getProperty ("text", "Word").toString();
            w.startNorm = static_cast<float>(wt.getProperty ("s", 0.0f));
            w.endNorm   = static_cast<float>(wt.getProperty ("e", 0.1f));
            w.lineBreakAfter = static_cast<bool>(wt.getProperty ("br", false));
            w.fxStack = createDefaultEffectStack();

            for (int c = 0; c < wt.getNumChildren(); ++c)
            {
                auto st = wt.getChild (c);
                int t = juce::jlimit (0, kNumEffects - 1, static_cast<int>(st.getProperty ("type", 0)));
                auto& slot = w.fxStack[static_cast<size_t>(t)];
                slot.enabled = true;
                slot.param1  = static_cast<float>(st.getProperty ("p1", 0.5f));
                slot.param2  = static_cast<float>(st.getProperty ("p2", 0.5f));
                slot.mix     = static_cast<float>(st.getProperty ("mix", 0.7f));
                slot.levelDb = static_cast<float>(st.getProperty ("lvl", 0.0f));
                slot.mode    = static_cast<int>(st.getProperty ("mode", 0));
                slot.keyRoot = static_cast<int>(st.getProperty ("key", 0));
            }
            words.push_back (w);
            if (w.id > maxId) maxId = w.id;
        }
    }
    nextWordId = maxId + 1;

    volumeNodes.clear();
    if (auto volTree = state.getChildWithName ("VolumeNodes"); volTree.isValid())
    {
        for (int i = 0; i < volTree.getNumChildren(); ++i)
        {
            auto nt = volTree.getChild (i);
            volumeNodes.push_back ({
                juce::jlimit (0.0f, 1.0f, static_cast<float>(nt.getProperty ("t", 0.0f))),
                juce::jlimit (-24.0f, 12.0f, static_cast<float>(nt.getProperty ("db", 0.0f)))
            });
        }
    }
    if (volumeNodes.empty())
    {
        volumeNodes.push_back ({ 0.0f, 0.0f });
        volumeNodes.push_back ({ 1.0f, 0.0f });
    }
}

} // namespace cyber

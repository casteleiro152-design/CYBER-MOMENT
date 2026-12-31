#include "WhisperTranscriber.h"
#include "whisper.h"
#include <cmath>
#include <thread>

namespace cyber
{

WhisperTranscriber::WhisperTranscriber()
    : juce::Thread ("CyberWhisperThread")
{
    autoDetectDefaultModel();
}

WhisperTranscriber::~WhisperTranscriber()
{
    stopThread (4000);
}

void WhisperTranscriber::autoDetectDefaultModel()
{
    auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                    .getChildFile ("CyberPainterModels");
    docs.createDirectory();

    const char* candidates[] = {
        "ggml-base.bin",
        "ggml-tiny.bin",
        "ggml-small.bin",
        "ggml-base.en.bin",
        "ggml-tiny.en.bin"
    };

    for (const char* name : candidates)
    {
        auto f = docs.getChildFile (name);
        if (f.existsAsFile() && f.getSize() > 1024 * 1024)
        {
            setModelFile (f);
            return;
        }
    }
}

void WhisperTranscriber::setModelFile (const juce::File& file)
{
    const juce::ScopedLock sl (lock);
    if (file.existsAsFile())
    {
        modelFile = file;
        statusText = "MODELO LISTO: " + file.getFileName();
    }
}

juce::File WhisperTranscriber::getModelFile() const
{
    const juce::ScopedLock sl (lock);
    return modelFile;
}

bool WhisperTranscriber::hasValidModel() const
{
    const juce::ScopedLock sl (lock);
    return modelFile.existsAsFile() && modelFile.getSize() > 1024 * 1024;
}

void WhisperTranscriber::setLanguageCode (const juce::String& langCode)
{
    const juce::ScopedLock sl (lock);
    languageCode = langCode;
}

juce::String WhisperTranscriber::getStatusText() const
{
    const juce::ScopedLock sl (lock);
    return statusText;
}

std::vector<float> WhisperTranscriber::resampleTo16kHz (const std::vector<float>& input, double srcRate)
{
    if (input.empty() || srcRate <= 0.0)
        return {};

    if (std::abs (srcRate - 16000.0) < 1.0)
        return input;

    const double ratio = 16000.0 / srcRate;
    const size_t outLen = static_cast<size_t>(std::max (1.0, std::floor (static_cast<double>(input.size()) * ratio)));
    std::vector<float> out (outLen, 0.0f);

    for (size_t i = 0; i < outLen; ++i)
    {
        double srcPos = static_cast<double>(i) / ratio;
        size_t i0 = static_cast<size_t>(srcPos);
        size_t i1 = juce::jmin (input.size() - 1, i0 + 1);
        float frac = static_cast<float>(srcPos - static_cast<double>(i0));
        out[i] = input[i0] * (1.0f - frac) + input[i1] * frac;
    }
    return out;
}

void WhisperTranscriber::startTranscription (const std::vector<float>& monoAudio,
                                             double sourceSampleRate,
                                             std::function<void(std::vector<WordMoment>, juce::String)> onFinishedCallback)
{
    if (busy.load() || monoAudio.empty())
        return;

    stopThread (2000);
    {
        const juce::ScopedLock sl (lock);
        pendingAudio = monoAudio;
        pendingSampleRate = sourceSampleRate;
        finishedCb = std::move (onFinishedCallback);
        statusText = "TRANSCRIBIENDO VOZ (WHISPER IA)...";
    }
    busy.store (true);
    startThread();
}

void WhisperTranscriber::run()
{
    juce::File localModel;
    juce::String localLang;
    std::vector<float> localAudio;
    double localSr = 44100.0;
    std::function<void(std::vector<WordMoment>, juce::String)> localCb;

    {
        const juce::ScopedLock sl (lock);
        localModel = modelFile;
        localLang  = languageCode;
        localAudio = pendingAudio;
        localSr    = pendingSampleRate;
        localCb    = finishedCb;
    }

    std::vector<WordMoment> resultWords;
    juce::String finalMsg;

    if (! localModel.existsAsFile())
    {
        finalMsg = "MODELO NO ENCONTRADO (CARGA ggml-tiny.bin)";
    }
    else
    {
        auto pcm16k = resampleTo16kHz (localAudio, localSr);
        const float totalDurationSec = juce::jmax (0.01f, static_cast<float>(pcm16k.size()) / 16000.0f);

        whisper_context_params cparams = whisper_context_default_params();
        cparams.use_gpu = false;

        whisper_context* ctx = whisper_init_from_file_with_params (localModel.getFullPathName().toRawUTF8(), cparams);
        if (ctx == nullptr)
        {
            finalMsg = "ERROR AL CARGAR MODELO WHISPER";
        }
        else
        {
            whisper_full_params wparams = whisper_full_default_params (WHISPER_SAMPLING_GREEDY);
            wparams.print_progress   = false;
            wparams.print_special    = false;
            wparams.print_realtime   = false;
            wparams.print_timestamps = false;
            wparams.token_timestamps = true;
            wparams.split_on_word    = true;
            wparams.n_threads        = juce::jlimit (1, 8, static_cast<int>(std::thread::hardware_concurrency()));

            std::string langStd = localLang.toStdString();
            wparams.language = (langStd == "auto" || langStd.empty()) ? "auto" : langStd.c_str();

            int rc = whisper_full (ctx, wparams, pcm16k.data(), static_cast<int>(pcm16k.size()));
            if (rc != 0)
            {
                finalMsg = "ERROR DE TRANSCRIPCION WHISPER";
            }
            else
            {
                const int nSegs = whisper_full_n_segments (ctx);
                int nextId = 1;
                const whisper_token eotToken = whisper_token_eot (ctx);

                for (int s = 0; s < nSegs; ++s)
                {
                    const int nToks = whisper_full_n_tokens (ctx, s);
                    const float segT0 = static_cast<float>(whisper_full_get_segment_t0 (ctx, s)) * 0.01f;
                    const float segT1 = static_cast<float>(whisper_full_get_segment_t1 (ctx, s)) * 0.01f;

                    for (int t = 0; t < nToks; ++t)
                    {
                        auto tdata = whisper_full_get_token_data (ctx, s, t);
                        if (tdata.id >= eotToken)
                            continue;

                        const char* rawTxt = whisper_full_get_token_text (ctx, s, t);
                        if (rawTxt == nullptr)
                            continue;

                        juce::String tokStr = juce::String::fromUTF8 (rawTxt);
                        if (tokStr.trim().isEmpty() || tokStr.startsWith ("[") || tokStr.startsWith ("<|"))
                            continue;

                        float t0 = static_cast<float>(tdata.t0) * 0.01f;
                        float t1 = static_cast<float>(tdata.t1) * 0.01f;
                        if (t1 <= t0)
                        {
                            float frac0 = static_cast<float>(t) / static_cast<float>(juce::jmax (1, nToks));
                            float frac1 = static_cast<float>(t + 1) / static_cast<float>(juce::jmax (1, nToks));
                            t0 = segT0 + frac0 * (segT1 - segT0);
                            t1 = segT0 + frac1 * (segT1 - segT0);
                        }

                        bool startsNewWord = tokStr.startsWithChar (' ') || resultWords.empty() || t == 0;
                        juce::String cleaned = tokStr.trim();

                        if (! startsNewWord && ! resultWords.empty())
                        {
                            resultWords.back().text += cleaned;
                            resultWords.back().endNorm = juce::jlimit (resultWords.back().startNorm + 0.005f, 1.0f,
                                                                       t1 / totalDurationSec);
                        }
                        else if (cleaned.isNotEmpty())
                        {
                            WordMoment wm;
                            wm.id = nextId++;
                            wm.text = cleaned;
                            wm.startNorm = juce::jlimit (0.0f, 0.99f, t0 / totalDurationSec);
                            wm.endNorm   = juce::jlimit (wm.startNorm + 0.005f, 1.0f, t1 / totalDurationSec);
                            wm.lineBreakAfter = false;
                            wm.fxStack = CyberMomentsEngine::createDefaultEffectStack();
                            resultWords.push_back (wm);
                        }
                    }

                    if (! resultWords.empty())
                        resultWords.back().lineBreakAfter = true;
                }

                finalMsg = "TRANSCRITAS " + juce::String (static_cast<int>(resultWords.size())) + " PALABRAS";
            }

            whisper_free (ctx);
        }
    }

    {
        const juce::ScopedLock sl (lock);
        statusText = finalMsg;
    }
    busy.store (false);

    if (localCb)
    {
        juce::MessageManager::callAsync ([cb = std::move (localCb), wordsOut = std::move (resultWords), msg = finalMsg]() mutable
        {
            cb (std::move (wordsOut), msg);
        });
    }
}

} // namespace cyber

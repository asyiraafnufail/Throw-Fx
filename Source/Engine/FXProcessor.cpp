#include "FXProcessor.h"

#include <algorithm>
#include <cmath>

juce::StringArray FXProcessor::getDivisionNames()
{
    return {
        "1/32", "1/16", "1/16T",
        "1/8",  "1/8T", "1/8D",
        "1/4",  "1/4T", "1/4D",
        "1/2",  "1/2D", "1 Bar"
    };
}

double FXProcessor::getBeatsForDivision (int index) noexcept
{
    switch (index)
    {
        case 0:  return 0.125;          // 1/32
        case 1:  return 0.25;           // 1/16
        case 2:  return 1.0 / 6.0;      // 1/16T
        case 3:  return 0.5;            // 1/8
        case 4:  return 1.0 / 3.0;      // 1/8T
        case 5:  return 0.75;           // 1/8D
        case 6:  return 1.0;            // 1/4
        case 7:  return 2.0 / 3.0;      // 1/4T
        case 8:  return 1.5;            // 1/4D
        case 9:  return 2.0;            // 1/2
        case 10: return 3.0;            // 1/2D
        case 11: return 4.0;            // 1 Bar
        default: return 1.0;
    }
}

void FXProcessor::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto safeBlock = std::max (512, maxBlockSize);

    maxDelaySamples = std::max (4096, static_cast<int> (std::ceil (currentSampleRate * 4.5)));
    maxPreDelaySamples = std::max (512, static_cast<int> (std::ceil (currentSampleRate * 0.05)));

    juce::dsp::ProcessSpec monoSpec;
    monoSpec.sampleRate = currentSampleRate;
    monoSpec.maximumBlockSize = static_cast<juce::uint32> (safeBlock);
    monoSpec.numChannels = 1;

    delayLineL.setMaximumDelayInSamples (maxDelaySamples);
    delayLineR.setMaximumDelayInSamples (maxDelaySamples);
    delayLineL.prepare (monoSpec);
    delayLineR.prepare (monoSpec);

    revPreDelayL.setMaximumDelayInSamples (maxPreDelaySamples);
    revPreDelayR.setMaximumDelayInSamples (maxPreDelaySamples);
    revPreDelayL.prepare (monoSpec);
    revPreDelayR.prepare (monoSpec);

    lowCutL.prepare (monoSpec);
    lowCutR.prepare (monoSpec);
    lowCutL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowCutR.setType (juce::dsp::StateVariableTPTFilterType::highpass);

    highCutL.prepare (monoSpec);
    highCutR.prepare (monoSpec);
    highCutL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    highCutR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    revLowCutL.prepare (monoSpec);
    revLowCutR.prepare (monoSpec);
    revLowCutL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    revLowCutR.setType (juce::dsp::StateVariableTPTFilterType::highpass);

    revHighCutL.prepare (monoSpec);
    revHighCutR.prepare (monoSpec);
    revHighCutL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    revHighCutR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    juce::dsp::ProcessSpec stereoSpec;
    stereoSpec.sampleRate = currentSampleRate;
    stereoSpec.maximumBlockSize = static_cast<juce::uint32> (safeBlock);
    stereoSpec.numChannels = 2;

    reverb.prepare (stereoSpec);
    reverbScratch.setSize (2, safeBlock, false, true, false);

    smoothedDelaySamples.reset (currentSampleRate, 0.03);
    reset();
}

void FXProcessor::reset()
{
    delayLineL.reset();
    delayLineR.reset();
    revPreDelayL.reset();
    revPreDelayR.reset();
    lowCutL.reset();
    lowCutR.reset();
    highCutL.reset();
    highCutR.reset();
    revLowCutL.reset();
    revLowCutR.reset();
    revHighCutL.reset();
    revHighCutR.reset();
    reverb.reset();
    reverbScratch.clear();
    delayInitialized = false;
}

float FXProcessor::echoWarmth (float sample) noexcept
{
    constexpr float drive = 1.35f;
    static const float norm = 1.0f / std::tanh (drive);
    return std::tanh (sample * drive) * norm;
}

float FXProcessor::softClipSafety (float sample) noexcept
{
    constexpr float threshold = 0.92f;
    const auto absVal = std::abs (sample);
    if (absVal <= threshold)
        return sample;

    const auto excess = absVal - threshold;
    const auto headroom = 1.0f - threshold;
    const auto limited = threshold + headroom * std::tanh (excess / headroom);
    return sample >= 0.0f ? limited : -limited;
}

double FXProcessor::computeDynamicTailSeconds (const FXParameters& params, double minTailSeconds) noexcept
{
    double needed = 0.0;

    if (params.echoEnabled)
    {
        const auto bpm = std::clamp (params.hostBpm, 20.0, 300.0);
        const auto delaySec = (60.0 / bpm) * getBeatsForDivision (params.delayDivisionIndex);
        const auto fb = std::clamp (static_cast<double> (params.delayFeedback), 0.0, 0.92);

        // Estimate repeats until -60 dB (0.001)
        double echoDecaySec = delaySec * 2.0;
        if (fb > 0.01)
            echoDecaySec = delaySec * (std::log (0.001) / std::log (fb));

        needed = std::max (needed, echoDecaySec);
    }

    if (params.reverbEnabled)
    {
        const auto revSec = 1.5 + static_cast<double> (std::clamp (params.reverbSize, 0.0f, 1.0f)) * 4.5 + 0.03;
        needed = std::max (needed, revSec);
    }

    if (! params.echoEnabled && ! params.reverbEnabled)
        return 0.0;

    return std::clamp (std::max (minTailSeconds, needed), minTailSeconds, 8.0);
}

void FXProcessor::applyFadeOut (juce::AudioBuffer<float>& buffer, double sampleRate, double fadeOutMs) noexcept
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 1)
        return;

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto fadeSamples = std::clamp (static_cast<int> (std::llround (safeRate * (fadeOutMs * 0.001))), 0, numSamples / 2);
    if (fadeSamples <= 1)
        return;

    constexpr double pi = 3.14159265358979323846;
    const auto denom = static_cast<double> (fadeSamples - 1);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int i = 0; i < fadeSamples; ++i)
        {
            const auto gain = static_cast<float> (0.5 * (1.0 - std::cos (pi * (static_cast<double> (i) / denom))));
            data[numSamples - 1 - i] *= gain;
        }
    }
}

void FXProcessor::process (juce::AudioBuffer<float>& buffer, const FXParameters& params)
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return;

    const auto maxChunk = std::max (1, reverbScratch.getNumSamples());
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    int offset = 0;
    while (offset < numSamples)
    {
        const auto chunk = std::min (maxChunk, numSamples - offset);
        processChunk (left + offset, right != nullptr ? right + offset : left + offset, chunk, params);
        offset += chunk;
    }
}

void FXProcessor::processChunk (float* left, float* right, int numSamples, const FXParameters& params)
{
    const auto bpm = std::clamp (params.hostBpm, 20.0, 300.0);
    const auto beats = getBeatsForDivision (params.delayDivisionIndex);
    const auto delaySec = (60.0 / bpm) * beats;
    const auto targetDelaySamples = std::clamp (static_cast<float> (delaySec * currentSampleRate),
                                                1.0f,
                                                static_cast<float> (maxDelaySamples - 2));

    if (! delayInitialized)
    {
        smoothedDelaySamples.setCurrentAndTargetValue (targetDelaySamples);
        delayInitialized = true;
    }
    else
    {
        smoothedDelaySamples.setTargetValue (targetDelaySamples);
    }

    const auto feedback = std::clamp (params.delayFeedback, 0.0f, 0.92f);
    const auto delayMix = params.echoEnabled ? std::clamp (params.delayMix, 0.0f, 1.0f) : 0.0f;
    const auto reverbMix = params.reverbEnabled ? std::clamp (params.reverbMix, 0.0f, 1.0f) : 0.0f;
    const auto lowCutHz = std::clamp (params.lowCutHz, 20.0f, static_cast<float> (currentSampleRate * 0.45));
    const auto highCutHz = std::clamp (params.highCutHz, lowCutHz + 50.0f, static_cast<float> (currentSampleRate * 0.48));

    lowCutL.setCutoffFrequency (lowCutHz);
    lowCutR.setCutoffFrequency (lowCutHz);
    highCutL.setCutoffFrequency (highCutHz);
    highCutR.setCutoffFrequency (highCutHz);

    revLowCutL.setCutoffFrequency (lowCutHz);
    revLowCutR.setCutoffFrequency (lowCutHz);
    revHighCutL.setCutoffFrequency (highCutHz);
    revHighCutR.setCutoffFrequency (highCutHz);

    const auto preDelaySamples = std::clamp (static_cast<float> (currentSampleRate * 0.025),
                                             1.0f,
                                             static_cast<float> (maxPreDelaySamples - 2));
    const auto outGain = juce::Decibels::decibelsToGain (std::clamp (params.outputGainDb, -12.0f, 6.0f));

    if (params.reverbEnabled)
    {
        juce::dsp::Reverb::Parameters revParams;
        revParams.roomSize = std::clamp (params.reverbSize, 0.0f, 1.0f);
        revParams.damping = 0.42f;
        revParams.wetLevel = 1.0f;
        revParams.dryLevel = 0.0f;
        revParams.width = 1.0f;
        revParams.freezeMode = 0.0f;
        reverb.setParameters (revParams);
    }

    auto* revL = reverbScratch.getWritePointer (0);
    auto* revR = reverbScratch.getWritePointer (1);

    const bool filterDirectOnly = params.filterEnabled && ! params.echoEnabled && ! params.reverbEnabled;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];
        const auto currentDelay = smoothedDelaySamples.getNextValue();

        float echoL = 0.0f;
        float echoR = 0.0f;

        if (params.echoEnabled)
        {
            const auto delL = delayLineL.popSample (0, currentDelay, true);
            const auto delR = delayLineR.popSample (0, currentDelay, true);

            const auto filtL = params.filterEnabled
                ? highCutL.processSample (0, lowCutL.processSample (0, delL))
                : delL;
            const auto filtR = params.filterEnabled
                ? highCutR.processSample (0, lowCutR.processSample (0, delR))
                : delR;

            if (params.pingPong)
            {
                const auto inMono = 0.5f * (inL + inR);
                delayLineL.pushSample (0, inMono + echoWarmth (filtR * feedback));
                delayLineR.pushSample (0, echoWarmth (filtL * feedback));
            }
            else
            {
                delayLineL.pushSample (0, inL + echoWarmth (filtL * feedback));
                delayLineR.pushSample (0, inR + echoWarmth (filtR * feedback));
            }

            echoL = filtL * delayMix;
            echoR = filtR * delayMix;
        }

        if (params.reverbEnabled)
        {
            auto srcL = inL + echoL;
            auto srcR = inR + echoR;

            if (params.filterEnabled)
            {
                srcL = revHighCutL.processSample (0, revLowCutL.processSample (0, srcL));
                srcR = revHighCutR.processSample (0, revLowCutR.processSample (0, srcR));
            }

            revPreDelayL.pushSample (0, srcL);
            revPreDelayR.pushSample (0, srcR);
            revL[i] = revPreDelayL.popSample (0, preDelaySamples, true);
            revR[i] = revPreDelayR.popSample (0, preDelaySamples, true);
        }

        if (filterDirectOnly)
        {
            const auto filtL = highCutL.processSample (0, lowCutL.processSample (0, inL));
            const auto filtR = highCutR.processSample (0, lowCutR.processSample (0, inR));
            left[i] = softClipSafety (filtL * outGain);
            right[i] = softClipSafety (filtR * outGain);
        }
        else
        {
            left[i] = (params.wetOnly ? 0.0f : inL) + echoL;
            right[i] = (params.wetOnly ? 0.0f : inR) + echoR;
        }
    }

    if (params.reverbEnabled)
    {
        float* revChannels[2] = { revL, revR };
        juce::dsp::AudioBlock<float> revBlock (revChannels, 2, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> revCtx (revBlock);
        reverb.process (revCtx);

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = softClipSafety ((left[i] + revL[i] * reverbMix) * outGain);
            right[i] = softClipSafety ((right[i] + revR[i] * reverbMix) * outGain);
        }
    }
    else if (! filterDirectOnly)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = softClipSafety (left[i] * outGain);
            right[i] = softClipSafety (right[i] * outGain);
        }
    }
}

void FXProcessor::autoTrimTrailingSilence (juce::AudioBuffer<float>& buffer,
                                           double sampleRate,
                                           float threshold)
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const auto numChannels = buffer.getNumChannels();
    int end = 0;
    for (int i = numSamples - 1; i >= 0; --i)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peak = std::max (peak, std::abs (buffer.getSample (ch, i)));
        if (peak > threshold)
        {
            end = i;
            break;
        }
    }

    const auto padSamples = static_cast<int> (std::llround ((sampleRate > 0.0 ? sampleRate : 44100.0) * 0.02));
    end = std::min (numSamples - 1, end + padSamples);

    const auto trimmedLen = std::max (1, end + 1);
    if (trimmedLen == numSamples)
        return;

    juce::AudioBuffer<float> trimmed (numChannels, trimmedLen);
    for (int ch = 0; ch < numChannels; ++ch)
        trimmed.copyFrom (ch, 0, buffer, ch, 0, trimmedLen);

    buffer = std::move (trimmed);
    applyFadeOut (buffer, sampleRate, 10.0);
}

juce::AudioBuffer<float> FXProcessor::renderOffline (const juce::AudioBuffer<float>& inputSlice,
                                                     double sampleRate,
                                                     const FXParameters& params,
                                                     double minTailSeconds,
                                                     std::atomic<bool>* shouldCancel)
{
    if (inputSlice.getNumSamples() <= 0)
        return {};

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto tailSeconds = computeDynamicTailSeconds (params, minTailSeconds);
    const auto tailSamples = static_cast<int> (std::llround (safeRate * tailSeconds));

    juce::AudioBuffer<float> renderBuf (2, inputSlice.getNumSamples() + tailSamples);
    renderBuf.clear();
    renderBuf.copyFrom (0, 0, inputSlice, 0, 0, inputSlice.getNumSamples());
    renderBuf.copyFrom (1, 0, inputSlice, inputSlice.getNumChannels() > 1 ? 1 : 0, 0, inputSlice.getNumSamples());

    FXProcessor localFX;
    constexpr int kChunkSize = 512;
    localFX.prepare (safeRate, kChunkSize);

    const auto totalSamples = renderBuf.getNumSamples();
    int offset = 0;
    while (offset < totalSamples)
    {
        if (shouldCancel != nullptr && shouldCancel->load (std::memory_order_acquire))
            return {};

        const auto chunk = std::min (kChunkSize, totalSamples - offset);
        juce::AudioBuffer<float> view (renderBuf.getArrayOfWritePointers(), 2, offset, chunk);
        localFX.process (view, params);
        offset += chunk;
    }

    autoTrimTrailingSilence (renderBuf, safeRate, 0.001f);
    return renderBuf;
}

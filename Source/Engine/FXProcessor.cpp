#include "FXProcessor.h"

#include <algorithm>
#include <cmath>

juce::StringArray FXProcessor::getDivisionNames()
{
    return { "1/16", "1/8", "1/8T", "1/4", "1/4D", "1/2" };
}

double FXProcessor::getBeatsForDivision (int index) noexcept
{
    switch (index)
    {
        case 0: return 0.25;         // 1/16
        case 1: return 0.5;          // 1/8
        case 2: return 1.0 / 3.0;    // 1/8T
        case 3: return 1.0;          // 1/4
        case 4: return 1.5;          // 1/4D
        case 5: return 2.0;          // 1/2
        default: return 1.0;
    }
}

void FXProcessor::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto safeBlock = std::max (512, maxBlockSize);

    maxDelaySamples = std::max (4096, static_cast<int> (std::ceil (currentSampleRate * 4.0)));

    juce::dsp::ProcessSpec monoSpec;
    monoSpec.sampleRate = currentSampleRate;
    monoSpec.maximumBlockSize = static_cast<juce::uint32> (safeBlock);
    monoSpec.numChannels = 1;

    delayLineL.setMaximumDelayInSamples (maxDelaySamples);
    delayLineR.setMaximumDelayInSamples (maxDelaySamples);
    delayLineL.prepare (monoSpec);
    delayLineR.prepare (monoSpec);

    lowCutL.prepare (monoSpec);
    lowCutR.prepare (monoSpec);
    lowCutL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowCutR.setType (juce::dsp::StateVariableTPTFilterType::highpass);

    highCutL.prepare (monoSpec);
    highCutR.prepare (monoSpec);
    highCutL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    highCutR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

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
    lowCutL.reset();
    lowCutR.reset();
    highCutL.reset();
    highCutR.reset();
    reverb.reset();
    reverbScratch.clear();
    delayInitialized = false;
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
    const auto delayMix = std::clamp (params.delayMix, 0.0f, 1.0f);
    const auto reverbMix = std::clamp (params.reverbMix, 0.0f, 1.0f);
    const auto lowCutHz = std::clamp (params.lowCutHz, 20.0f, static_cast<float> (currentSampleRate * 0.45));
    const auto highCutHz = std::clamp (params.highCutHz, lowCutHz + 50.0f, static_cast<float> (currentSampleRate * 0.48));

    lowCutL.setCutoffFrequency (lowCutHz);
    lowCutR.setCutoffFrequency (lowCutHz);
    highCutL.setCutoffFrequency (highCutHz);
    highCutR.setCutoffFrequency (highCutHz);

    juce::dsp::Reverb::Parameters revParams;
    revParams.roomSize = std::clamp (params.reverbSize, 0.0f, 1.0f);
    revParams.damping = std::clamp (params.reverbDamping, 0.0f, 1.0f);
    revParams.wetLevel = 1.0f;
    revParams.dryLevel = 0.0f;
    revParams.width = 1.0f;
    revParams.freezeMode = 0.0f;
    reverb.setParameters (revParams);

    auto* revL = reverbScratch.getWritePointer (0);
    auto* revR = reverbScratch.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right[i];
        const auto currentDelay = smoothedDelaySamples.getNextValue();

        const auto delL = delayLineL.popSample (0, currentDelay, true);
        const auto delR = delayLineR.popSample (0, currentDelay, true);

        // Filter the delayed signal so repeats stay clean and warm
        const auto filtL = highCutL.processSample (0, lowCutL.processSample (0, delL));
        const auto filtR = highCutR.processSample (0, lowCutR.processSample (0, delR));

        if (params.pingPong)
        {
            const auto inMono = 0.5f * (inL + inR);
            delayLineL.pushSample (0, inMono + filtR * feedback);
            delayLineR.pushSample (0, filtL * feedback);
        }
        else
        {
            delayLineL.pushSample (0, inL + filtL * feedback);
            delayLineR.pushSample (0, inR + filtR * feedback);
        }

        const auto echoL = filtL * delayMix;
        const auto echoR = filtR * delayMix;

        revL[i] = inL + echoL;
        revR[i] = inR + echoR;

        // Temporarily store echo in output buffer so reverb pass can be summed after
        left[i] = (params.wetOnly ? 0.0f : inL) + echoL;
        right[i] = (params.wetOnly ? 0.0f : inR) + echoR;
    }

    {
        float* revChannels[2] = { revL, revR };
        juce::dsp::AudioBlock<float> revBlock (revChannels, 2, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> revCtx (revBlock);
        reverb.process (revCtx);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = softClipSafety (left[i] + revL[i] * reverbMix);
        right[i] = softClipSafety (right[i] + revR[i] * reverbMix);
    }
}

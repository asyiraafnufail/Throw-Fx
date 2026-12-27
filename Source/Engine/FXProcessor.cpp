#include "FXProcessor.h"

#include <algorithm>
#include <cmath>

juce::StringArray FXProcessor::getModeNames()
{
    return { "Throw", "Stutter", "Sweep", "Tape Stop" };
}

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

juce::StringArray FXProcessor::getSweepLengthNames()
{
    return { "1/4", "1/2", "1 Bar", "2 Bars" };
}

double FXProcessor::getBeatsForSweepLength (int index) noexcept
{
    switch (index)
    {
        case 0: return 1.0;  // 1/4 (1 beat)
        case 1: return 2.0;  // 1/2 (2 beats)
        case 2: return 4.0;  // 1 Bar
        case 3: return 8.0;  // 2 Bars
        default: return 4.0;
    }
}

void FXProcessor::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto safeBlock = std::max (512, maxBlockSize);

    maxDelaySamples = std::max (4096, static_cast<int> (std::ceil (currentSampleRate * 4.5)));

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

float FXProcessor::readLinearSample (const float* data, int numSamples, double pos) noexcept
{
    if (numSamples <= 0 || pos < 0.0 || pos >= static_cast<double> (numSamples))
        return 0.0f;

    const auto idx = static_cast<int> (pos);
    const auto nextIdx = std::min (idx + 1, numSamples - 1);
    const auto frac = static_cast<float> (pos - static_cast<double> (idx));
    return data[idx] + frac * (data[nextIdx] - data[idx]);
}

void FXProcessor::reverseBuffer (juce::AudioBuffer<float>& buffer) noexcept
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 1)
        return;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        std::reverse (data, data + numSamples);
    }
}

void FXProcessor::applyEdgeFade (juce::AudioBuffer<float>& buffer,
                                 double sampleRate,
                                 double fadeInMs,
                                 double fadeOutMs) noexcept
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 1)
        return;

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto fadeInSamples = std::clamp (static_cast<int> (std::llround (safeRate * (fadeInMs * 0.001))), 0, numSamples / 2);
    const auto fadeOutSamples = std::clamp (static_cast<int> (std::llround (safeRate * (fadeOutMs * 0.001))), 0, numSamples / 2);

    constexpr double pi = 3.14159265358979323846;

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* data = buffer.getWritePointer (ch);

        if (fadeInSamples > 1)
        {
            const auto denom = static_cast<double> (fadeInSamples - 1);
            for (int i = 0; i < fadeInSamples; ++i)
            {
                const auto gain = static_cast<float> (0.5 * (1.0 - std::cos (pi * (static_cast<double> (i) / denom))));
                data[i] *= gain;
            }
        }

        if (fadeOutSamples > 1)
        {
            const auto denom = static_cast<double> (fadeOutSamples - 1);
            for (int i = 0; i < fadeOutSamples; ++i)
            {
                const auto gain = static_cast<float> (0.5 * (1.0 - std::cos (pi * (static_cast<double> (i) / denom))));
                data[numSamples - 1 - i] *= gain;
            }
        }
    }
}

void FXProcessor::normalizePeak (juce::AudioBuffer<float>& buffer, float targetPeak, float maxGain) noexcept
{
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    float peak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        peak = std::max (peak, buffer.getMagnitude (ch, 0, numSamples));

    if (peak < 1e-5f)
        return;

    const auto gain = std::min (maxGain, targetPeak / peak);
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            data[i] = softClipSafety (data[i] * gain);
    }
}

void FXProcessor::applyTapeStop (juce::AudioBuffer<float>& buffer, double sampleRate, float curve)
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 8)
        return;

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto exponent = 0.7 + static_cast<double> (std::clamp (curve, 0.0f, 1.0f)) * 2.3;

    juce::AudioBuffer<float> output (2, numSamples);
    const auto* srcL = buffer.getReadPointer (0);
    const auto* srcR = buffer.getReadPointer (1);
    auto* dstL = output.getWritePointer (0);
    auto* dstR = output.getWritePointer (1);

    double readPos = 0.0;
    const auto denom = static_cast<double> (std::max (1, numSamples - 1));

    for (int i = 0; i < numSamples; ++i)
    {
        const auto progress = static_cast<double> (i) / denom;
        const auto speed = std::pow (std::max (0.0, 1.0 - progress), exponent);

        dstL[i] = readLinearSample (srcL, numSamples, readPos);
        dstR[i] = readLinearSample (srcR, numSamples, readPos);

        readPos += speed;
        if (readPos >= static_cast<double> (numSamples - 1))
            readPos = static_cast<double> (numSamples - 1);
    }

    applyEdgeFade (output, safeRate, 2.0, 15.0);
    buffer = std::move (output);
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

    if (params.reverbEnabled)
    {
        juce::dsp::Reverb::Parameters revParams;
        revParams.roomSize = std::clamp (params.reverbSize, 0.0f, 1.0f);
        revParams.damping = 0.42f; // clean, musical vocal damping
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
                delayLineL.pushSample (0, inMono + filtR * feedback);
                delayLineR.pushSample (0, filtL * feedback);
            }
            else
            {
                delayLineL.pushSample (0, inL + filtL * feedback);
                delayLineR.pushSample (0, inR + filtR * feedback);
            }

            echoL = filtL * delayMix;
            echoR = filtR * delayMix;
        }

        if (params.reverbEnabled)
        {
            auto srcL = inL + echoL;
            auto srcR = inR + echoR;

            if (params.filterEnabled && ! params.echoEnabled)
            {
                srcL = highCutL.processSample (0, lowCutL.processSample (0, srcL));
                srcR = highCutR.processSample (0, lowCutR.processSample (0, srcR));
            }

            revL[i] = srcL;
            revR[i] = srcR;
        }

        if (filterDirectOnly)
        {
            const auto filtL = highCutL.processSample (0, lowCutL.processSample (0, inL));
            const auto filtR = highCutR.processSample (0, lowCutR.processSample (0, inR));
            left[i] = softClipSafety (filtL);
            right[i] = softClipSafety (filtR);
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
            left[i] = softClipSafety (left[i] + revL[i] * reverbMix);
            right[i] = softClipSafety (right[i] + revR[i] * reverbMix);
        }
    }
    else if (! filterDirectOnly)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = softClipSafety (left[i]);
            right[i] = softClipSafety (right[i]);
        }
    }
}

juce::AudioBuffer<float> FXProcessor::buildStutterBuffer (const juce::AudioBuffer<float>& source,
                                                          double sampleRate,
                                                          const FXParameters& params)
{
    const auto srcSamples = source.getNumSamples();
    if (srcSamples <= 0)
        return {};

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto bpm = std::clamp (params.hostBpm, 20.0, 300.0);
    const auto stepBeats = getBeatsForDivision (params.stutterRateIndex);
    const auto stepSamples = std::max (64, static_cast<int> (std::llround ((60.0 / bpm) * stepBeats * safeRate)));
    const auto repeats = std::clamp (params.stutterRepeats, 2, 16);
    const auto fadeIn = std::clamp (params.stutterFadeIn, 0.0f, 1.0f);

    const auto totalSamples = stepSamples * repeats;
    juce::AudioBuffer<float> out (2, totalSamples);
    out.clear();

    const auto copyLen = std::min (stepSamples, srcSamples);
    const auto microFadeSamples = std::clamp (static_cast<int> (std::llround (safeRate * 0.003)), 0, copyLen / 2);
    constexpr double pi = 3.14159265358979323846;

    for (int r = 0; r < repeats; ++r)
    {
        const auto rampPos = repeats > 1 ? static_cast<float> (r) / static_cast<float> (repeats - 1) : 1.0f;
        const auto repGain = (1.0f - fadeIn) + fadeIn * (0.15f + 0.85f * rampPos);
        const auto dstOffset = r * stepSamples;

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* src = source.getReadPointer (ch);
            auto* dst = out.getWritePointer (ch) + dstOffset;

            for (int i = 0; i < copyLen; ++i)
            {
                float env = 1.0f;
                if (microFadeSamples > 1)
                {
                    if (i < microFadeSamples)
                    {
                        const auto t = static_cast<double> (i) / static_cast<double> (microFadeSamples - 1);
                        env = static_cast<float> (0.5 * (1.0 - std::cos (pi * t)));
                    }
                    else if (i >= copyLen - microFadeSamples)
                    {
                        const auto idx = copyLen - 1 - i;
                        const auto t = static_cast<double> (idx) / static_cast<double> (microFadeSamples - 1);
                        env = static_cast<float> (0.5 * (1.0 - std::cos (pi * t)));
                    }
                }
                dst[i] = src[i] * repGain * env;
            }
        }
    }

    return out;
}

void FXProcessor::autoTrimSilence (juce::AudioBuffer<float>& buffer,
                                   double sampleRate,
                                   bool trimLeading,
                                   bool trimTrailing,
                                   float threshold)
{
    const auto numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const auto numChannels = buffer.getNumChannels();
    int start = 0;
    int end = numSamples - 1;

    if (trimLeading)
    {
        start = numSamples - 1;
        for (int i = 0; i < numSamples; ++i)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                peak = std::max (peak, std::abs (buffer.getSample (ch, i)));
            if (peak > threshold)
            {
                start = i;
                break;
            }
        }
    }

    if (trimTrailing)
    {
        end = start;
        for (int i = numSamples - 1; i >= start; --i)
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
    }

    const auto padSamples = static_cast<int> (std::llround ((sampleRate > 0.0 ? sampleRate : 44100.0) * 0.02));
    if (trimLeading)
        start = std::max (0, start - padSamples);
    if (trimTrailing)
        end = std::min (numSamples - 1, end + padSamples);

    const auto trimmedLen = std::max (1, end - start + 1);
    if (trimmedLen == numSamples)
        return;

    juce::AudioBuffer<float> trimmed (numChannels, trimmedLen);
    for (int ch = 0; ch < numChannels; ++ch)
        trimmed.copyFrom (ch, 0, buffer, ch, start, trimmedLen);

    buffer = std::move (trimmed);
    applyEdgeFade (buffer, sampleRate, trimLeading ? 5.0 : 0.0, trimTrailing ? 5.0 : 0.0);
}

juce::AudioBuffer<float> FXProcessor::renderOffline (const juce::AudioBuffer<float>& inputSlice,
                                                     double sampleRate,
                                                     const FXParameters& params,
                                                     double tailSeconds,
                                                     std::atomic<bool>* shouldCancel)
{
    if (inputSlice.getNumSamples() <= 0)
        return {};

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    juce::AudioBuffer<float> work;
    work.setSize (2, inputSlice.getNumSamples());
    work.copyFrom (0, 0, inputSlice, 0, 0, inputSlice.getNumSamples());
    work.copyFrom (1, 0, inputSlice, inputSlice.getNumChannels() > 1 ? 1 : 0, 0, inputSlice.getNumSamples());

    if (params.reverseInput)
        reverseBuffer (work);

    if (shouldCancel != nullptr && shouldCancel->load (std::memory_order_acquire))
        return {};

    auto effectiveParams = params;
    const bool isStutter  = (params.modeIndex == 1);
    const bool isSweep    = (params.modeIndex == 2);
    const bool isTapeStop = (params.modeIndex == 3);

    // ---- BPM-locked, auto-normalized Pre-Vocal Sweep ----
    if (isSweep)
    {
        const auto bpm = std::clamp (params.hostBpm, 20.0, 300.0);
        const auto targetBeats = getBeatsForSweepLength (params.sweepLengthIndex);
        const auto targetSamples = std::max (512, static_cast<int> (std::llround ((60.0 / bpm) * targetBeats * safeRate)));

        reverseBuffer (work);

        const auto extraPad = static_cast<int> (std::ceil (safeRate * 1.0));
        const auto renderLen = targetSamples + work.getNumSamples() + extraPad;

        juce::AudioBuffer<float> sweepBuf (2, renderLen);
        sweepBuf.clear();
        sweepBuf.copyFrom (0, 0, work, 0, 0, work.getNumSamples());
        sweepBuf.copyFrom (1, 0, work, 1, 0, work.getNumSamples());

        effectiveParams.wetOnly = true;
        effectiveParams.reverbEnabled = true;
        effectiveParams.reverbMix = 1.0f;

        FXProcessor localFX;
        constexpr int kChunkSize = 512;
        localFX.prepare (safeRate, kChunkSize);

        int offset = 0;
        while (offset < renderLen)
        {
            if (shouldCancel != nullptr && shouldCancel->load (std::memory_order_acquire))
                return {};

            const auto chunk = std::min (kChunkSize, renderLen - offset);
            juce::AudioBuffer<float> view (sweepBuf.getArrayOfWritePointers(), 2, offset, chunk);
            localFX.process (view, effectiveParams);
            offset += chunk;
        }

        reverseBuffer (sweepBuf);

        // Slice EXACTLY targetSamples aligned to the peak at the end so it snaps cleanly to FL Studio's grid.
        const auto sliceStart = std::max (0, sweepBuf.getNumSamples() - targetSamples);
        juce::AudioBuffer<float> exactSweep (2, targetSamples);
        exactSweep.clear();
        const auto avail = std::min (targetSamples, sweepBuf.getNumSamples() - sliceStart);
        exactSweep.copyFrom (0, targetSamples - avail, sweepBuf, 0, sliceStart, avail);
        exactSweep.copyFrom (1, targetSamples - avail, sweepBuf, 1, sliceStart, avail);

        // Exponential swell envelope from silence into the peak.
        const auto exponent = 1.0 + static_cast<double> (std::clamp (params.sweepCurve, 0.0f, 1.0f)) * 3.0;
        const auto denom = static_cast<double> (std::max (1, targetSamples - 1));
        for (int i = 0; i < targetSamples; ++i)
        {
            const auto t = static_cast<double> (i) / denom;
            const auto env = static_cast<float> (std::pow (t, exponent));
            exactSweep.setSample (0, i, exactSweep.getSample (0, i) * env);
            exactSweep.setSample (1, i, exactSweep.getSample (1, i) * env);
        }

        // Smooth 20 ms blend fade-out right at the peak so it glues seamlessly into the dry vocal onset.
        applyEdgeFade (exactSweep, safeRate, 5.0, 20.0);

        // Auto-normalize peak to -3 dBFS (0.7079f) with safe headroom cap.
        normalizePeak (exactSweep, 0.7079f, 16.0f);
        return exactSweep;
    }

    if (isStutter)
    {
        work = buildStutterBuffer (work, safeRate, effectiveParams);
        effectiveParams.wetOnly = false;
    }
    else if (isTapeStop)
    {
        applyTapeStop (work, safeRate, effectiveParams.tapeStopCurve);
        effectiveParams.wetOnly = false;
    }

    const bool anyFX = effectiveParams.echoEnabled || effectiveParams.reverbEnabled || effectiveParams.filterEnabled;
    if (! anyFX && (isStutter || isTapeStop))
    {
        autoTrimSilence (work, safeRate, false, true, 0.001f);
        return work;
    }

    const bool needsTail = (effectiveParams.echoEnabled || effectiveParams.reverbEnabled) && tailSeconds > 0.0;
    const auto tailSamples = needsTail ? static_cast<int> (std::llround (safeRate * tailSeconds)) : 0;

    juce::AudioBuffer<float> renderBuf (2, work.getNumSamples() + tailSamples);
    renderBuf.clear();
    renderBuf.copyFrom (0, 0, work, 0, 0, work.getNumSamples());
    renderBuf.copyFrom (1, 0, work, 1, 0, work.getNumSamples());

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
        localFX.process (view, effectiveParams);
        offset += chunk;
    }

    autoTrimSilence (renderBuf, safeRate, false, true, 0.001f);
    return renderBuf;
}

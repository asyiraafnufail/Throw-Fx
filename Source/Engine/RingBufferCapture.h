#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <algorithm>
#include <atomic>
#include <cmath>

/**
 * Lock-free SPSC transfer queue (juce::AbstractFifo) feeding a 15-second
 * stereo history ring buffer drained on the message/background thread.
 *
 * push() is strictly real-time safe: no heap allocation, no mutex, no I/O.
 */
class RingBufferCapture final
{
public:
    RingBufferCapture() = default;

    void prepare (double sampleRate, double historySeconds = 15.0, double transferSeconds = 4.0)
    {
        isPrepared.store (false, std::memory_order_release);

        const juce::ScopedLock sl (historyLock);

        const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto historySamples = std::max (1, static_cast<int> (std::llround (safeRate * historySeconds)));
        const auto transferSamples = std::max (256, static_cast<int> (std::llround (safeRate * transferSeconds)));

        transferFifo.reset();
        transferFifo.setTotalSize (transferSamples);
        transferBuffer.setSize (2, transferSamples, false, true, false);

        historyBuffer.setSize (2, historySamples, false, true, false);
        historyCapacity = historySamples;
        historyWritePos = 0;
        historyValidSamples = 0;

        currentSampleRate.store (safeRate, std::memory_order_release);
        bufferedSamplesAtomic.store (0, std::memory_order_release);
        isPrepared.store (true, std::memory_order_release);
    }

    /** Real-time audio thread only. Strictly lock-free and allocation-free. */
    void push (const juce::AudioBuffer<float>& input) noexcept
    {
        if (! isPrepared.load (std::memory_order_acquire))
            return;

        const auto numSamples = input.getNumSamples();
        const auto numChannels = input.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0)
            return;

        const auto toWrite = std::min (numSamples, transferFifo.getFreeSpace());
        if (toWrite <= 0)
            return;

        const auto* srcL = input.getReadPointer (0);
        const auto* srcR = numChannels > 1 ? input.getReadPointer (1) : srcL;

        // If the input block is larger than free space, keep the most recent samples.
        const auto srcOffset = numSamples - toWrite;

        const auto scope = transferFifo.write (toWrite);
        if (scope.blockSize1 > 0)
        {
            transferBuffer.copyFrom (0, scope.startIndex1, srcL + srcOffset, scope.blockSize1);
            transferBuffer.copyFrom (1, scope.startIndex1, srcR + srcOffset, scope.blockSize1);
        }
        if (scope.blockSize2 > 0)
        {
            transferBuffer.copyFrom (0, scope.startIndex2, srcL + srcOffset + scope.blockSize1, scope.blockSize2);
            transferBuffer.copyFrom (1, scope.startIndex2, srcR + srcOffset + scope.blockSize1, scope.blockSize2);
        }
    }

    /** Non-audio thread only (e.g. message thread timer or before capture). */
    void drain()
    {
        if (! isPrepared.load (std::memory_order_acquire))
            return;

        const juce::ScopedLock sl (historyLock);

        const auto numReady = transferFifo.getNumReady();
        if (numReady <= 0 || historyCapacity <= 0)
            return;

        const auto scope = transferFifo.read (numReady);
        if (scope.blockSize1 > 0)
            appendToHistory (transferBuffer.getReadPointer (0, scope.startIndex1),
                             transferBuffer.getReadPointer (1, scope.startIndex1),
                             scope.blockSize1);

        if (scope.blockSize2 > 0)
            appendToHistory (transferBuffer.getReadPointer (0, scope.startIndex2),
                             transferBuffer.getReadPointer (1, scope.startIndex2),
                             scope.blockSize2);

        bufferedSamplesAtomic.store (historyValidSamples, std::memory_order_release);
    }

    /** Copies the last valid history (oldest -> newest) into dest. Non-audio thread only. */
    bool captureSnapshot (juce::AudioBuffer<float>& dest, double& outSampleRate)
    {
        drain();

        const juce::ScopedLock sl (historyLock);
        if (historyValidSamples <= 0 || historyCapacity <= 0)
        {
            dest.setSize (0, 0);
            outSampleRate = currentSampleRate.load (std::memory_order_acquire);
            return false;
        }

        const auto count = historyValidSamples;
        dest.setSize (2, count, false, false, true);

        const auto startPos = (historyWritePos - count + historyCapacity) % historyCapacity;
        const auto firstChunk = std::min (count, historyCapacity - startPos);
        const auto secondChunk = count - firstChunk;

        dest.copyFrom (0, 0, historyBuffer, 0, startPos, firstChunk);
        dest.copyFrom (1, 0, historyBuffer, 1, startPos, firstChunk);

        if (secondChunk > 0)
        {
            dest.copyFrom (0, firstChunk, historyBuffer, 0, 0, secondChunk);
            dest.copyFrom (1, firstChunk, historyBuffer, 1, 0, secondChunk);
        }

        outSampleRate = currentSampleRate.load (std::memory_order_acquire);
        return true;
    }

    double getBufferedSeconds() const noexcept
    {
        const auto sr = currentSampleRate.load (std::memory_order_acquire);
        const auto samples = bufferedSamplesAtomic.load (std::memory_order_acquire);
        return sr > 0.0 ? static_cast<double> (samples) / sr : 0.0;
    }

    double getSampleRate() const noexcept
    {
        return currentSampleRate.load (std::memory_order_acquire);
    }

    /**
     * Extracts [inNorm, outNorm] from source as a stereo buffer with
     * raised-cosine (half-Hann) micro-fades at both ends to prevent clicks/pops.
     */
    static juce::AudioBuffer<float> extractSelectionWithMicroFade (const juce::AudioBuffer<float>& source,
                                                                   double sampleRate,
                                                                   double inNorm,
                                                                   double outNorm,
                                                                   double fadeMs = 10.0)
    {
        const auto totalSamples = source.getNumSamples();
        const auto numChannels = source.getNumChannels();
        if (totalSamples <= 0 || numChannels <= 0)
            return {};

        const auto clampedIn = std::clamp (inNorm, 0.0, 1.0);
        const auto clampedOut = std::clamp (outNorm, 0.0, 1.0);
        const auto startSample = std::clamp (static_cast<int> (std::llround (clampedIn * totalSamples)),
                                             0, totalSamples - 1);
        const auto endSample = std::clamp (static_cast<int> (std::llround (clampedOut * totalSamples)),
                                           startSample + 1, totalSamples);
        const auto sliceLength = endSample - startSample;

        juce::AudioBuffer<float> result (2, sliceLength);
        const auto rightChannel = numChannels > 1 ? 1 : 0;
        result.copyFrom (0, 0, source, 0, startSample, sliceLength);
        result.copyFrom (1, 0, source, rightChannel, startSample, sliceLength);

        const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto requestedFade = static_cast<int> (std::llround (safeRate * (fadeMs * 0.001)));
        const auto fadeSamples = std::clamp (requestedFade, 0, sliceLength / 2);

        if (fadeSamples > 1)
        {
            const auto denom = static_cast<double> (fadeSamples - 1);
            constexpr double pi = 3.14159265358979323846;

            for (int ch = 0; ch < 2; ++ch)
            {
                auto* data = result.getWritePointer (ch);
                for (int i = 0; i < fadeSamples; ++i)
                {
                    const auto t = static_cast<double> (i) / denom;
                    const auto gain = static_cast<float> (0.5 * (1.0 - std::cos (pi * t)));
                    data[i] *= gain;
                    data[sliceLength - 1 - i] *= gain;
                }
            }
        }

        return result;
    }

private:
    void appendToHistory (const float* srcL, const float* srcR, int numSamples) noexcept
    {
        if (numSamples <= 0 || historyCapacity <= 0)
            return;

        // Handle case where incoming chunk exceeds total history capacity.
        const auto offset = numSamples > historyCapacity ? numSamples - historyCapacity : 0;
        const auto toCopy = numSamples - offset;

        const auto firstChunk = std::min (toCopy, historyCapacity - historyWritePos);
        const auto secondChunk = toCopy - firstChunk;

        historyBuffer.copyFrom (0, historyWritePos, srcL + offset, firstChunk);
        historyBuffer.copyFrom (1, historyWritePos, srcR + offset, firstChunk);

        if (secondChunk > 0)
        {
            historyBuffer.copyFrom (0, 0, srcL + offset + firstChunk, secondChunk);
            historyBuffer.copyFrom (1, 0, srcR + offset + firstChunk, secondChunk);
        }

        historyWritePos = (historyWritePos + toCopy) % historyCapacity;
        historyValidSamples = std::min (historyCapacity, historyValidSamples + toCopy);
    }

    juce::AbstractFifo transferFifo { 1 };
    juce::AudioBuffer<float> transferBuffer;

    juce::CriticalSection historyLock;
    juce::AudioBuffer<float> historyBuffer;
    int historyCapacity = 0;
    int historyWritePos = 0;
    int historyValidSamples = 0;

    std::atomic<bool> isPrepared { false };
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> bufferedSamplesAtomic { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RingBufferCapture)
};

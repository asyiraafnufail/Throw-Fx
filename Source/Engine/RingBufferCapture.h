#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <algorithm>
#include <atomic>
#include <cmath>

/**
 * Lock-free SPSC transfer queue (juce::AbstractFifo) feeding a selective
 * REC/STOP stereo buffer (up to 30 seconds) drained on the message thread.
 *
 * push() is strictly real-time safe: no heap allocation, no mutex, no I/O.
 */
class RingBufferCapture final
{
public:
    RingBufferCapture() = default;

    void prepare (double sampleRate, double maxRecordSeconds = 30.0, double transferSeconds = 4.0)
    {
        isPrepared.store (false, std::memory_order_release);
        recording.store (false, std::memory_order_release);

        const juce::ScopedLock sl (recordLock);

        const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto maxSamples = std::max (1, static_cast<int> (std::llround (safeRate * maxRecordSeconds)));
        const auto transferSamples = std::max (256, static_cast<int> (std::llround (safeRate * transferSeconds)));

        transferFifo.reset();
        transferFifo.setTotalSize (transferSamples);
        transferBuffer.setSize (2, transferSamples, false, true, false);

        recordBuffer.setSize (2, maxSamples, false, true, false);
        maxRecordCapacity = maxSamples;
        recordWritePos = 0;

        currentSampleRate.store (safeRate, std::memory_order_release);
        recordedSamplesAtomic.store (0, std::memory_order_release);
        isPrepared.store (true, std::memory_order_release);
    }

    /** Message thread only. Starts a fresh selective recording take. */
    void startRecording()
    {
        if (! isPrepared.load (std::memory_order_acquire))
            return;

        recording.store (false, std::memory_order_release);

        {
            const juce::ScopedLock sl (recordLock);
            transferFifo.reset();
            recordWritePos = 0;
            recordedSamplesAtomic.store (0, std::memory_order_release);
        }

        recording.store (true, std::memory_order_release);
    }

    /** Real-time audio thread only. Strictly lock-free and allocation-free. */
    void push (const juce::AudioBuffer<float>& input) noexcept
    {
        if (! isPrepared.load (std::memory_order_acquire)
            || ! recording.load (std::memory_order_acquire))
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

        const auto scope = transferFifo.write (toWrite);
        if (scope.blockSize1 > 0)
        {
            transferBuffer.copyFrom (0, scope.startIndex1, srcL, scope.blockSize1);
            transferBuffer.copyFrom (1, scope.startIndex1, srcR, scope.blockSize1);
        }
        if (scope.blockSize2 > 0)
        {
            transferBuffer.copyFrom (0, scope.startIndex2, srcL + scope.blockSize1, scope.blockSize2);
            transferBuffer.copyFrom (1, scope.startIndex2, srcR + scope.blockSize1, scope.blockSize2);
        }
    }

    /**
     * Non-audio thread only.
     * Returns true if the buffer hit maxRecordCapacity and auto-stopped recording.
     */
    bool drain()
    {
        if (! isPrepared.load (std::memory_order_acquire))
            return false;

        const juce::ScopedLock sl (recordLock);

        const auto numReady = transferFifo.getNumReady();
        if (numReady <= 0 || maxRecordCapacity <= 0)
            return false;

        const auto scope = transferFifo.read (numReady);
        if (scope.blockSize1 > 0)
            appendToRecordBuffer (transferBuffer.getReadPointer (0, scope.startIndex1),
                                  transferBuffer.getReadPointer (1, scope.startIndex1),
                                  scope.blockSize1);

        if (scope.blockSize2 > 0)
            appendToRecordBuffer (transferBuffer.getReadPointer (0, scope.startIndex2),
                                  transferBuffer.getReadPointer (1, scope.startIndex2),
                                  scope.blockSize2);

        recordedSamplesAtomic.store (recordWritePos, std::memory_order_release);

        if (recording.load (std::memory_order_acquire) && recordWritePos >= maxRecordCapacity)
        {
            recording.store (false, std::memory_order_release);
            return true;
        }

        return false;
    }

    /** Message thread only. Stops recording and copies the exact recorded take to dest. */
    bool stopRecordingAndCapture (juce::AudioBuffer<float>& dest, double& outSampleRate)
    {
        recording.store (false, std::memory_order_release);
        drain();

        const juce::ScopedLock sl (recordLock);
        outSampleRate = currentSampleRate.load (std::memory_order_acquire);

        if (recordWritePos <= 0)
        {
            dest.setSize (0, 0);
            return false;
        }

        dest.setSize (2, recordWritePos, false, false, true);
        dest.copyFrom (0, 0, recordBuffer, 0, 0, recordWritePos);
        dest.copyFrom (1, 0, recordBuffer, 1, 0, recordWritePos);
        return true;
    }

    /** Message thread only. Copies current in-progress recording for live waveform display. */
    bool copyRecordingPreview (juce::AudioBuffer<float>& dest, double& outSampleRate) const
    {
        const juce::ScopedLock sl (recordLock);
        outSampleRate = currentSampleRate.load (std::memory_order_acquire);
        if (recordWritePos <= 0)
            return false;

        dest.setSize (2, recordWritePos, false, false, true);
        dest.copyFrom (0, 0, recordBuffer, 0, 0, recordWritePos);
        dest.copyFrom (1, 0, recordBuffer, 1, 0, recordWritePos);
        return true;
    }

    bool isRecording() const noexcept
    {
        return recording.load (std::memory_order_acquire);
    }

    double getRecordedSeconds() const noexcept
    {
        const auto sr = currentSampleRate.load (std::memory_order_acquire);
        const auto samples = recordedSamplesAtomic.load (std::memory_order_acquire);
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
    void appendToRecordBuffer (const float* srcL, const float* srcR, int numSamples) noexcept
    {
        if (numSamples <= 0 || recordWritePos >= maxRecordCapacity)
            return;

        const auto spaceLeft = maxRecordCapacity - recordWritePos;
        const auto toCopy = std::min (numSamples, spaceLeft);

        recordBuffer.copyFrom (0, recordWritePos, srcL, toCopy);
        recordBuffer.copyFrom (1, recordWritePos, srcR, toCopy);
        recordWritePos += toCopy;
    }

    juce::AbstractFifo transferFifo { 1 };
    juce::AudioBuffer<float> transferBuffer;

    mutable juce::CriticalSection recordLock;
    juce::AudioBuffer<float> recordBuffer;
    int maxRecordCapacity = 0;
    int recordWritePos = 0;

    std::atomic<bool> isPrepared { false };
    std::atomic<bool> recording { false };
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<int> recordedSamplesAtomic { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RingBufferCapture)
};

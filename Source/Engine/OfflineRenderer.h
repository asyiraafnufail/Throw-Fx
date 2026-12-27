#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <atomic>

#include "FXProcessor.h"

/**
 * Background thread offline renderer writing 32-bit float stereo WAV files
 * into %USERPROFILE%\Documents\ThrowFX_Bounces\.
 *
 * File lifecycle policy:
 *  - Overwrites the current staging file until it has been dragged to the host.
 *  - Once dragged, the next render allocates a unique timestamped filename
 *    (ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav) so existing DAW clips are never overwritten.
 */
class OfflineRenderer final : private juce::Thread
{
public:
    enum class Status
    {
        Idle,
        Rendering,
        Ready,
        Error
    };

    OfflineRenderer();
    ~OfflineRenderer() override;

    void requestRender (const juce::AudioBuffer<float>& inputSlice,
                        double sampleRate,
                        const FXParameters& params);

    void markCurrentFileDragged() noexcept;

    Status getStatus() const noexcept { return status.load (std::memory_order_acquire); }
    juce::File getReadyFile() const;
    bool copyRenderedAudio (juce::AudioBuffer<float>& dest, double& outSampleRate) const;
    uint64_t getResultRevision() const noexcept { return resultRevision.load (std::memory_order_acquire); }

private:
    struct RenderJob
    {
        juce::AudioBuffer<float> inputSlice;
        double sampleRate = 44100.0;
        FXParameters params;
        uint64_t generation = 0;
    };

    void run() override;
    juce::File getOrCreateTargetFile();
    static juce::File getBounceDirectory();
    bool writeWav32Float (const juce::File& targetFile,
                          const juce::AudioBuffer<float>& audio,
                          double sampleRate) const;

    juce::CriticalSection jobLock;
    RenderJob pendingJob;
    std::atomic<uint64_t> jobGeneration { 0 };
    std::atomic<bool> hasPendingJob { false };
    std::atomic<bool> cancelCurrentJob { false };

    juce::CriticalSection resultLock;
    juce::File activeFile;
    juce::File readyFile;
    juce::AudioBuffer<float> renderedAudio;
    double renderedSampleRate = 44100.0;

    std::atomic<Status> status { Status::Idle };
    std::atomic<bool> needsNewFilename { true };
    std::atomic<uint64_t> fileCounter { 0 };
    std::atomic<uint64_t> resultRevision { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OfflineRenderer)
};

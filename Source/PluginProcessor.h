#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cmath>

#include "Engine/FXProcessor.h"
#include "Engine/OfflineRenderer.h"
#include "Engine/RingBufferCapture.h"

class ThrowFXAudioProcessor final : public juce::AudioProcessor,
                                    private juce::Timer
{
public:
    ThrowFXAudioProcessor();
    ~ThrowFXAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Selective REC / STOP Capture & Marker API (Message Thread)
    void startRecording();
    bool stopRecording();
    bool isRecording() const noexcept { return ringBuffer.isRecording(); }
    double getRecordedSeconds() const noexcept { return ringBuffer.getRecordedSeconds(); }
    bool copyLiveRecordingPreview (juce::AudioBuffer<float>& dest, double& outSampleRate) const
    {
        return ringBuffer.copyRecordingPreview (dest, outSampleRate);
    }

    const juce::AudioBuffer<float>& getCapturedAudio() const noexcept { return capturedAudio; }
    double getCapturedSampleRate() const noexcept { return capturedSampleRate; }
    bool hasCapturedAudio() const noexcept { return capturedAudio.getNumSamples() > 0; }
    float consumeLiveInputPeak() noexcept { return liveInputPeak.exchange (0.0f, std::memory_order_acq_rel); }

    void setMarkerRange (double inNorm, double outNorm);
    double getInMarkerNorm() const noexcept { return inMarkerNorm; }
    double getOutMarkerNorm() const noexcept { return outMarkerNorm; }
    juce::AudioBuffer<float> getSelectedAudioWithMicroFade (double fadeMs = 10.0) const;

    // APVTS, Host BPM, Preview & Offline Bounce API
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    FXParameters getCurrentFXParameters() const noexcept;
    double getHostBpm() const noexcept { return hostBpm.load (std::memory_order_acquire); }

    void startPreview();
    void startRawPreview();
    void stopPreview() noexcept;
    bool isPreviewPlaying() const noexcept { return previewPlaying.load (std::memory_order_acquire); }
    bool isRawPreviewPlaying() const noexcept
    {
        return previewPlaying.load (std::memory_order_acquire)
            && previewIsRaw.load (std::memory_order_acquire);
    }
    float getPreviewProgressNorm() const noexcept { return previewProgressNorm.load (std::memory_order_acquire); }
    void setMutePassThrough (bool shouldMute) noexcept { mutePassThrough.store (shouldMute, std::memory_order_release); }
    bool isMutePassThrough() const noexcept { return mutePassThrough.load (std::memory_order_acquire); }

    static juce::StringArray getPresetNames();
    void applyPreset (int presetIndex);

    OfflineRenderer::Status getRenderStatus() const noexcept { return offlineRenderer.getStatus(); }
    juce::File getReadyBounceFile() const { return offlineRenderer.getReadyFile(); }
    void notifyBounceFileDragged() noexcept { offlineRenderer.markCurrentFileDragged(); }

private:
    void timerCallback() override;
    void triggerOfflineRenderIfChanged();
    void queuePreviewBuffer (const juce::AudioBuffer<float>& source, bool isRaw);

    juce::AudioProcessorValueTreeState apvts;

    RingBufferCapture ringBuffer;
    OfflineRenderer offlineRenderer;

    juce::AudioBuffer<float> capturedAudio;
    double capturedSampleRate = 44100.0;
    uint64_t captureRevision = 0;
    double inMarkerNorm = 0.10;
    double outMarkerNorm = 0.90;

    bool hasRenderedOnce = false;
    uint64_t lastRenderCaptureRev = 0;
    double lastRenderInNorm = -1.0;
    double lastRenderOutNorm = -1.0;
    FXParameters lastRenderParams;

    std::atomic<float> liveInputPeak { 0.0f };
    std::atomic<double> hostBpm { 120.0 };

    // Double-buffered preview playback (used for both FX & Raw audition)
    std::array<juce::AudioBuffer<float>, 2> previewBuffers;
    std::array<std::atomic<int>, 2> previewLengthSamples { 0, 0 };
    std::atomic<int> activePreviewSlot { 0 };
    std::atomic<bool> previewPlaying { false };
    std::atomic<bool> previewIsRaw { false };
    std::atomic<bool> previewResetRequested { false };
    std::atomic<bool> mutePassThrough { false };
    std::atomic<bool> previewPrepared { false };
    std::atomic<float> previewProgressNorm { -1.0f };
    int previewPlayhead = 0;

    // Cached raw parameter pointers (pure Throw)
    std::atomic<float>* paramEchoEnabled = nullptr;
    std::atomic<float>* paramDelayTime = nullptr;
    std::atomic<float>* paramDelayFeedback = nullptr;
    std::atomic<float>* paramDelayMix = nullptr;
    std::atomic<float>* paramPingPong = nullptr;
    std::atomic<float>* paramReverbEnabled = nullptr;
    std::atomic<float>* paramReverbSize = nullptr;
    std::atomic<float>* paramReverbMix = nullptr;
    std::atomic<float>* paramFilterEnabled = nullptr;
    std::atomic<float>* paramLowCut = nullptr;
    std::atomic<float>* paramHighCut = nullptr;
    std::atomic<float>* paramOutputGain = nullptr;
    std::atomic<float>* paramWetOnly = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessor)
};

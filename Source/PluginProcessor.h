#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>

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

    // Milestone 2: Capture & Marker API (Message Thread)
    bool captureLastBuffer();
    const juce::AudioBuffer<float>& getCapturedAudio() const noexcept { return capturedAudio; }
    double getCapturedSampleRate() const noexcept { return capturedSampleRate; }
    bool hasCapturedAudio() const noexcept { return capturedAudio.getNumSamples() > 0; }
    double getBufferedSeconds() const noexcept { return ringBuffer.getBufferedSeconds(); }
    float consumeLiveInputPeak() noexcept { return liveInputPeak.exchange (0.0f, std::memory_order_acq_rel); }

    void setMarkerRange (double inNorm, double outNorm);
    double getInMarkerNorm() const noexcept { return inMarkerNorm; }
    double getOutMarkerNorm() const noexcept { return outMarkerNorm; }
    juce::AudioBuffer<float> getSelectedAudioWithMicroFade (double fadeMs = 10.0) const;

private:
    void timerCallback() override;

    RingBufferCapture ringBuffer;
    juce::AudioBuffer<float> capturedAudio;
    double capturedSampleRate = 44100.0;
    double inMarkerNorm = 0.10;
    double outMarkerNorm = 0.90;

    std::atomic<float> liveInputPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessor)
};

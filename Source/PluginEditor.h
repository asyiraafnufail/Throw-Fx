#pragma once

#include "PluginProcessor.h"
#include "UI/WaveformDisplay.h"

class ThrowFXAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor&);
    ~ThrowFXAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void handleCaptureClicked();
    void updateSelectionInfoLabel();

    ThrowFXAudioProcessor& audioProcessor;
    WaveformDisplay waveformDisplay;
    juce::TextButton captureButton { "CAPTURE" };
    juce::Label bufferLabel;
    juce::Label selectionLabel;
    float smoothedPeak = 0.0f;
    juce::Rectangle<float> ledBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessorEditor)
};

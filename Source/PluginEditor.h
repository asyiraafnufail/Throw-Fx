#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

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
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void handleCaptureClicked();
    void handlePreviewClicked();
    void updateSelectionInfoLabel();
    void configureRotarySlider (juce::Slider& slider, const juce::String& suffix = {});
    void configureCaptionLabel (juce::Label& label, const juce::String& text);

    ThrowFXAudioProcessor& audioProcessor;
    WaveformDisplay waveformDisplay;

    // Header
    juce::Label bpmLabel;
    juce::Label bufferLabel;
    juce::TextButton captureButton { "CAPTURE" };
    juce::Rectangle<float> ledBounds;
    float smoothedPeak = 0.0f;

    // Transport strip
    juce::Label selectionLabel;
    juce::TextButton previewButton { "Play Preview" };
    juce::ToggleButton mutePassThroughToggle { "Mute Pass-through" };
    juce::ToggleButton wetOnlyToggle { "Wet Only" };

    // FX controls
    juce::ComboBox delayTimeBox;
    juce::ToggleButton pingPongToggle { "Ping-Pong" };
    juce::Slider delayFeedbackSlider;
    juce::Slider delayMixSlider;
    juce::Slider reverbSizeSlider;
    juce::Slider reverbDampingSlider;
    juce::Slider reverbMixSlider;
    juce::Slider lowCutSlider;
    juce::Slider highCutSlider;

    juce::Label delayTimeLabel;
    juce::Label delayFeedbackLabel;
    juce::Label delayMixLabel;
    juce::Label reverbSizeLabel;
    juce::Label reverbDampingLabel;
    juce::Label reverbMixLabel;
    juce::Label lowCutLabel;
    juce::Label highCutLabel;

    // Card bounds cached for painting
    juce::Rectangle<float> echoCardBounds;
    juce::Rectangle<float> reverbCardBounds;
    juce::Rectangle<float> filterCardBounds;

    // APVTS attachments
    std::unique_ptr<ComboBoxAttachment> delayTimeAtt;
    std::unique_ptr<ButtonAttachment>   pingPongAtt;
    std::unique_ptr<SliderAttachment>   delayFeedbackAtt;
    std::unique_ptr<SliderAttachment>   delayMixAtt;
    std::unique_ptr<SliderAttachment>   reverbSizeAtt;
    std::unique_ptr<SliderAttachment>   reverbDampingAtt;
    std::unique_ptr<SliderAttachment>   reverbMixAtt;
    std::unique_ptr<SliderAttachment>   lowCutAtt;
    std::unique_ptr<SliderAttachment>   highCutAtt;
    std::unique_ptr<ButtonAttachment>   wetOnlyAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessorEditor)
};

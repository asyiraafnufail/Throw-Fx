#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "PluginProcessor.h"
#include "UI/WaveformDisplay.h"

class DragToTimelineButton final : public juce::TextButton
{
public:
    explicit DragToTimelineButton (ThrowFXAudioProcessor& processor)
        : juce::TextButton ("Drag to Timeline"), audioProcessor (processor)
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        dragStarted = false;
        juce::TextButton::mouseDown (event);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (dragStarted || event.getDistanceFromDragStart() < 4)
            return;

        if (audioProcessor.getRenderStatus() != OfflineRenderer::Status::Ready)
            return;

        const auto file = audioProcessor.getReadyBounceFile();
        if (! file.existsAsFile())
            return;

        dragStarted = true;
        audioProcessor.notifyBounceFileDragged();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false);
    }

private:
    ThrowFXAudioProcessor& audioProcessor;
    bool dragStarted = false;
};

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
    void updateRenderStatusUI();
    void updateModeControlStates();
    void configureRotarySlider (juce::Slider& slider, const juce::String& suffix = {});
    void configureCaptionLabel (juce::Label& label, const juce::String& text);
    void configureModuleToggle (juce::ToggleButton& button);

    ThrowFXAudioProcessor& audioProcessor;
    WaveformDisplay waveformDisplay;

    // Header
    juce::Label bpmLabel;
    juce::ComboBox modeBox;
    juce::ToggleButton reverseToggle { "Reverse" };
    juce::Label bufferLabel;
    juce::TextButton captureButton { "CAPTURE" };
    juce::Rectangle<float> ledBounds;
    float smoothedPeak = 0.0f;

    // Transport & Bounce strip
    juce::Label selectionLabel;
    juce::TextButton previewButton { "Play Preview" };
    juce::ToggleButton mutePassThroughToggle { "Mute Pass-through" };
    juce::ToggleButton wetOnlyToggle { "Wet Only" };
    juce::Label renderStatusLabel;
    DragToTimelineButton dragButton;

    // Stutter bar
    juce::Label stutterRateLabel;
    juce::ComboBox stutterRateBox;
    juce::Label stutterRepeatsLabel;
    juce::Slider stutterRepeatsSlider;
    juce::Label stutterFadeInLabel;
    juce::Slider stutterFadeInSlider;

    // FX controls
    juce::ToggleButton echoEnabledToggle { "ON" };
    juce::ComboBox delayTimeBox;
    juce::ToggleButton pingPongToggle { "Ping-Pong" };
    juce::Slider delayFeedbackSlider;
    juce::Slider delayMixSlider;

    juce::ToggleButton reverbEnabledToggle { "ON" };
    juce::Slider reverbSizeSlider;
    juce::Slider reverbDampingSlider;
    juce::Slider reverbMixSlider;

    juce::ToggleButton filterEnabledToggle { "ON" };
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
    juce::Rectangle<float> stutterBarBounds;
    juce::Rectangle<float> echoCardBounds;
    juce::Rectangle<float> reverbCardBounds;
    juce::Rectangle<float> filterCardBounds;
    bool showingStutterBar = false;

    // APVTS attachments
    std::unique_ptr<ComboBoxAttachment> modeAtt;
    std::unique_ptr<ButtonAttachment>   reverseAtt;
    std::unique_ptr<ButtonAttachment>   echoEnabledAtt;
    std::unique_ptr<ComboBoxAttachment> delayTimeAtt;
    std::unique_ptr<ButtonAttachment>   pingPongAtt;
    std::unique_ptr<SliderAttachment>   delayFeedbackAtt;
    std::unique_ptr<SliderAttachment>   delayMixAtt;
    std::unique_ptr<ButtonAttachment>   reverbEnabledAtt;
    std::unique_ptr<SliderAttachment>   reverbSizeAtt;
    std::unique_ptr<SliderAttachment>   reverbDampingAtt;
    std::unique_ptr<SliderAttachment>   reverbMixAtt;
    std::unique_ptr<ButtonAttachment>   filterEnabledAtt;
    std::unique_ptr<SliderAttachment>   lowCutAtt;
    std::unique_ptr<SliderAttachment>   highCutAtt;
    std::unique_ptr<ComboBoxAttachment> stutterRateAtt;
    std::unique_ptr<SliderAttachment>   stutterRepeatsAtt;
    std::unique_ptr<SliderAttachment>   stutterFadeInAtt;
    std::unique_ptr<ButtonAttachment>   wetOnlyAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessorEditor)
};

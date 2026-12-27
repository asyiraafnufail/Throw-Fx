#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <memory>

#include "PluginProcessor.h"
#include "UI/ThrowFXLookAndFeel.h"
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
    void handleModeTabClicked (int modeIndex);
    void handlePresetSelected();
    void updateSelectionInfoLabel();
    void updateRenderStatusUI();
    void updateModeControlStates();
    void configureRotarySlider (juce::Slider& slider, juce::Colour accent);
    void configureLinearSlider (juce::Slider& slider, juce::Colour trackColour, int textBoxW);
    void configureCaptionLabel (juce::Label& label, const juce::String& text, juce::Justification just = juce::Justification::centred);
    void configurePillToggle (juce::ToggleButton& button, juce::Colour accent);
    static void setPercentFormatter (juce::Slider& slider);
    static void setFrequencyFormatter (juce::Slider& slider);
    static void setSemitoneFormatter (juce::Slider& slider);

    ThrowFXLookAndFeel lookAndFeel;
    ThrowFXAudioProcessor& audioProcessor;
    WaveformDisplay waveformDisplay;

    // Row 1: Header
    juce::ComboBox presetBox;
    juce::Label bpmLabel;
    juce::Label bufferLabel;
    juce::TextButton captureButton { "CAPTURE" };
    juce::Rectangle<float> ledBounds;
    float smoothedPeak = 0.0f;

    // Row 2: Mode Tabs + All FX toggle
    std::array<juce::TextButton, 4> modeTabs;
    juce::ToggleButton allFxToggle { "All FX" };

    // Row 4: Action bar
    juce::Label selectionLabel;
    juce::TextButton previewButton { "Play" };
    juce::ToggleButton mutePassThroughToggle { "Mute" };
    juce::ToggleButton wetOnlyToggle { "Wet Only" };
    juce::ToggleButton reverseToggle { "Reverse" };
    juce::Label renderStatusLabel;
    DragToTimelineButton dragButton;

    // Controls shared across Simple & All FX views
    juce::Label stutterRateLabel;
    juce::ComboBox stutterRateBox;
    juce::Label stutterRepeatsLabel;
    juce::Slider stutterRepeatsSlider;
    juce::Label stutterFadeInLabel;
    juce::Slider stutterFadeInSlider;

    juce::Label tapeCurveLabel;
    juce::Slider tapeCurveSlider;

    juce::Label pitchLabel;
    juce::Slider pitchSlider;
    juce::Label doublerLabel;
    juce::Slider doublerSlider;

    // Echo card
    juce::ToggleButton echoEnabledToggle { "ON" };
    juce::ComboBox delayTimeBox;
    juce::ToggleButton pingPongToggle { "Ping-Pong" };
    juce::Slider delayFeedbackSlider;
    juce::Slider delayMixSlider;

    // Reverb card
    juce::ToggleButton reverbEnabledToggle { "ON" };
    juce::Slider reverbSizeSlider;
    juce::Slider reverbDampingSlider;
    juce::Slider reverbMixSlider;

    // Filter card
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

    // Cached card bounds
    juce::Rectangle<float> singleCardBounds;
    juce::String singleCardTitle;
    juce::Rectangle<float> voiceStripBounds;
    juce::Rectangle<float> echoCardBounds;
    juce::Rectangle<float> reverbCardBounds;
    juce::Rectangle<float> filterCardBounds;
    int lastDisplayedMode = -1;
    bool lastAllFxState = false;

    // APVTS attachments
    std::unique_ptr<ButtonAttachment>   reverseAtt;
    std::unique_ptr<SliderAttachment>   pitchAtt;
    std::unique_ptr<SliderAttachment>   doublerAtt;
    std::unique_ptr<SliderAttachment>   tapeCurveAtt;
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

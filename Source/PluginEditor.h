#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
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
    bool keyPressed (const juce::KeyPress& key) override;

private:
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void timerCallback() override;
    void handleRecordClicked();
    void handlePreviewClicked();
    void handleRawPreviewClicked();
    void handlePresetSelected();
    void updateSelectionInfoLabel();
    void updateRenderStatusUI();
    void updateModuleStates();
    void configureRotarySlider (juce::Slider& slider, juce::Colour accent);
    void configureCaptionLabel (juce::Label& label, const juce::String& text);
    void configurePillToggle (juce::ToggleButton& button, juce::Colour accent);
    static void setPercentFormatter (juce::Slider& slider);
    static void setFrequencyFormatter (juce::Slider& slider);
    static void setDecibelFormatter (juce::Slider& slider);

    ThrowFXLookAndFeel lookAndFeel;
    ThrowFXAudioProcessor& audioProcessor;
    WaveformDisplay waveformDisplay;
    juce::TooltipWindow tooltipWindow { this, 500 };

    // Row 1: Header
    juce::ComboBox presetBox;
    juce::Label bpmLabel;
    juce::Label bufferLabel;
    juce::TextButton recordButton { "REC" };
    juce::Rectangle<float> ledBounds;
    float smoothedPeak = 0.0f;
    bool wasRecording = false;
    int previewTickCounter = 0;

    // Row 3: Action bar
    juce::Label selectionLabel;
    juce::TextButton zoomOutButton { "-" };
    juce::TextButton zoomResetButton { "1:1" };
    juce::TextButton zoomInButton { "+" };
    juce::TextButton rawPreviewButton { "Raw" };
    juce::TextButton previewButton { "Play FX" };
    juce::ToggleButton mutePassThroughToggle { "Mute" };
    juce::ToggleButton wetOnlyToggle { "Wet Only" };
    juce::Label renderStatusLabel;
    DragToTimelineButton dragButton;

    // Row 4: 3 focused FX cards (Echo, Reverb, Filter)
    juce::ToggleButton echoEnabledToggle { "ON" };
    juce::ComboBox delayTimeBox;
    juce::ToggleButton pingPongToggle { "Ping-Pong" };
    juce::Slider delayFeedbackSlider;
    juce::Slider delayMixSlider;

    juce::ToggleButton reverbEnabledToggle { "ON" };
    juce::Slider reverbSizeSlider;
    juce::Slider reverbMixSlider;

    juce::ToggleButton filterEnabledToggle { "ON" };
    juce::Slider lowCutSlider;
    juce::Slider highCutSlider;
    juce::Slider outputGainSlider;

    juce::Label delayTimeLabel;
    juce::Label delayFeedbackLabel;
    juce::Label delayMixLabel;
    juce::Label reverbSizeLabel;
    juce::Label reverbMixLabel;
    juce::Label lowCutLabel;
    juce::Label highCutLabel;
    juce::Label outputGainLabel;

    juce::Rectangle<float> echoCardBounds;
    juce::Rectangle<float> reverbCardBounds;
    juce::Rectangle<float> filterCardBounds;

    // APVTS attachments
    std::unique_ptr<ButtonAttachment>   echoEnabledAtt;
    std::unique_ptr<ComboBoxAttachment> delayTimeAtt;
    std::unique_ptr<ButtonAttachment>   pingPongAtt;
    std::unique_ptr<SliderAttachment>   delayFeedbackAtt;
    std::unique_ptr<SliderAttachment>   delayMixAtt;
    std::unique_ptr<ButtonAttachment>   reverbEnabledAtt;
    std::unique_ptr<SliderAttachment>   reverbSizeAtt;
    std::unique_ptr<SliderAttachment>   reverbMixAtt;
    std::unique_ptr<ButtonAttachment>   filterEnabledAtt;
    std::unique_ptr<SliderAttachment>   lowCutAtt;
    std::unique_ptr<SliderAttachment>   highCutAtt;
    std::unique_ptr<SliderAttachment>   outputGainAtt;
    std::unique_ptr<ButtonAttachment>   wetOnlyAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThrowFXAudioProcessorEditor)
};

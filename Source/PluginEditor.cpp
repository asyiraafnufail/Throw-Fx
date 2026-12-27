#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    auto& apvts = audioProcessor.getAPVTS();

    // Header controls
    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7cc4fa));
    bpmLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    bpmLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (bpmLabel);

    bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xffb7c4d6));
    bufferLabel.setFont (juce::FontOptions (13.0f, juce::Font::plain));
    bufferLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bufferLabel);

    captureButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b7fff));
    captureButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1d66d6));
    captureButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    captureButton.onClick = [this] { handleCaptureClicked(); };
    addAndMakeVisible (captureButton);

    // Waveform
    waveformDisplay.onMarkersChanged = [this] (double inNorm, double outNorm)
    {
        audioProcessor.setMarkerRange (inNorm, outNorm);
        updateSelectionInfoLabel();
    };
    addAndMakeVisible (waveformDisplay);

    // Transport strip
    selectionLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9cb0c9));
    selectionLabel.setFont (juce::FontOptions (12.5f, juce::Font::plain));
    selectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectionLabel);

    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff26a67e));
    previewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    previewButton.onClick = [this] { handlePreviewClicked(); };
    addAndMakeVisible (previewButton);

    mutePassThroughToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffcfd9e6));
    mutePassThroughToggle.setToggleState (audioProcessor.isMutePassThrough(), juce::dontSendNotification);
    mutePassThroughToggle.onClick = [this]
    {
        audioProcessor.setMutePassThrough (mutePassThroughToggle.getToggleState());
    };
    addAndMakeVisible (mutePassThroughToggle);

    wetOnlyToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xff4ce0b3));
    addAndMakeVisible (wetOnlyToggle);

    // Echo controls
    delayTimeBox.addItemList (FXProcessor::getDivisionNames(), 1);
    delayTimeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff13171f));
    delayTimeBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8eef5));
    delayTimeBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff354052));
    addAndMakeVisible (delayTimeBox);

    pingPongToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffcfd9e6));
    addAndMakeVisible (pingPongToggle);

    configureRotarySlider (delayFeedbackSlider, "");
    configureRotarySlider (delayMixSlider, "");
    configureRotarySlider (reverbSizeSlider, "");
    configureRotarySlider (reverbDampingSlider, "");
    configureRotarySlider (reverbMixSlider, "");
    configureRotarySlider (lowCutSlider, " Hz");
    configureRotarySlider (highCutSlider, " Hz");

    configureCaptionLabel (delayTimeLabel, "Time");
    configureCaptionLabel (delayFeedbackLabel, "Feedback");
    configureCaptionLabel (delayMixLabel, "Mix");
    configureCaptionLabel (reverbSizeLabel, "Size");
    configureCaptionLabel (reverbDampingLabel, "Damping");
    configureCaptionLabel (reverbMixLabel, "Mix");
    configureCaptionLabel (lowCutLabel, "Low-Cut");
    configureCaptionLabel (highCutLabel, "High-Cut");

    // APVTS attachments
    delayTimeAtt     = std::make_unique<ComboBoxAttachment> (apvts, "delayTime", delayTimeBox);
    pingPongAtt      = std::make_unique<ButtonAttachment>   (apvts, "pingPong", pingPongToggle);
    delayFeedbackAtt = std::make_unique<SliderAttachment>   (apvts, "delayFeedback", delayFeedbackSlider);
    delayMixAtt      = std::make_unique<SliderAttachment>   (apvts, "delayMix", delayMixSlider);
    reverbSizeAtt    = std::make_unique<SliderAttachment>   (apvts, "reverbSize", reverbSizeSlider);
    reverbDampingAtt = std::make_unique<SliderAttachment>   (apvts, "reverbDamping", reverbDampingSlider);
    reverbMixAtt     = std::make_unique<SliderAttachment>   (apvts, "reverbMix", reverbMixSlider);
    lowCutAtt        = std::make_unique<SliderAttachment>   (apvts, "lowCut", lowCutSlider);
    highCutAtt       = std::make_unique<SliderAttachment>   (apvts, "highCut", highCutSlider);
    wetOnlyAtt       = std::make_unique<ButtonAttachment>   (apvts, "wetOnly", wetOnlyToggle);

    // Sync existing state
    if (audioProcessor.hasCapturedAudio())
    {
        waveformDisplay.setAudioData (audioProcessor.getCapturedAudio(),
                                      audioProcessor.getCapturedSampleRate());
    }
    waveformDisplay.setMarkers (audioProcessor.getInMarkerNorm(),
                                audioProcessor.getOutMarkerNorm(),
                                false);
    updateSelectionInfoLabel();

    setSize (880, 580);
    setResizable (true, true);
    setResizeLimits (720, 480, 1440, 960);

    startTimerHz (20);
}

ThrowFXAudioProcessorEditor::~ThrowFXAudioProcessorEditor()
{
    stopTimer();
}

void ThrowFXAudioProcessorEditor::configureRotarySlider (juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff4ea3ff));
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2c3545));
    slider.setColour (juce::Slider::thumbColourId, juce::Colour (0xfff0f5fb));
    slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffcfd9e6));
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    if (suffix.isNotEmpty())
        slider.setTextValueSuffix (suffix);
    addAndMakeVisible (slider);
}

void ThrowFXAudioProcessorEditor::configureCaptionLabel (juce::Label& label, const juce::String& text)
{
    label.setText (text, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colour (0xff9cb0c9));
    label.setFont (juce::FontOptions (12.0f, juce::Font::plain));
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void ThrowFXAudioProcessorEditor::handleCaptureClicked()
{
    if (audioProcessor.captureLastBuffer())
    {
        waveformDisplay.setAudioData (audioProcessor.getCapturedAudio(),
                                      audioProcessor.getCapturedSampleRate());
        waveformDisplay.setMarkers (audioProcessor.getInMarkerNorm(),
                                    audioProcessor.getOutMarkerNorm(),
                                    false);
    }
    updateSelectionInfoLabel();
}

void ThrowFXAudioProcessorEditor::handlePreviewClicked()
{
    if (audioProcessor.isPreviewPlaying())
        audioProcessor.stopPreview();
    else
        audioProcessor.startPreview();
}

void ThrowFXAudioProcessorEditor::updateSelectionInfoLabel()
{
    const auto totalSec = waveformDisplay.getTotalSeconds();
    if (totalSec <= 0.0)
    {
        selectionLabel.setText ("In: -- | Out: -- | Sel: -- | Fade: 10 ms",
                                juce::dontSendNotification);
        return;
    }

    const auto inSec = waveformDisplay.getInMarker() * totalSec;
    const auto outSec = waveformDisplay.getOutMarker() * totalSec;
    const auto durSec = std::max (0.0, outSec - inSec);

    selectionLabel.setText (
        "In: " + juce::String (inSec, 2) + "s"
        + " | Out: " + juce::String (outSec, 2) + "s"
        + " | Sel: " + juce::String (durSec, 2) + "s"
        + " | Fade: 10 ms",
        juce::dontSendNotification);
}

void ThrowFXAudioProcessorEditor::timerCallback()
{
    const auto peak = audioProcessor.consumeLiveInputPeak();
    smoothedPeak = std::max (peak, smoothedPeak * 0.78f);

    const auto bufferedSec = audioProcessor.getBufferedSeconds();
    bufferLabel.setText ("Buffer: " + juce::String (bufferedSec, 1) + "s / 15.0s",
                         juce::dontSendNotification);

    bpmLabel.setText ("BPM: " + juce::String (audioProcessor.getHostBpm(), 1),
                      juce::dontSendNotification);

    const bool playing = audioProcessor.isPreviewPlaying();
    previewButton.setButtonText (playing ? "Stop Preview" : "Play Preview");
    previewButton.setColour (juce::TextButton::buttonColourId,
                             playing ? juce::Colour (0xffd9534f) : juce::Colour (0xff26a67e));
    previewButton.setEnabled (playing || audioProcessor.hasCapturedAudio());

    if (! ledBounds.isEmpty())
        repaint (ledBounds.expanded (4.0f).toNearestInt());
}

void ThrowFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg (juce::Colour (0xff151921), 0.0f, 0.0f,
                             juce::Colour (0xff0d1015), 0.0f, bounds.getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // Header title
    const auto headerArea = bounds.withHeight (54.0f).reduced (20.0f, 10.0f);
    g.setColour (juce::Colour (0xfff0f4f8));
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("ThrowFX", headerArea.withWidth (130.0f), juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff262e3c));
    g.drawHorizontalLine (54, 20.0f, bounds.getWidth() - 20.0f);

    // Live input LED indicator
    if (! ledBounds.isEmpty())
    {
        const auto active = smoothedPeak > 0.005f;
        const auto brightness = std::clamp (smoothedPeak * 1.5f, 0.0f, 1.0f);
        const auto ledColour = active
            ? juce::Colour (0xff31d69d).interpolatedWith (juce::Colour (0xfff5d742), std::clamp (smoothedPeak - 0.5f, 0.0f, 1.0f))
            : juce::Colour (0xff3a4556);

        if (active)
        {
            g.setColour (ledColour.withAlpha (0.28f * brightness));
            g.fillEllipse (ledBounds.expanded (3.0f));
        }
        g.setColour (ledColour);
        g.fillEllipse (ledBounds);
    }

    auto drawCard = [&g] (juce::Rectangle<float> rect, const juce::String& title)
    {
        if (rect.isEmpty())
            return;

        g.setColour (juce::Colour (0xff181d26));
        g.fillRoundedRectangle (rect, 10.0f);
        g.setColour (juce::Colour (0xff2b3342));
        g.drawRoundedRectangle (rect.reduced (0.5f), 10.0f, 1.2f);

        g.setColour (juce::Colour (0xff82b8ff));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (title, rect.withHeight (26.0f).reduced (14.0f, 0.0f),
                    juce::Justification::centredLeft, false);
    };

    drawCard (echoCardBounds,   "ECHO (BPM SYNC)");
    drawCard (reverbCardBounds, "REVERB");
    drawCard (filterCardBounds, "TONE FILTER");
}

void ThrowFXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header
    auto header = area.removeFromTop (54).reduced (20, 10);
    header.removeFromLeft (130);
    bpmLabel.setBounds (header.removeFromLeft (110));

    captureButton.setBounds (header.removeFromRight (116).reduced (0, 2));
    header.removeFromRight (12);
    bufferLabel.setBounds (header.removeFromRight (156));
    header.removeFromRight (8);
    const auto ledArea = header.removeFromRight (14);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (10.0f, 10.0f);

    // Bottom FX panel
    auto fxArea = area.removeFromBottom (188).reduced (20, 10);
    const auto cardGap = 12;
    const auto totalW = fxArea.getWidth() - cardGap * 2;
    const auto echoW = static_cast<int> (totalW * 0.42f);
    const auto reverbW = static_cast<int> (totalW * 0.34f);

    auto echoCard = fxArea.removeFromLeft (echoW);
    fxArea.removeFromLeft (cardGap);
    auto reverbCard = fxArea.removeFromLeft (reverbW);
    fxArea.removeFromLeft (cardGap);
    auto filterCard = fxArea;

    echoCardBounds   = echoCard.toFloat();
    reverbCardBounds = reverbCard.toFloat();
    filterCardBounds = filterCard.toFloat();

    // Echo card layout
    auto echoInner = echoCard.withTrimmedTop (26).reduced (12, 8);
    auto echoLeft = echoInner.removeFromLeft (112);
    delayTimeLabel.setBounds (echoLeft.removeFromTop (18));
    delayTimeBox.setBounds (echoLeft.removeFromTop (28).reduced (2, 0));
    echoLeft.removeFromTop (10);
    pingPongToggle.setBounds (echoLeft.removeFromTop (26));

    const auto echoKnobW = echoInner.getWidth() / 2;
    auto fbArea = echoInner.removeFromLeft (echoKnobW);
    delayFeedbackLabel.setBounds (fbArea.removeFromTop (18));
    delayFeedbackSlider.setBounds (fbArea.reduced (2, 0));

    delayMixLabel.setBounds (echoInner.removeFromTop (18));
    delayMixSlider.setBounds (echoInner.reduced (2, 0));

    // Reverb card layout
    auto revInner = reverbCard.withTrimmedTop (26).reduced (10, 8);
    const auto revKnobW = revInner.getWidth() / 3;
    auto rSizeArea = revInner.removeFromLeft (revKnobW);
    reverbSizeLabel.setBounds (rSizeArea.removeFromTop (18));
    reverbSizeSlider.setBounds (rSizeArea.reduced (2, 0));

    auto rDampArea = revInner.removeFromLeft (revKnobW);
    reverbDampingLabel.setBounds (rDampArea.removeFromTop (18));
    reverbDampingSlider.setBounds (rDampArea.reduced (2, 0));

    reverbMixLabel.setBounds (revInner.removeFromTop (18));
    reverbMixSlider.setBounds (revInner.reduced (2, 0));

    // Filter card layout
    auto fltInner = filterCard.withTrimmedTop (26).reduced (10, 8);
    const auto fltKnobW = fltInner.getWidth() / 2;
    auto lcArea = fltInner.removeFromLeft (fltKnobW);
    lowCutLabel.setBounds (lcArea.removeFromTop (18));
    lowCutSlider.setBounds (lcArea.reduced (2, 0));

    highCutLabel.setBounds (fltInner.removeFromTop (18));
    highCutSlider.setBounds (fltInner.reduced (2, 0));

    // Transport strip below waveform
    auto transport = area.removeFromBottom (42).reduced (20, 6);
    wetOnlyToggle.setBounds (transport.removeFromRight (92));
    transport.removeFromRight (8);
    mutePassThroughToggle.setBounds (transport.removeFromRight (148));
    transport.removeFromRight (10);
    previewButton.setBounds (transport.removeFromRight (126));
    transport.removeFromRight (12);
    selectionLabel.setBounds (transport);

    // Waveform display takes remaining centre area
    waveformDisplay.setBounds (area.reduced (20, 10));
}

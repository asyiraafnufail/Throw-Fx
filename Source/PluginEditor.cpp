#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), dragButton (p)
{
    setLookAndFeel (&lookAndFeel);
    auto& apvts = audioProcessor.getAPVTS();

    // Row 1: Header (Preset + BPM + Buffer + Capture)
    presetBox.setTextWhenNothingSelected ("Preset...");
    presetBox.addItemList (ThrowFXAudioProcessor::getPresetNames(), 1);
    presetBox.onChange = [this] { handlePresetSelected(); };
    addAndMakeVisible (presetBox);

    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7cc4fa));
    bpmLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    bpmLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bpmLabel);

    bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    bufferLabel.setFont (juce::FontOptions (11.0f, juce::Font::plain));
    bufferLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bufferLabel);

    captureButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b7fff));
    captureButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    captureButton.onClick = [this] { handleCaptureClicked(); };
    addAndMakeVisible (captureButton);

    // Row 2: 4 mode tabs + All FX toggle
    const auto modeNames = FXProcessor::getModeNames();
    for (int i = 0; i < 4; ++i)
    {
        auto& tab = modeTabs[static_cast<size_t> (i)];
        tab.setButtonText (modeNames[i]);
        tab.onClick = [this, i] { handleModeTabClicked (i); };
        addAndMakeVisible (tab);
    }

    configurePillToggle (allFxToggle, juce::Colour (0xff60a5fa));
    allFxToggle.setToggleState (false, juce::dontSendNotification);
    allFxToggle.onClick = [this]
    {
        updateModeControlStates();
        resized();
        repaint();
    };

    // Row 3: Waveform
    waveformDisplay.onMarkersChanged = [this] (double inNorm, double outNorm)
    {
        audioProcessor.setMarkerRange (inNorm, outNorm);
        updateSelectionInfoLabel();
    };
    addAndMakeVisible (waveformDisplay);

    // Row 4: Action bar
    selectionLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    selectionLabel.setFont (juce::FontOptions (10.5f, juce::Font::plain));
    selectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectionLabel);

    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff10b981));
    previewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    previewButton.onClick = [this] { handlePreviewClicked(); };
    addAndMakeVisible (previewButton);

    configurePillToggle (mutePassThroughToggle, juce::Colour (0xff94a3b8));
    mutePassThroughToggle.setToggleState (audioProcessor.isMutePassThrough(), juce::dontSendNotification);
    mutePassThroughToggle.onClick = [this]
    {
        audioProcessor.setMutePassThrough (mutePassThroughToggle.getToggleState());
    };

    configurePillToggle (wetOnlyToggle, juce::Colour (0xff34d399));
    configurePillToggle (reverseToggle, juce::Colour (0xfff59e0b));

    renderStatusLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    renderStatusLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (renderStatusLabel);

    dragButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffd97706));
    dragButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    dragButton.setEnabled (false);
    addAndMakeVisible (dragButton);

    // Stutter & Tape Stop controls
    configureCaptionLabel (stutterRateLabel, "Rate");
    stutterRateBox.addItemList (FXProcessor::getDivisionNames(), 1);
    addAndMakeVisible (stutterRateBox);

    configureCaptionLabel (stutterRepeatsLabel, "Repeats");
    configureRotarySlider (stutterRepeatsSlider, juce::Colour (0xff3b82f6));

    configureCaptionLabel (stutterFadeInLabel, "Fade In");
    configureRotarySlider (stutterFadeInSlider, juce::Colour (0xff34d399));
    setPercentFormatter (stutterFadeInSlider);

    configureCaptionLabel (tapeCurveLabel, "Stop Curve");
    configureRotarySlider (tapeCurveSlider, juce::Colour (0xfff59e0b));
    setPercentFormatter (tapeCurveSlider);

    // Voice controls
    configureCaptionLabel (pitchLabel, "Pitch");
    configureRotarySlider (pitchSlider, juce::Colour (0xff60a5fa));
    setSemitoneFormatter (pitchSlider);

    configureCaptionLabel (doublerLabel, "Wide");
    configureRotarySlider (doublerSlider, juce::Colour (0xff34d399));
    setPercentFormatter (doublerSlider);

    // Module ON/OFF pills
    configurePillToggle (echoEnabledToggle, juce::Colour (0xff34d399));
    configurePillToggle (reverbEnabledToggle, juce::Colour (0xff34d399));
    configurePillToggle (filterEnabledToggle, juce::Colour (0xff34d399));

    // Echo card
    delayTimeBox.addItemList (FXProcessor::getDivisionNames(), 1);
    addAndMakeVisible (delayTimeBox);
    configurePillToggle (pingPongToggle, juce::Colour (0xff60a5fa));

    configureRotarySlider (delayFeedbackSlider, juce::Colour (0xff3b82f6));
    setPercentFormatter (delayFeedbackSlider);
    configureRotarySlider (delayMixSlider, juce::Colour (0xff3b82f6));
    setPercentFormatter (delayMixSlider);

    // Reverb card
    configureRotarySlider (reverbSizeSlider, juce::Colour (0xff38bdf8));
    setPercentFormatter (reverbSizeSlider);
    configureRotarySlider (reverbDampingSlider, juce::Colour (0xff38bdf8));
    setPercentFormatter (reverbDampingSlider);
    configureRotarySlider (reverbMixSlider, juce::Colour (0xff38bdf8));
    setPercentFormatter (reverbMixSlider);

    // Filter card
    configureRotarySlider (lowCutSlider, juce::Colour (0xff34d399));
    setFrequencyFormatter (lowCutSlider);
    configureRotarySlider (highCutSlider, juce::Colour (0xff34d399));
    setFrequencyFormatter (highCutSlider);

    configureCaptionLabel (delayTimeLabel, "Time");
    configureCaptionLabel (delayFeedbackLabel, "Feedback");
    configureCaptionLabel (delayMixLabel, "Mix");
    configureCaptionLabel (reverbSizeLabel, "Size");
    configureCaptionLabel (reverbDampingLabel, "Damping");
    configureCaptionLabel (reverbMixLabel, "Mix");
    configureCaptionLabel (lowCutLabel, "Low-Cut");
    configureCaptionLabel (highCutLabel, "High-Cut");

    // APVTS attachments
    reverseAtt        = std::make_unique<ButtonAttachment>   (apvts, "reverse", reverseToggle);
    pitchAtt          = std::make_unique<SliderAttachment>   (apvts, "pitchSemitones", pitchSlider);
    doublerAtt        = std::make_unique<SliderAttachment>   (apvts, "doublerMix", doublerSlider);
    tapeCurveAtt      = std::make_unique<SliderAttachment>   (apvts, "tapeStopCurve", tapeCurveSlider);
    echoEnabledAtt    = std::make_unique<ButtonAttachment>   (apvts, "echoEnabled", echoEnabledToggle);
    delayTimeAtt      = std::make_unique<ComboBoxAttachment> (apvts, "delayTime", delayTimeBox);
    pingPongAtt       = std::make_unique<ButtonAttachment>   (apvts, "pingPong", pingPongToggle);
    delayFeedbackAtt  = std::make_unique<SliderAttachment>   (apvts, "delayFeedback", delayFeedbackSlider);
    delayMixAtt       = std::make_unique<SliderAttachment>   (apvts, "delayMix", delayMixSlider);
    reverbEnabledAtt  = std::make_unique<ButtonAttachment>   (apvts, "reverbEnabled", reverbEnabledToggle);
    reverbSizeAtt     = std::make_unique<SliderAttachment>   (apvts, "reverbSize", reverbSizeSlider);
    reverbDampingAtt  = std::make_unique<SliderAttachment>   (apvts, "reverbDamping", reverbDampingSlider);
    reverbMixAtt      = std::make_unique<SliderAttachment>   (apvts, "reverbMix", reverbMixSlider);
    filterEnabledAtt  = std::make_unique<ButtonAttachment>   (apvts, "filterEnabled", filterEnabledToggle);
    lowCutAtt         = std::make_unique<SliderAttachment>   (apvts, "lowCut", lowCutSlider);
    highCutAtt        = std::make_unique<SliderAttachment>   (apvts, "highCut", highCutSlider);
    stutterRateAtt    = std::make_unique<ComboBoxAttachment> (apvts, "stutterRate", stutterRateBox);
    stutterRepeatsAtt = std::make_unique<SliderAttachment>   (apvts, "stutterRepeats", stutterRepeatsSlider);
    stutterFadeInAtt  = std::make_unique<SliderAttachment>   (apvts, "stutterFadeIn", stutterFadeInSlider);
    wetOnlyAtt        = std::make_unique<ButtonAttachment>   (apvts, "wetOnly", wetOnlyToggle);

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
    updateRenderStatusUI();
    updateModeControlStates();

    // Compact size tuned for 1280x800 @ 200% DPI Boot Camp displays
    setSize (760, 450);
    setResizable (true, true);
    setResizeLimits (680, 400, 1200, 760);

    startTimerHz (20);
}

ThrowFXAudioProcessorEditor::~ThrowFXAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ThrowFXAudioProcessorEditor::configureRotarySlider (juce::Slider& slider, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);
}

void ThrowFXAudioProcessorEditor::configureLinearSlider (juce::Slider& slider, juce::Colour trackColour, int textBoxW)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, textBoxW, 20);
    slider.setColour (juce::Slider::trackColourId, trackColour);
    addAndMakeVisible (slider);
}

void ThrowFXAudioProcessorEditor::configureCaptionLabel (juce::Label& label,
                                                         const juce::String& text,
                                                         juce::Justification just)
{
    label.setText (text, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    label.setFont (juce::FontOptions (10.5f, juce::Font::plain));
    label.setJustificationType (just);
    addAndMakeVisible (label);
}

void ThrowFXAudioProcessorEditor::configurePillToggle (juce::ToggleButton& button, juce::Colour accent)
{
    button.setColour (juce::ToggleButton::textColourId, accent);
    addAndMakeVisible (button);
}

void ThrowFXAudioProcessorEditor::setPercentFormatter (juce::Slider& slider)
{
    slider.textFromValueFunction = [] (double value)
    {
        return juce::String (juce::roundToInt (value * 100.0)) + "%";
    };
    slider.valueFromTextFunction = [] (const juce::String& text)
    {
        return text.trim().removeCharacters ("%").getDoubleValue() * 0.01;
    };
    slider.updateText();
}

void ThrowFXAudioProcessorEditor::setFrequencyFormatter (juce::Slider& slider)
{
    slider.textFromValueFunction = [] (double hz)
    {
        if (hz >= 1000.0)
            return juce::String (hz * 0.001, 1) + " kHz";
        return juce::String (juce::roundToInt (hz)) + " Hz";
    };
    slider.valueFromTextFunction = [] (const juce::String& text)
    {
        auto lower = text.trim().toLowerCase();
        if (lower.contains ("khz"))
            return lower.getDoubleValue() * 1000.0;
        return lower.getDoubleValue();
    };
    slider.updateText();
}

void ThrowFXAudioProcessorEditor::setSemitoneFormatter (juce::Slider& slider)
{
    slider.textFromValueFunction = [] (double value)
    {
        const auto st = juce::roundToInt (value);
        if (st > 0)
            return "+" + juce::String (st) + " st";
        return juce::String (st) + " st";
    };
    slider.valueFromTextFunction = [] (const juce::String& text)
    {
        return text.trim().removeCharacters ("st+ ").getDoubleValue();
    };
    slider.updateText();
}

void ThrowFXAudioProcessorEditor::handleModeTabClicked (int modeIndex)
{
    if (auto* param = audioProcessor.getAPVTS().getParameter ("mode"))
    {
        const auto norm = param->convertTo0to1 (static_cast<float> (std::clamp (modeIndex, 0, 3)));
        param->beginChangeGesture();
        param->setValueNotifyingHost (norm);
        param->endChangeGesture();
    }
    updateModeControlStates();
}

void ThrowFXAudioProcessorEditor::handlePresetSelected()
{
    const auto idx = presetBox.getSelectedItemIndex();
    if (idx >= 0)
    {
        audioProcessor.applyPreset (idx);
        updateModeControlStates();
    }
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
    updateRenderStatusUI();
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
        selectionLabel.setText ("--", juce::dontSendNotification);
        return;
    }

    const auto inSec = waveformDisplay.getInMarker() * totalSec;
    const auto outSec = waveformDisplay.getOutMarker() * totalSec;
    const auto durSec = std::max (0.0, outSec - inSec);

    selectionLabel.setText (
        juce::String (inSec, 2) + "-" + juce::String (outSec, 2) + "s (" + juce::String (durSec, 2) + "s)",
        juce::dontSendNotification);
}

void ThrowFXAudioProcessorEditor::updateRenderStatusUI()
{
    const auto status = audioProcessor.getRenderStatus();
    switch (status)
    {
        case OfflineRenderer::Status::Idle:
            renderStatusLabel.setText ("Idle", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff64748b));
            dragButton.setEnabled (false);
            break;
        case OfflineRenderer::Status::Rendering:
            renderStatusLabel.setText ("Rendering...", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff59e0b));
            dragButton.setEnabled (false);
            break;
        case OfflineRenderer::Status::Ready:
            renderStatusLabel.setText ("Ready", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff34d399));
            dragButton.setEnabled (true);
            break;
        case OfflineRenderer::Status::Error:
            renderStatusLabel.setText ("Error", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffef4444));
            dragButton.setEnabled (false);
            break;
    }
}

void ThrowFXAudioProcessorEditor::updateModeControlStates()
{
    const auto params = audioProcessor.getCurrentFXParameters();
    const auto mode = std::clamp (params.modeIndex, 0, 3);
    const bool showAllFX = allFxToggle.getToggleState();

    // Update tab highlight
    for (int i = 0; i < 4; ++i)
    {
        const bool active = (i == mode);
        auto& tab = modeTabs[static_cast<size_t> (i)];
        tab.setColour (juce::TextButton::buttonColourId,
                       active ? juce::Colour (0xff2b7fff) : juce::Colour (0xff171d27));
        tab.setColour (juce::TextButton::textColourOffId,
                       active ? juce::Colours::white : juce::Colour (0xff94a3b8));
        tab.repaint();
    }

    const bool showEchoCard   = showAllFX || (mode == 0);
    const bool showReverbCard = showAllFX || (mode == 0);
    const bool showFilterCard = showAllFX || (mode == 0);

    const bool showStutterControls = (mode == 1);
    const bool showTapeControls    = (mode == 3);
    const bool showSweepSimple     = (! showAllFX && mode == 2);
    const bool showVoiceControls   = showAllFX || (mode == 1) || (mode == 3);

    // Echo controls
    echoEnabledToggle.setVisible (showEchoCard);
    delayTimeLabel.setVisible (showEchoCard);
    delayTimeBox.setVisible (showEchoCard);
    pingPongToggle.setVisible (showEchoCard);
    delayFeedbackLabel.setVisible (showEchoCard);
    delayFeedbackSlider.setVisible (showEchoCard);
    delayMixLabel.setVisible (showEchoCard);
    delayMixSlider.setVisible (showEchoCard);

    // Reverb controls
    reverbEnabledToggle.setVisible (showReverbCard);
    reverbSizeLabel.setVisible (showReverbCard || showSweepSimple);
    reverbSizeSlider.setVisible (showReverbCard || showSweepSimple);
    reverbDampingLabel.setVisible (showReverbCard);
    reverbDampingSlider.setVisible (showReverbCard);
    reverbMixLabel.setVisible (showReverbCard || showSweepSimple);
    reverbMixSlider.setVisible (showReverbCard || showSweepSimple);

    // Filter controls
    filterEnabledToggle.setVisible (showFilterCard);
    lowCutLabel.setVisible (showFilterCard || showSweepSimple);
    lowCutSlider.setVisible (showFilterCard || showSweepSimple);
    highCutLabel.setVisible (showFilterCard || showSweepSimple);
    highCutSlider.setVisible (showFilterCard || showSweepSimple);

    // Mode-specific controls
    stutterRateLabel.setVisible (showStutterControls);
    stutterRateBox.setVisible (showStutterControls);
    stutterRepeatsLabel.setVisible (showStutterControls);
    stutterRepeatsSlider.setVisible (showStutterControls);
    stutterFadeInLabel.setVisible (showStutterControls);
    stutterFadeInSlider.setVisible (showStutterControls);

    tapeCurveLabel.setVisible (showTapeControls);
    tapeCurveSlider.setVisible (showTapeControls);

    pitchLabel.setVisible (showVoiceControls);
    pitchSlider.setVisible (showVoiceControls);
    doublerLabel.setVisible (showVoiceControls);
    doublerSlider.setVisible (showVoiceControls);

    // Dynamic labels for Sweep simple mode
    reverbSizeLabel.setText (showSweepSimple ? "Sweep Size" : "Size", juce::dontSendNotification);
    reverbMixLabel.setText  (showSweepSimple ? "Sweep Mix"  : "Mix",  juce::dontSendNotification);

    // Switch linear vs rotary style smoothly depending on All FX strip vs simple card
    const bool useCompactStrip = showAllFX && (showStutterControls || showTapeControls || showVoiceControls);
    auto setStyle = [] (juce::Slider& s, bool linear, int boxW)
    {
        if (linear)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, boxW, 20);
        }
        else
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
        }
    };

    if (mode != lastDisplayedMode || showAllFX != lastAllFxState)
    {
        setStyle (stutterRepeatsSlider, useCompactStrip, 28);
        setStyle (stutterFadeInSlider,  useCompactStrip, 38);
        setStyle (tapeCurveSlider,      useCompactStrip, 40);
        setStyle (pitchSlider,          useCompactStrip, 42);
        setStyle (doublerSlider,        useCompactStrip, 38);

        lastDisplayedMode = mode;
        lastAllFxState = showAllFX;
        resized();
        repaint();
    }

    // Enable/disable based on module ON/OFF toggles
    const bool echoOn = params.echoEnabled;
    delayTimeLabel.setEnabled (echoOn);
    delayTimeBox.setEnabled (echoOn);
    pingPongToggle.setEnabled (echoOn);
    delayFeedbackLabel.setEnabled (echoOn);
    delayFeedbackSlider.setEnabled (echoOn);
    delayMixLabel.setEnabled (echoOn);
    delayMixSlider.setEnabled (echoOn);

    const bool revOn = showSweepSimple || params.reverbEnabled;
    reverbSizeLabel.setEnabled (revOn);
    reverbSizeSlider.setEnabled (revOn);
    reverbDampingLabel.setEnabled (revOn);
    reverbDampingSlider.setEnabled (revOn);
    reverbMixLabel.setEnabled (revOn);
    reverbMixSlider.setEnabled (revOn);

    const bool fltOn = showSweepSimple || params.filterEnabled;
    lowCutLabel.setEnabled (fltOn);
    lowCutSlider.setEnabled (fltOn);
    highCutLabel.setEnabled (fltOn);
    highCutSlider.setEnabled (fltOn);
}

void ThrowFXAudioProcessorEditor::timerCallback()
{
    const auto peak = audioProcessor.consumeLiveInputPeak();
    smoothedPeak = std::max (peak, smoothedPeak * 0.78f);

    bufferLabel.setText (juce::String (audioProcessor.getBufferedSeconds(), 1) + "/15s",
                         juce::dontSendNotification);
    bpmLabel.setText (juce::String (audioProcessor.getHostBpm(), 0) + " BPM",
                      juce::dontSendNotification);

    const bool muteState = audioProcessor.isMutePassThrough();
    if (mutePassThroughToggle.getToggleState() != muteState)
        mutePassThroughToggle.setToggleState (muteState, juce::dontSendNotification);

    const bool playing = audioProcessor.isPreviewPlaying();
    const bool ready = (audioProcessor.getRenderStatus() == OfflineRenderer::Status::Ready);
    previewButton.setButtonText (playing ? "Stop" : "Play");
    previewButton.setColour (juce::TextButton::buttonColourId,
                             playing ? juce::Colour (0xffef4444) : juce::Colour (0xff10b981));
    previewButton.setEnabled (playing || ready);

    updateRenderStatusUI();
    updateModeControlStates();

    if (! ledBounds.isEmpty())
        repaint (ledBounds.expanded (4.0f).toNearestInt());
}

void ThrowFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg (juce::Colour (0xff131822), 0.0f, 0.0f,
                             juce::Colour (0xff0c0f15), 0.0f, bounds.getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // Header title
    const auto headerArea = bounds.withHeight (42.0f).reduced (14.0f, 7.0f);
    g.setColour (juce::Colour (0xfff1f5f9));
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText ("ThrowFX", headerArea.withWidth (92.0f), juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff232b3a));
    g.drawHorizontalLine (42, 14.0f, bounds.getWidth() - 14.0f);

    // Live input LED
    if (! ledBounds.isEmpty())
    {
        const auto active = smoothedPeak > 0.005f;
        const auto brightness = std::clamp (smoothedPeak * 1.5f, 0.0f, 1.0f);
        const auto ledColour = active
            ? juce::Colour (0xff34d399).interpolatedWith (juce::Colour (0xfffacc15), std::clamp (smoothedPeak - 0.5f, 0.0f, 1.0f))
            : juce::Colour (0xff334155);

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

        g.setColour (juce::Colour (0xff161c26));
        g.fillRoundedRectangle (rect, 9.0f);
        g.setColour (juce::Colour (0xff263042));
        g.drawRoundedRectangle (rect.reduced (0.5f), 9.0f, 1.0f);

        if (title.isNotEmpty())
        {
            g.setColour (juce::Colour (0xffcbd5e1));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (title, rect.withHeight (26.0f).reduced (12.0f, 0.0f),
                        juce::Justification::centredLeft, false);
        }
    };

    drawCard (voiceStripBounds, {});
    drawCard (singleCardBounds, singleCardTitle);
    drawCard (echoCardBounds,   "ECHO");
    drawCard (reverbCardBounds, "REVERB");
    drawCard (filterCardBounds, "FILTER");
}

void ThrowFXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Row 1: Header (42 px)
    auto header = area.removeFromTop (42).reduced (14, 8);
    header.removeFromLeft (92);
    presetBox.setBounds (header.removeFromLeft (180));

    captureButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    bufferLabel.setBounds (header.removeFromRight (52));
    header.removeFromRight (4);
    const auto ledArea = header.removeFromRight (12);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (8.0f, 8.0f);
    header.removeFromRight (8);
    bpmLabel.setBounds (header.removeFromRight (64));

    // Row 2: Mode tabs + All FX toggle (32 px)
    auto tabRow = area.removeFromTop (32).reduced (14, 4);
    allFxToggle.setBounds (tabRow.removeFromRight (64));
    const auto tabGap = 6;
    for (int i = 0; i < 4; ++i)
    {
        const int tabW = (i == 3) ? 92 : 76;
        modeTabs[static_cast<size_t> (i)].setBounds (tabRow.removeFromLeft (tabW));
        tabRow.removeFromLeft (tabGap);
    }

    const auto mode = std::clamp (audioProcessor.getCurrentFXParameters().modeIndex, 0, 3);
    const bool showAllFX = allFxToggle.getToggleState();

    singleCardBounds = {};
    singleCardTitle = {};
    voiceStripBounds = {};
    echoCardBounds = {};
    reverbCardBounds = {};
    filterCardBounds = {};

    // Row 5: Bottom control panel (140 px)
    auto panelArea = area.removeFromBottom (140).reduced (14, 5);

    if (showAllFX || mode == 0)
    {
        // Full 3-card view (ECHO, REVERB, FILTER)
        const auto cardGap = 10;
        const auto totalW = panelArea.getWidth() - cardGap * 2;
        const auto echoW = static_cast<int> (totalW * 0.42f);
        const auto reverbW = static_cast<int> (totalW * 0.34f);

        auto echoCard = panelArea.removeFromLeft (echoW);
        panelArea.removeFromLeft (cardGap);
        auto reverbCard = panelArea.removeFromLeft (reverbW);
        panelArea.removeFromLeft (cardGap);
        auto filterCard = panelArea;

        echoCardBounds   = echoCard.toFloat();
        reverbCardBounds = reverbCard.toFloat();
        filterCardBounds = filterCard.toFloat();

        echoEnabledToggle.setBounds (echoCard.getRight() - 44, echoCard.getY() + 4, 38, 19);
        reverbEnabledToggle.setBounds (reverbCard.getRight() - 44, reverbCard.getY() + 4, 38, 19);
        filterEnabledToggle.setBounds (filterCard.getRight() - 44, filterCard.getY() + 4, 38, 19);

        auto echoInner = echoCard.withTrimmedTop (25).reduced (8, 4);
        auto echoLeft = echoInner.removeFromLeft (90);
        delayTimeLabel.setBounds (echoLeft.removeFromTop (14));
        delayTimeBox.setBounds (echoLeft.removeFromTop (24));
        echoLeft.removeFromTop (8);
        pingPongToggle.setBounds (echoLeft.removeFromTop (22));

        const auto echoKnobW = echoInner.getWidth() / 2;
        auto fbArea = echoInner.removeFromLeft (echoKnobW);
        delayFeedbackLabel.setBounds (fbArea.removeFromTop (14));
        delayFeedbackSlider.setBounds (fbArea.reduced (2, 0));
        delayMixLabel.setBounds (echoInner.removeFromTop (14));
        delayMixSlider.setBounds (echoInner.reduced (2, 0));

        auto revInner = reverbCard.withTrimmedTop (25).reduced (6, 4);
        const auto revKnobW = revInner.getWidth() / 3;
        auto rSizeArea = revInner.removeFromLeft (revKnobW);
        reverbSizeLabel.setBounds (rSizeArea.removeFromTop (14));
        reverbSizeSlider.setBounds (rSizeArea.reduced (1, 0));
        auto rDampArea = revInner.removeFromLeft (revKnobW);
        reverbDampingLabel.setBounds (rDampArea.removeFromTop (14));
        reverbDampingSlider.setBounds (rDampArea.reduced (1, 0));
        reverbMixLabel.setBounds (revInner.removeFromTop (14));
        reverbMixSlider.setBounds (revInner.reduced (1, 0));

        auto fltInner = filterCard.withTrimmedTop (25).reduced (6, 4);
        const auto fltKnobW = fltInner.getWidth() / 2;
        auto lcArea = fltInner.removeFromLeft (fltKnobW);
        lowCutLabel.setBounds (lcArea.removeFromTop (14));
        lowCutSlider.setBounds (lcArea.reduced (2, 0));
        highCutLabel.setBounds (fltInner.removeFromTop (14));
        highCutSlider.setBounds (fltInner.reduced (2, 0));

        if (showAllFX)
        {
            auto strip = area.removeFromBottom (34).reduced (14, 3);
            voiceStripBounds = strip.toFloat();
            auto sInner = strip.reduced (10, 2);

            doublerSlider.setBounds (sInner.removeFromRight (110));
            doublerLabel.setBounds (sInner.removeFromRight (34));
            sInner.removeFromRight (10);
            pitchSlider.setBounds (sInner.removeFromRight (120));
            pitchLabel.setBounds (sInner.removeFromRight (34));
            sInner.removeFromRight (12);

            if (mode == 1)
            {
                stutterRateLabel.setBounds (sInner.removeFromLeft (30));
                stutterRateBox.setBounds (sInner.removeFromLeft (66).reduced (0, 1));
                sInner.removeFromLeft (8);
                stutterRepeatsLabel.setBounds (sInner.removeFromLeft (28));
                stutterRepeatsSlider.setBounds (sInner.removeFromLeft (92));
                sInner.removeFromLeft (8);
                stutterFadeInLabel.setBounds (sInner.removeFromLeft (34));
                stutterFadeInSlider.setBounds (sInner);
            }
            else if (mode == 3)
            {
                tapeCurveLabel.setBounds (sInner.removeFromLeft (64));
                tapeCurveSlider.setBounds (sInner.removeFromLeft (180));
            }
        }
    }
    else if (mode == 1)
    {
        // Simple STUTTER view: 1 spacious card (Rate, Repeats, Fade In, Pitch, Wide)
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "STUTTER CONTROLS";
        auto inner = panelArea.withTrimmedTop (26).reduced (16, 6);
        const auto colW = inner.getWidth() / 5;

        auto c1 = inner.removeFromLeft (colW).reduced (6, 0);
        stutterRateLabel.setBounds (c1.removeFromTop (16));
        stutterRateBox.setBounds (c1.removeFromTop (28).translated (0, 18));

        auto c2 = inner.removeFromLeft (colW).reduced (4, 0);
        stutterRepeatsLabel.setBounds (c2.removeFromTop (16));
        stutterRepeatsSlider.setBounds (c2);

        auto c3 = inner.removeFromLeft (colW).reduced (4, 0);
        stutterFadeInLabel.setBounds (c3.removeFromTop (16));
        stutterFadeInSlider.setBounds (c3);

        auto c4 = inner.removeFromLeft (colW).reduced (4, 0);
        pitchLabel.setBounds (c4.removeFromTop (16));
        pitchSlider.setBounds (c4);

        auto c5 = inner.reduced (4, 0);
        doublerLabel.setBounds (c5.removeFromTop (16));
        doublerSlider.setBounds (c5);
    }
    else if (mode == 2)
    {
        // Simple SWEEP view: 1 spacious card (Sweep Size, Sweep Mix, Low-Cut, High-Cut)
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "PRE-VOCAL SWEEP CONTROLS";
        auto inner = panelArea.withTrimmedTop (26).reduced (24, 6);
        const auto colW = inner.getWidth() / 4;

        auto c1 = inner.removeFromLeft (colW).reduced (8, 0);
        reverbSizeLabel.setBounds (c1.removeFromTop (16));
        reverbSizeSlider.setBounds (c1);

        auto c2 = inner.removeFromLeft (colW).reduced (8, 0);
        reverbMixLabel.setBounds (c2.removeFromTop (16));
        reverbMixSlider.setBounds (c2);

        auto c3 = inner.removeFromLeft (colW).reduced (8, 0);
        lowCutLabel.setBounds (c3.removeFromTop (16));
        lowCutSlider.setBounds (c3);

        auto c4 = inner.reduced (8, 0);
        highCutLabel.setBounds (c4.removeFromTop (16));
        highCutSlider.setBounds (c4);
    }
    else if (mode == 3)
    {
        // Simple TAPE STOP view: 1 spacious card (Stop Curve, Pitch, Wide)
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "TAPE STOP CONTROLS";
        auto inner = panelArea.withTrimmedTop (26).reduced (48, 6);
        const auto colW = inner.getWidth() / 3;

        auto c1 = inner.removeFromLeft (colW).reduced (12, 0);
        tapeCurveLabel.setBounds (c1.removeFromTop (16));
        tapeCurveSlider.setBounds (c1);

        auto c2 = inner.removeFromLeft (colW).reduced (12, 0);
        pitchLabel.setBounds (c2.removeFromTop (16));
        pitchSlider.setBounds (c2);

        auto c3 = inner.reduced (12, 0);
        doublerLabel.setBounds (c3.removeFromTop (16));
        doublerSlider.setBounds (c3);
    }

    // Row 4: Action bar (36 px)
    auto transport = area.removeFromBottom (36).reduced (14, 5);
    dragButton.setBounds (transport.removeFromRight (120));
    transport.removeFromRight (6);
    renderStatusLabel.setBounds (transport.removeFromRight (72));
    transport.removeFromRight (6);
    reverseToggle.setBounds (transport.removeFromRight (64));
    transport.removeFromRight (4);
    wetOnlyToggle.setBounds (transport.removeFromRight (68));
    transport.removeFromRight (4);
    mutePassThroughToggle.setBounds (transport.removeFromRight (48));
    transport.removeFromRight (6);
    previewButton.setBounds (transport.removeFromRight (56));
    transport.removeFromRight (8);
    selectionLabel.setBounds (transport);

    // Row 3: Waveform fills remaining centre space
    waveformDisplay.setBounds (area.reduced (14, 5));
}

#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), dragButton (p)
{
    setLookAndFeel (&lookAndFeel);
    auto& apvts = audioProcessor.getAPVTS();

    // Row 1: Header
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

    // Row 2: 4 mode tabs + zoom buttons + All FX toggle
    const auto modeNames = FXProcessor::getModeNames();
    for (int i = 0; i < 4; ++i)
    {
        auto& tab = modeTabs[static_cast<size_t> (i)];
        tab.setButtonText (modeNames[i]);
        tab.onClick = [this, i] { handleModeTabClicked (i); };
        addAndMakeVisible (tab);
    }

    auto configureZoomBtn = [this] (juce::TextButton& btn, std::function<void()> fn)
    {
        btn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff171d27));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffcbd5e1));
        btn.onClick = std::move (fn);
        addAndMakeVisible (btn);
    };
    configureZoomBtn (zoomOutButton,   [this] { waveformDisplay.zoomOut(); });
    configureZoomBtn (zoomResetButton, [this] { waveformDisplay.resetZoom(); });
    configureZoomBtn (zoomInButton,    [this] { waveformDisplay.zoomIn(); });

    configurePillToggle (allFxToggle, juce::Colour (0xff60a5fa));
    allFxToggle.setToggleState (false, juce::dontSendNotification);
    allFxToggle.onClick = [this]
    {
        updateModeControlStates();
        resized();
        repaint();
    };

    // Row 3: Waveform display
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

    rawPreviewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff334155));
    rawPreviewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    rawPreviewButton.onClick = [this] { handleRawPreviewClicked(); };
    addAndMakeVisible (rawPreviewButton);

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

    // Sweep controls
    configureCaptionLabel (sweepLengthLabel, "Length");
    sweepLengthBox.addItemList (FXProcessor::getSweepLengthNames(), 1);
    addAndMakeVisible (sweepLengthBox);
    configureCaptionLabel (sweepCurveLabel, "Curve");
    configureRotarySlider (sweepCurveSlider, juce::Colour (0xff38bdf8));
    setPercentFormatter (sweepCurveSlider);

    // Stutter controls
    configureCaptionLabel (stutterRateLabel, "Rate");
    stutterRateBox.addItemList (FXProcessor::getDivisionNames(), 1);
    addAndMakeVisible (stutterRateBox);
    configureCaptionLabel (stutterRepeatsLabel, "Repeats");
    configureRotarySlider (stutterRepeatsSlider, juce::Colour (0xff3b82f6));
    configureCaptionLabel (stutterFadeInLabel, "Fade In");
    configureRotarySlider (stutterFadeInSlider, juce::Colour (0xff34d399));
    setPercentFormatter (stutterFadeInSlider);

    // Tape Stop control
    configureCaptionLabel (tapeCurveLabel, "Stop Curve");
    configureRotarySlider (tapeCurveSlider, juce::Colour (0xfff59e0b));
    setPercentFormatter (tapeCurveSlider);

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
    configureCaptionLabel (reverbMixLabel, "Mix");
    configureCaptionLabel (lowCutLabel, "Low-Cut");
    configureCaptionLabel (highCutLabel, "High-Cut");

    // APVTS attachments
    reverseAtt        = std::make_unique<ButtonAttachment>   (apvts, "reverse", reverseToggle);
    sweepLengthAtt    = std::make_unique<ComboBoxAttachment> (apvts, "sweepLength", sweepLengthBox);
    sweepCurveAtt     = std::make_unique<SliderAttachment>   (apvts, "sweepCurve", sweepCurveSlider);
    tapeCurveAtt      = std::make_unique<SliderAttachment>   (apvts, "tapeStopCurve", tapeCurveSlider);
    echoEnabledAtt    = std::make_unique<ButtonAttachment>   (apvts, "echoEnabled", echoEnabledToggle);
    delayTimeAtt      = std::make_unique<ComboBoxAttachment> (apvts, "delayTime", delayTimeBox);
    pingPongAtt       = std::make_unique<ButtonAttachment>   (apvts, "pingPong", pingPongToggle);
    delayFeedbackAtt  = std::make_unique<SliderAttachment>   (apvts, "delayFeedback", delayFeedbackSlider);
    delayMixAtt       = std::make_unique<SliderAttachment>   (apvts, "delayMix", delayMixSlider);
    reverbEnabledAtt  = std::make_unique<ButtonAttachment>   (apvts, "reverbEnabled", reverbEnabledToggle);
    reverbSizeAtt     = std::make_unique<SliderAttachment>   (apvts, "reverbSize", reverbSizeSlider);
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

void ThrowFXAudioProcessorEditor::configureCaptionLabel (juce::Label& label, const juce::String& text)
{
    label.setText (text, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    label.setFont (juce::FontOptions (10.5f, juce::Font::plain));
    label.setJustificationType (juce::Justification::centred);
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
    if (audioProcessor.isPreviewPlaying() && ! audioProcessor.isRawPreviewPlaying())
        audioProcessor.stopPreview();
    else
        audioProcessor.startPreview();
}

void ThrowFXAudioProcessorEditor::handleRawPreviewClicked()
{
    if (audioProcessor.isRawPreviewPlaying())
        audioProcessor.stopPreview();
    else
        audioProcessor.startRawPreview();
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

    const bool showThreeCards = showAllFX || (mode == 0);
    const bool isStutter  = (mode == 1);
    const bool isSweep    = (mode == 2);
    const bool isTapeStop = (mode == 3);
    const bool showSweepSimple = (! showAllFX && isSweep);

    // Echo card
    echoEnabledToggle.setVisible (showThreeCards);
    delayTimeLabel.setVisible (showThreeCards);
    delayTimeBox.setVisible (showThreeCards);
    pingPongToggle.setVisible (showThreeCards);
    delayFeedbackLabel.setVisible (showThreeCards);
    delayFeedbackSlider.setVisible (showThreeCards);
    delayMixLabel.setVisible (showThreeCards);
    delayMixSlider.setVisible (showThreeCards);

    // Reverb card
    reverbEnabledToggle.setVisible (showThreeCards);
    reverbSizeLabel.setVisible (showThreeCards || showSweepSimple);
    reverbSizeSlider.setVisible (showThreeCards || showSweepSimple);
    reverbMixLabel.setVisible (showThreeCards);
    reverbMixSlider.setVisible (showThreeCards);

    // Filter card
    filterEnabledToggle.setVisible (showThreeCards);
    lowCutLabel.setVisible (showThreeCards || showSweepSimple);
    lowCutSlider.setVisible (showThreeCards || showSweepSimple);
    highCutLabel.setVisible (showThreeCards || showSweepSimple);
    highCutSlider.setVisible (showThreeCards || showSweepSimple);

    // Mode controls
    sweepLengthLabel.setVisible (isSweep);
    sweepLengthBox.setVisible (isSweep);
    sweepCurveLabel.setVisible (isSweep);
    sweepCurveSlider.setVisible (isSweep);

    stutterRateLabel.setVisible (isStutter);
    stutterRateBox.setVisible (isStutter);
    stutterRepeatsLabel.setVisible (isStutter);
    stutterRepeatsSlider.setVisible (isStutter);
    stutterFadeInLabel.setVisible (isStutter);
    stutterFadeInSlider.setVisible (isStutter);

    tapeCurveLabel.setVisible (isTapeStop);
    tapeCurveSlider.setVisible (isTapeStop);

    reverbSizeLabel.setText (showSweepSimple ? "Space" : "Size", juce::dontSendNotification);

    const bool useCompactStrip = showAllFX && (isStutter || isSweep || isTapeStop);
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
        setStyle (sweepCurveSlider,     useCompactStrip, 38);
        setStyle (stutterRepeatsSlider, useCompactStrip, 28);
        setStyle (stutterFadeInSlider,  useCompactStrip, 38);
        setStyle (tapeCurveSlider,      useCompactStrip, 40);

        lastDisplayedMode = mode;
        lastAllFxState = showAllFX;
        resized();
        repaint();
    }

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

    const bool hasCap = audioProcessor.hasCapturedAudio();
    const bool playing = audioProcessor.isPreviewPlaying();
    const bool rawPlaying = audioProcessor.isRawPreviewPlaying();
    const bool fxPlaying = playing && ! rawPlaying;
    const bool ready = (audioProcessor.getRenderStatus() == OfflineRenderer::Status::Ready);

    rawPreviewButton.setButtonText (rawPlaying ? "Stop" : "Raw");
    rawPreviewButton.setColour (juce::TextButton::buttonColourId,
                                rawPlaying ? juce::Colour (0xffef4444) : juce::Colour (0xff334155));
    rawPreviewButton.setEnabled (hasCap);

    previewButton.setButtonText (fxPlaying ? "Stop" : "Play FX");
    previewButton.setColour (juce::TextButton::buttonColourId,
                             fxPlaying ? juce::Colour (0xffef4444) : juce::Colour (0xff10b981));
    previewButton.setEnabled (fxPlaying || ready);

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

    drawCard (modeStripBounds,  {});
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
    presetBox.setBounds (header.removeFromLeft (188));

    captureButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    bufferLabel.setBounds (header.removeFromRight (52));
    header.removeFromRight (4);
    const auto ledArea = header.removeFromRight (12);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (8.0f, 8.0f);
    header.removeFromRight (8);
    bpmLabel.setBounds (header.removeFromRight (64));

    // Row 2: Mode tabs + Zoom controls + All FX (32 px)
    auto tabRow = area.removeFromTop (32).reduced (14, 4);
    allFxToggle.setBounds (tabRow.removeFromRight (60));
    tabRow.removeFromRight (8);
    zoomInButton.setBounds (tabRow.removeFromRight (26));
    tabRow.removeFromRight (3);
    zoomResetButton.setBounds (tabRow.removeFromRight (34));
    tabRow.removeFromRight (3);
    zoomOutButton.setBounds (tabRow.removeFromRight (26));

    const auto tabGap = 6;
    for (int i = 0; i < 4; ++i)
    {
        const int tabW = (i == 3) ? 88 : 74;
        modeTabs[static_cast<size_t> (i)].setBounds (tabRow.removeFromLeft (tabW));
        tabRow.removeFromLeft (tabGap);
    }

    const auto mode = std::clamp (audioProcessor.getCurrentFXParameters().modeIndex, 0, 3);
    const bool showAllFX = allFxToggle.getToggleState();

    singleCardBounds = {};
    singleCardTitle = {};
    modeStripBounds = {};
    echoCardBounds = {};
    reverbCardBounds = {};
    filterCardBounds = {};

    // Row 5: Bottom control panel (140 px)
    auto panelArea = area.removeFromBottom (140).reduced (14, 5);

    if (showAllFX || mode == 0)
    {
        const auto cardGap = 10;
        const auto totalW = panelArea.getWidth() - cardGap * 2;
        const auto echoW = static_cast<int> (totalW * 0.45f);
        const auto reverbW = static_cast<int> (totalW * 0.275f);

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
        const auto revKnobW = revInner.getWidth() / 2;
        auto rSizeArea = revInner.removeFromLeft (revKnobW);
        reverbSizeLabel.setBounds (rSizeArea.removeFromTop (14));
        reverbSizeSlider.setBounds (rSizeArea.reduced (2, 0));
        reverbMixLabel.setBounds (revInner.removeFromTop (14));
        reverbMixSlider.setBounds (revInner.reduced (2, 0));

        auto fltInner = filterCard.withTrimmedTop (25).reduced (6, 4);
        const auto fltKnobW = fltInner.getWidth() / 2;
        auto lcArea = fltInner.removeFromLeft (fltKnobW);
        lowCutLabel.setBounds (lcArea.removeFromTop (14));
        lowCutSlider.setBounds (lcArea.reduced (2, 0));
        highCutLabel.setBounds (fltInner.removeFromTop (14));
        highCutSlider.setBounds (fltInner.reduced (2, 0));

        if (showAllFX && mode != 0)
        {
            auto strip = area.removeFromBottom (34).reduced (14, 3);
            modeStripBounds = strip.toFloat();
            auto sInner = strip.reduced (10, 2);

            if (mode == 1)
            {
                stutterRateLabel.setBounds (sInner.removeFromLeft (36));
                stutterRateBox.setBounds (sInner.removeFromLeft (74).reduced (0, 1));
                sInner.removeFromLeft (14);
                stutterRepeatsLabel.setBounds (sInner.removeFromLeft (50));
                stutterRepeatsSlider.setBounds (sInner.removeFromLeft (150));
                sInner.removeFromLeft (14);
                stutterFadeInLabel.setBounds (sInner.removeFromLeft (46));
                stutterFadeInSlider.setBounds (sInner);
            }
            else if (mode == 2)
            {
                sweepLengthLabel.setBounds (sInner.removeFromLeft (48));
                sweepLengthBox.setBounds (sInner.removeFromLeft (86).reduced (0, 1));
                sInner.removeFromLeft (18);
                sweepCurveLabel.setBounds (sInner.removeFromLeft (44));
                sweepCurveSlider.setBounds (sInner.removeFromLeft (180));
            }
            else if (mode == 3)
            {
                tapeCurveLabel.setBounds (sInner.removeFromLeft (68));
                tapeCurveSlider.setBounds (sInner.removeFromLeft (220));
            }
        }
    }
    else if (mode == 1)
    {
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "STUTTER CONTROLS";
        auto inner = panelArea.withTrimmedTop (26).reduced (42, 6);
        const auto colW = inner.getWidth() / 3;

        auto c1 = inner.removeFromLeft (colW).reduced (14, 0);
        stutterRateLabel.setBounds (c1.removeFromTop (16));
        stutterRateBox.setBounds (c1.removeFromTop (28).translated (0, 18));

        auto c2 = inner.removeFromLeft (colW).reduced (10, 0);
        stutterRepeatsLabel.setBounds (c2.removeFromTop (16));
        stutterRepeatsSlider.setBounds (c2);

        auto c3 = inner.reduced (10, 0);
        stutterFadeInLabel.setBounds (c3.removeFromTop (16));
        stutterFadeInSlider.setBounds (c3);
    }
    else if (mode == 2)
    {
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "PRE-VOCAL SWEEP  (BPM-LOCKED, AUTO -3 dB)";
        auto inner = panelArea.withTrimmedTop (26).reduced (16, 6);
        const auto colW = inner.getWidth() / 5;

        auto c1 = inner.removeFromLeft (colW).reduced (6, 0);
        sweepLengthLabel.setBounds (c1.removeFromTop (16));
        sweepLengthBox.setBounds (c1.removeFromTop (28).translated (0, 18));

        auto c2 = inner.removeFromLeft (colW).reduced (4, 0);
        sweepCurveLabel.setBounds (c2.removeFromTop (16));
        sweepCurveSlider.setBounds (c2);

        auto c3 = inner.removeFromLeft (colW).reduced (4, 0);
        reverbSizeLabel.setBounds (c3.removeFromTop (16));
        reverbSizeSlider.setBounds (c3);

        auto c4 = inner.removeFromLeft (colW).reduced (4, 0);
        lowCutLabel.setBounds (c4.removeFromTop (16));
        lowCutSlider.setBounds (c4);

        auto c5 = inner.reduced (4, 0);
        highCutLabel.setBounds (c5.removeFromTop (16));
        highCutSlider.setBounds (c5);
    }
    else if (mode == 3)
    {
        singleCardBounds = panelArea.toFloat();
        singleCardTitle = "TAPE STOP CONTROLS";
        auto inner = panelArea.withTrimmedTop (26).reduced (220, 6);
        tapeCurveLabel.setBounds (inner.removeFromTop (16));
        tapeCurveSlider.setBounds (inner);
    }

    // Row 4: Action bar (36 px)
    auto transport = area.removeFromBottom (36).reduced (14, 5);
    dragButton.setBounds (transport.removeFromRight (116));
    transport.removeFromRight (5);
    renderStatusLabel.setBounds (transport.removeFromRight (70));
    transport.removeFromRight (5);
    reverseToggle.setBounds (transport.removeFromRight (60));
    transport.removeFromRight (4);
    wetOnlyToggle.setBounds (transport.removeFromRight (64));
    transport.removeFromRight (4);
    mutePassThroughToggle.setBounds (transport.removeFromRight (44));
    transport.removeFromRight (5);
    previewButton.setBounds (transport.removeFromRight (58));
    transport.removeFromRight (4);
    rawPreviewButton.setBounds (transport.removeFromRight (46));
    transport.removeFromRight (6);
    selectionLabel.setBounds (transport);

    // Row 3: Waveform fills remaining centre area
    waveformDisplay.setBounds (area.reduced (14, 5));
}

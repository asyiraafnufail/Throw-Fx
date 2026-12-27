#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), dragButton (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    auto& apvts = audioProcessor.getAPVTS();

    // Row 1: Header
    presetBox.setTextWhenNothingSelected ("Preset...");
    presetBox.addItemList (ThrowFXAudioProcessor::getPresetNames(), 1);
    presetBox.onChange = [this] { handlePresetSelected(); };
    presetBox.setTooltip ("Load a Vocal Throw preset");
    addAndMakeVisible (presetBox);

    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7cc4fa));
    bpmLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    bpmLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bpmLabel);

    bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    bufferLabel.setFont (juce::FontOptions (11.0f, juce::Font::plain));
    bufferLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bufferLabel);

    recordButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffdc2626));
    recordButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    recordButton.onClick = [this] { handleRecordClicked(); };
    recordButton.setTooltip ("Record incoming vocal audio (up to 30s). Click again to STOP.");
    addAndMakeVisible (recordButton);

    // Row 2: Waveform display
    waveformDisplay.onMarkersChanged = [this] (double inNorm, double outNorm)
    {
        audioProcessor.setMarkerRange (inNorm, outNorm);
        updateSelectionInfoLabel();
    };
    waveformDisplay.setTooltip (juce::String::fromUTF8 ("Drag to select word \xE2\x80\xA2 Scroll to zoom \xE2\x80\xA2 Right/Shift-drag to pan"));
    addAndMakeVisible (waveformDisplay);

    // Row 3: Action bar (Selection + Zoom + Raw/FX + Mute/Wet + Status + Drag)
    selectionLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));
    selectionLabel.setFont (juce::FontOptions (10.5f, juce::Font::plain));
    selectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectionLabel);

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

    rawPreviewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff334155));
    rawPreviewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    rawPreviewButton.onClick = [this] { handleRawPreviewClicked(); };
    rawPreviewButton.setTooltip ("Audition selected raw slice without FX (Shift+Space)");
    addAndMakeVisible (rawPreviewButton);

    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff10b981));
    previewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    previewButton.onClick = [this] { handlePreviewClicked(); };
    previewButton.setTooltip ("Audition rendered Vocal Throw FX (Space)");
    addAndMakeVisible (previewButton);

    configurePillToggle (mutePassThroughToggle, juce::Colour (0xff94a3b8));
    mutePassThroughToggle.setToggleState (audioProcessor.isMutePassThrough(), juce::dontSendNotification);
    mutePassThroughToggle.onClick = [this]
    {
        audioProcessor.setMutePassThrough (mutePassThroughToggle.getToggleState());
    };
    mutePassThroughToggle.setTooltip ("Mute live DAW pass-through while previewing");

    configurePillToggle (wetOnlyToggle, juce::Colour (0xff34d399));
    wetOnlyToggle.setTooltip ("Output FX tail only (recommended when layering under lead vocal)");

    renderStatusLabel.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    renderStatusLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (renderStatusLabel);

    dragButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffd97706));
    dragButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    dragButton.setEnabled (false);
    dragButton.setTooltip ("Drag rendered 32-bit float WAV directly onto FL Studio Playlist");
    addAndMakeVisible (dragButton);

    // Row 4: 3 clean FX cards (ECHO, REVERB, FILTER)
    configurePillToggle (echoEnabledToggle, juce::Colour (0xff34d399));
    configurePillToggle (reverbEnabledToggle, juce::Colour (0xff34d399));
    configurePillToggle (filterEnabledToggle, juce::Colour (0xff34d399));

    delayTimeBox.addItemList (FXProcessor::getDivisionNames(), 1);
    addAndMakeVisible (delayTimeBox);
    configurePillToggle (pingPongToggle, juce::Colour (0xff60a5fa));

    configureRotarySlider (delayFeedbackSlider, juce::Colour (0xff3b82f6));
    delayFeedbackSlider.setDoubleClickReturnValue (true, 0.45);
    setPercentFormatter (delayFeedbackSlider);
    configureRotarySlider (delayMixSlider, juce::Colour (0xff3b82f6));
    delayMixSlider.setDoubleClickReturnValue (true, 0.65);
    setPercentFormatter (delayMixSlider);

    configureRotarySlider (reverbSizeSlider, juce::Colour (0xff38bdf8));
    reverbSizeSlider.setDoubleClickReturnValue (true, 0.55);
    setPercentFormatter (reverbSizeSlider);
    configureRotarySlider (reverbMixSlider, juce::Colour (0xff38bdf8));
    reverbMixSlider.setDoubleClickReturnValue (true, 0.35);
    setPercentFormatter (reverbMixSlider);

    configureRotarySlider (lowCutSlider, juce::Colour (0xff34d399));
    lowCutSlider.setDoubleClickReturnValue (true, 180.0);
    setFrequencyFormatter (lowCutSlider);
    configureRotarySlider (highCutSlider, juce::Colour (0xff34d399));
    highCutSlider.setDoubleClickReturnValue (true, 8000.0);
    setFrequencyFormatter (highCutSlider);
    configureRotarySlider (outputGainSlider, juce::Colour (0xfff59e0b));
    outputGainSlider.setDoubleClickReturnValue (true, 0.0);
    outputGainSlider.setTooltip ("Output trim (-12 to +6 dB). Double-click to reset to 0 dB.");
    setDecibelFormatter (outputGainSlider);

    configureCaptionLabel (delayTimeLabel, "Time");
    configureCaptionLabel (delayFeedbackLabel, "Feedback");
    configureCaptionLabel (delayMixLabel, "Mix");
    configureCaptionLabel (reverbSizeLabel, "Size");
    configureCaptionLabel (reverbMixLabel, "Mix");
    configureCaptionLabel (lowCutLabel, "Low-Cut");
    configureCaptionLabel (highCutLabel, "High-Cut");
    configureCaptionLabel (outputGainLabel, "Out");

    // APVTS attachments
    echoEnabledAtt   = std::make_unique<ButtonAttachment>   (apvts, "echoEnabled", echoEnabledToggle);
    delayTimeAtt     = std::make_unique<ComboBoxAttachment> (apvts, "delayTime", delayTimeBox);
    pingPongAtt      = std::make_unique<ButtonAttachment>   (apvts, "pingPong", pingPongToggle);
    delayFeedbackAtt = std::make_unique<SliderAttachment>   (apvts, "delayFeedback", delayFeedbackSlider);
    delayMixAtt      = std::make_unique<SliderAttachment>   (apvts, "delayMix", delayMixSlider);
    reverbEnabledAtt = std::make_unique<ButtonAttachment>   (apvts, "reverbEnabled", reverbEnabledToggle);
    reverbSizeAtt    = std::make_unique<SliderAttachment>   (apvts, "reverbSize", reverbSizeSlider);
    reverbMixAtt     = std::make_unique<SliderAttachment>   (apvts, "reverbMix", reverbMixSlider);
    filterEnabledAtt = std::make_unique<ButtonAttachment>   (apvts, "filterEnabled", filterEnabledToggle);
    lowCutAtt        = std::make_unique<SliderAttachment>   (apvts, "lowCut", lowCutSlider);
    highCutAtt       = std::make_unique<SliderAttachment>   (apvts, "highCut", highCutSlider);
    outputGainAtt    = std::make_unique<SliderAttachment>   (apvts, "outputGain", outputGainSlider);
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
    updateRenderStatusUI();
    updateModuleStates();

    // Compact, uncluttered size for 1280x800 @ 200% DPI Boot Camp displays
    setSize (740, 430);
    setResizable (true, true);
    setResizeLimits (660, 380, 1200, 740);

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

void ThrowFXAudioProcessorEditor::setDecibelFormatter (juce::Slider& slider)
{
    slider.textFromValueFunction = [] (double db)
    {
        const auto prefix = db > 0.05 ? "+" : "";
        return prefix + juce::String (db, 1) + " dB";
    };
    slider.valueFromTextFunction = [] (const juce::String& text)
    {
        return text.trim().removeCharacters ("dbDB+ ").getDoubleValue();
    };
    slider.updateText();
}

bool ThrowFXAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        if (key.getModifiers().isShiftDown())
            handleRawPreviewClicked();
        else
            handlePreviewClicked();
        return true;
    }

    return juce::AudioProcessorEditor::keyPressed (key);
}

void ThrowFXAudioProcessorEditor::handlePresetSelected()
{
    const auto idx = presetBox.getSelectedItemIndex();
    if (idx >= 0)
    {
        audioProcessor.applyPreset (idx);
        updateModuleStates();
    }
}

void ThrowFXAudioProcessorEditor::handleRecordClicked()
{
    if (audioProcessor.isRecording())
    {
        if (audioProcessor.stopRecording())
        {
            waveformDisplay.setAudioData (audioProcessor.getCapturedAudio(),
                                          audioProcessor.getCapturedSampleRate());
            waveformDisplay.setMarkers (audioProcessor.getInMarkerNorm(),
                                        audioProcessor.getOutMarkerNorm(),
                                        false);
        }
        wasRecording = false;
        updateSelectionInfoLabel();
        updateRenderStatusUI();
    }
    else
    {
        audioProcessor.startRecording();
        wasRecording = true;
        previewTickCounter = 0;
        juce::AudioBuffer<float> empty;
        waveformDisplay.setRecordingPreview (empty, audioProcessor.getCapturedSampleRate());
    }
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

void ThrowFXAudioProcessorEditor::updateModuleStates()
{
    const auto params = audioProcessor.getCurrentFXParameters();

    const bool echoOn = params.echoEnabled;
    delayTimeLabel.setEnabled (echoOn);
    delayTimeBox.setEnabled (echoOn);
    pingPongToggle.setEnabled (echoOn);
    delayFeedbackLabel.setEnabled (echoOn);
    delayFeedbackSlider.setEnabled (echoOn);
    delayMixLabel.setEnabled (echoOn);
    delayMixSlider.setEnabled (echoOn);

    const bool revOn = params.reverbEnabled;
    reverbSizeLabel.setEnabled (revOn);
    reverbSizeSlider.setEnabled (revOn);
    reverbMixLabel.setEnabled (revOn);
    reverbMixSlider.setEnabled (revOn);

    const bool fltOn = params.filterEnabled;
    lowCutLabel.setEnabled (fltOn);
    lowCutSlider.setEnabled (fltOn);
    highCutLabel.setEnabled (fltOn);
    highCutSlider.setEnabled (fltOn);
    outputGainLabel.setEnabled (true);
    outputGainSlider.setEnabled (true);
}

void ThrowFXAudioProcessorEditor::timerCallback()
{
    const auto peak = audioProcessor.consumeLiveInputPeak();
    smoothedPeak = std::max (peak, smoothedPeak * 0.78f);

    const bool recordingNow = audioProcessor.isRecording();
    if (recordingNow)
    {
        recordButton.setButtonText ("STOP");
        recordButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffef4444));
        bufferLabel.setText ("REC " + juce::String (audioProcessor.getRecordedSeconds(), 1) + "s",
                             juce::dontSendNotification);
        bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff87171));

        if ((++previewTickCounter % 2) == 0)
        {
            juce::AudioBuffer<float> liveTake;
            double liveRate = 44100.0;
            if (audioProcessor.copyLiveRecordingPreview (liveTake, liveRate))
                waveformDisplay.setRecordingPreview (liveTake, liveRate);
        }
    }
    else
    {
        recordButton.setButtonText ("REC");
        recordButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffdc2626));
        bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xff94a3b8));

        const auto takeSec = audioProcessor.hasCapturedAudio()
            ? waveformDisplay.getTotalSeconds()
            : 0.0;
        bufferLabel.setText (takeSec > 0.0 ? (juce::String (takeSec, 1) + "s") : "0.0s",
                             juce::dontSendNotification);

        // Handle auto-stop when 30s limit is reached
        if (wasRecording)
        {
            wasRecording = false;
            if (audioProcessor.hasCapturedAudio())
            {
                waveformDisplay.setAudioData (audioProcessor.getCapturedAudio(),
                                              audioProcessor.getCapturedSampleRate());
                waveformDisplay.setMarkers (audioProcessor.getInMarkerNorm(),
                                            audioProcessor.getOutMarkerNorm(),
                                            false);
            }
            updateSelectionInfoLabel();
        }
    }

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

    if (rawPlaying)
    {
        const auto p = audioProcessor.getPreviewProgressNorm();
        if (p >= 0.0f)
        {
            const auto inN = waveformDisplay.getInMarker();
            const auto outN = waveformDisplay.getOutMarker();
            waveformDisplay.setPlayheadNorm (inN + static_cast<double> (p) * (outN - inN));
        }
        else
        {
            waveformDisplay.setPlayheadNorm (-1.0);
        }
    }
    else
    {
        waveformDisplay.setPlayheadNorm (-1.0);
    }

    updateRenderStatusUI();
    updateModuleStates();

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
    const auto headerArea = bounds.withHeight (44.0f).reduced (14.0f, 8.0f);
    g.setColour (juce::Colour (0xfff1f5f9));
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("ThrowFX", headerArea.withWidth (96.0f), juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff232b3a));
    g.drawHorizontalLine (44, 14.0f, bounds.getWidth() - 14.0f);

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

        g.setColour (juce::Colour (0xffcbd5e1));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, rect.withHeight (26.0f).reduced (12.0f, 0.0f),
                    juce::Justification::centredLeft, false);
    };

    drawCard (echoCardBounds,   "ECHO (BPM SYNC)");
    drawCard (reverbCardBounds, "REVERB");
    drawCard (filterCardBounds, "FILTER & OUT");
}

void ThrowFXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Row 1: Header (44 px)
    auto header = area.removeFromTop (44).reduced (14, 9);
    header.removeFromLeft (96);
    presetBox.setBounds (header.removeFromLeft (180));

    recordButton.setBounds (header.removeFromRight (76));
    header.removeFromRight (8);
    bufferLabel.setBounds (header.removeFromRight (54));
    header.removeFromRight (4);
    const auto ledArea = header.removeFromRight (12);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (8.0f, 8.0f);
    header.removeFromRight (8);
    bpmLabel.setBounds (header.removeFromRight (66));

    // Row 4: 3 FX cards (142 px)
    auto fxArea = area.removeFromBottom (142).reduced (14, 6);
    const auto cardGap = 10;
    const auto totalW = fxArea.getWidth() - cardGap * 2;
    const auto echoW = static_cast<int> (totalW * 0.40f);
    const auto reverbW = static_cast<int> (totalW * 0.24f);

    auto echoCard = fxArea.removeFromLeft (echoW);
    fxArea.removeFromLeft (cardGap);
    auto reverbCard = fxArea.removeFromLeft (reverbW);
    fxArea.removeFromLeft (cardGap);
    auto filterCard = fxArea;

    echoCardBounds   = echoCard.toFloat();
    reverbCardBounds = reverbCard.toFloat();
    filterCardBounds = filterCard.toFloat();

    echoEnabledToggle.setBounds (echoCard.getRight() - 44, echoCard.getY() + 4, 38, 19);
    reverbEnabledToggle.setBounds (reverbCard.getRight() - 44, reverbCard.getY() + 4, 38, 19);
    filterEnabledToggle.setBounds (filterCard.getRight() - 44, filterCard.getY() + 4, 38, 19);

    auto echoInner = echoCard.withTrimmedTop (26).reduced (10, 4);
    auto echoLeft = echoInner.removeFromLeft (92);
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

    auto revInner = reverbCard.withTrimmedTop (26).reduced (6, 4);
    const auto revKnobW = revInner.getWidth() / 2;
    auto rSizeArea = revInner.removeFromLeft (revKnobW);
    reverbSizeLabel.setBounds (rSizeArea.removeFromTop (14));
    reverbSizeSlider.setBounds (rSizeArea.reduced (2, 0));
    reverbMixLabel.setBounds (revInner.removeFromTop (14));
    reverbMixSlider.setBounds (revInner.reduced (2, 0));

    auto fltInner = filterCard.withTrimmedTop (26).reduced (6, 4);
    const auto fltKnobW = fltInner.getWidth() / 3;
    auto lcArea = fltInner.removeFromLeft (fltKnobW);
    lowCutLabel.setBounds (lcArea.removeFromTop (14));
    lowCutSlider.setBounds (lcArea.reduced (1, 0));
    auto hcArea = fltInner.removeFromLeft (fltKnobW);
    highCutLabel.setBounds (hcArea.removeFromTop (14));
    highCutSlider.setBounds (hcArea.reduced (1, 0));
    outputGainLabel.setBounds (fltInner.removeFromTop (14));
    outputGainSlider.setBounds (fltInner.reduced (1, 0));

    // Row 3: Action bar (36 px)
    auto transport = area.removeFromBottom (36).reduced (14, 5);
    dragButton.setBounds (transport.removeFromRight (116));
    transport.removeFromRight (5);
    renderStatusLabel.setBounds (transport.removeFromRight (68));
    transport.removeFromRight (5);
    wetOnlyToggle.setBounds (transport.removeFromRight (62));
    transport.removeFromRight (4);
    mutePassThroughToggle.setBounds (transport.removeFromRight (44));
    transport.removeFromRight (5);
    previewButton.setBounds (transport.removeFromRight (58));
    transport.removeFromRight (4);
    rawPreviewButton.setBounds (transport.removeFromRight (42));
    transport.removeFromRight (6);
    zoomInButton.setBounds (transport.removeFromRight (24));
    transport.removeFromRight (2);
    zoomResetButton.setBounds (transport.removeFromRight (30));
    transport.removeFromRight (2);
    zoomOutButton.setBounds (transport.removeFromRight (24));
    transport.removeFromRight (6);
    selectionLabel.setBounds (transport);

    // Row 2: Spacious waveform fills the middle
    waveformDisplay.setBounds (area.reduced (14, 6));
}

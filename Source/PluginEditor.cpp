#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), dragButton (p)
{
    auto& apvts = audioProcessor.getAPVTS();

    // Header controls
    bpmLabel.setColour (juce::Label::textColourId, juce::Colour (0xff7cc4fa));
    bpmLabel.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    bpmLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (bpmLabel);

    modeBox.addItemList (FXProcessor::getModeNames(), 1);
    modeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff13171f));
    modeBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xfff0f4f8));
    modeBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3c587a));
    addAndMakeVisible (modeBox);

    reverseToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xfff6a95b));
    addAndMakeVisible (reverseToggle);

    bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xffb7c4d6));
    bufferLabel.setFont (juce::FontOptions (11.5f, juce::Font::plain));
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

    // Transport & Drag strip
    selectionLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9cb0c9));
    selectionLabel.setFont (juce::FontOptions (11.0f, juce::Font::plain));
    selectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectionLabel);

    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff26a67e));
    previewButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    previewButton.onClick = [this] { handlePreviewClicked(); };
    addAndMakeVisible (previewButton);

    mutePassThroughToggle.setButtonText ("Mute");
    mutePassThroughToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffcfd9e6));
    mutePassThroughToggle.setToggleState (audioProcessor.isMutePassThrough(), juce::dontSendNotification);
    mutePassThroughToggle.onClick = [this]
    {
        audioProcessor.setMutePassThrough (mutePassThroughToggle.getToggleState());
    };
    addAndMakeVisible (mutePassThroughToggle);

    wetOnlyToggle.setButtonText ("Wet Only");
    wetOnlyToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xff4ce0b3));
    addAndMakeVisible (wetOnlyToggle);

    renderStatusLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    renderStatusLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (renderStatusLabel);

    dragButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffd97b29));
    dragButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    dragButton.setEnabled (false);
    addAndMakeVisible (dragButton);

    // Stutter bar (shown dynamically when Mode == Stutter)
    configureCaptionLabel (stutterRateLabel, "Rate");
    stutterRateLabel.setJustificationType (juce::Justification::centredLeft);
    stutterRateBox.addItemList (FXProcessor::getDivisionNames(), 1);
    stutterRateBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff13171f));
    stutterRateBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8eef5));
    stutterRateBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff354052));
    addAndMakeVisible (stutterRateBox);

    configureCaptionLabel (stutterRepeatsLabel, "Repeats");
    stutterRepeatsLabel.setJustificationType (juce::Justification::centredLeft);
    stutterRepeatsSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    stutterRepeatsSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 32, 20);
    stutterRepeatsSlider.setColour (juce::Slider::trackColourId, juce::Colour (0xff4ea3ff));
    stutterRepeatsSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xfff0f5fb));
    stutterRepeatsSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffcfd9e6));
    stutterRepeatsSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (stutterRepeatsSlider);

    configureCaptionLabel (stutterFadeInLabel, "Fade In");
    stutterFadeInLabel.setJustificationType (juce::Justification::centredLeft);
    stutterFadeInSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    stutterFadeInSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
    stutterFadeInSlider.setColour (juce::Slider::trackColourId, juce::Colour (0xff4ce0b3));
    stutterFadeInSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xfff0f5fb));
    stutterFadeInSlider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffcfd9e6));
    stutterFadeInSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (stutterFadeInSlider);

    // Module ON/OFF toggles
    configureModuleToggle (echoEnabledToggle);
    configureModuleToggle (reverbEnabledToggle);
    configureModuleToggle (filterEnabledToggle);

    // Echo controls
    delayTimeBox.addItemList (FXProcessor::getDivisionNames(), 1);
    delayTimeBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff13171f));
    delayTimeBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffe8eef5));
    delayTimeBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff354052));
    addAndMakeVisible (delayTimeBox);

    pingPongToggle.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffcfd9e6));
    addAndMakeVisible (pingPongToggle);

    configureRotarySlider (delayFeedbackSlider);
    configureRotarySlider (delayMixSlider);
    configureRotarySlider (reverbSizeSlider);
    configureRotarySlider (reverbDampingSlider);
    configureRotarySlider (reverbMixSlider);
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
    modeAtt           = std::make_unique<ComboBoxAttachment> (apvts, "mode", modeBox);
    reverseAtt        = std::make_unique<ButtonAttachment>   (apvts, "reverse", reverseToggle);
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
}

void ThrowFXAudioProcessorEditor::configureRotarySlider (juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 58, 16);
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
    label.setFont (juce::FontOptions (11.0f, juce::Font::plain));
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void ThrowFXAudioProcessorEditor::configureModuleToggle (juce::ToggleButton& button)
{
    button.setColour (juce::ToggleButton::textColourId, juce::Colour (0xff4ce0b3));
    addAndMakeVisible (button);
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
        selectionLabel.setText ("In: -- | Out: -- | Sel: --",
                                juce::dontSendNotification);
        return;
    }

    const auto inSec = waveformDisplay.getInMarker() * totalSec;
    const auto outSec = waveformDisplay.getOutMarker() * totalSec;
    const auto durSec = std::max (0.0, outSec - inSec);

    selectionLabel.setText (
        juce::String (inSec, 2) + "s-" + juce::String (outSec, 2) + "s"
        + " (" + juce::String (durSec, 2) + "s)",
        juce::dontSendNotification);
}

void ThrowFXAudioProcessorEditor::updateRenderStatusUI()
{
    const auto status = audioProcessor.getRenderStatus();
    switch (status)
    {
        case OfflineRenderer::Status::Idle:
            renderStatusLabel.setText ("Idle", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8a99ad));
            dragButton.setEnabled (false);
            break;
        case OfflineRenderer::Status::Rendering:
            renderStatusLabel.setText ("Rendering...", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff6a95b));
            dragButton.setEnabled (false);
            break;
        case OfflineRenderer::Status::Ready:
            renderStatusLabel.setText ("Ready", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xff4ce0b3));
            dragButton.setEnabled (true);
            break;
        case OfflineRenderer::Status::Error:
            renderStatusLabel.setText ("Error", juce::dontSendNotification);
            renderStatusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe05a5a));
            dragButton.setEnabled (false);
            break;
    }
}

void ThrowFXAudioProcessorEditor::updateModeControlStates()
{
    const auto params = audioProcessor.getCurrentFXParameters();
    const bool isStutter = (params.modeIndex == 1);

    stutterRateLabel.setVisible (isStutter);
    stutterRateBox.setVisible (isStutter);
    stutterRepeatsLabel.setVisible (isStutter);
    stutterRepeatsSlider.setVisible (isStutter);
    stutterFadeInLabel.setVisible (isStutter);
    stutterFadeInSlider.setVisible (isStutter);

    if (isStutter != showingStutterBar)
    {
        showingStutterBar = isStutter;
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

    const bool revOn = params.reverbEnabled;
    reverbSizeLabel.setEnabled (revOn);
    reverbSizeSlider.setEnabled (revOn);
    reverbDampingLabel.setEnabled (revOn);
    reverbDampingSlider.setEnabled (revOn);
    reverbMixLabel.setEnabled (revOn);
    reverbMixSlider.setEnabled (revOn);

    const bool fltOn = params.filterEnabled;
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

    bpmLabel.setText ("BPM " + juce::String (audioProcessor.getHostBpm(), 0),
                      juce::dontSendNotification);

    const bool muteState = audioProcessor.isMutePassThrough();
    if (mutePassThroughToggle.getToggleState() != muteState)
        mutePassThroughToggle.setToggleState (muteState, juce::dontSendNotification);

    const bool playing = audioProcessor.isPreviewPlaying();
    const bool ready = (audioProcessor.getRenderStatus() == OfflineRenderer::Status::Ready);
    previewButton.setButtonText (playing ? "Stop" : "Play");
    previewButton.setColour (juce::TextButton::buttonColourId,
                             playing ? juce::Colour (0xffd9534f) : juce::Colour (0xff26a67e));
    previewButton.setEnabled (playing || ready);

    updateRenderStatusUI();
    updateModeControlStates();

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
    const auto headerArea = bounds.withHeight (46.0f).reduced (14.0f, 8.0f);
    g.setColour (juce::Colour (0xfff0f4f8));
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("ThrowFX", headerArea.withWidth (96.0f), juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff262e3c));
    g.drawHorizontalLine (46, 14.0f, bounds.getWidth() - 14.0f);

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

    // Stutter bar background (only when visible)
    if (showingStutterBar && ! stutterBarBounds.isEmpty())
    {
        g.setColour (juce::Colour (0xff161b24));
        g.fillRoundedRectangle (stutterBarBounds, 7.0f);
        g.setColour (juce::Colour (0xff2b3342));
        g.drawRoundedRectangle (stutterBarBounds.reduced (0.5f), 7.0f, 1.0f);
    }

    auto drawCard = [&g] (juce::Rectangle<float> rect, const juce::String& title)
    {
        if (rect.isEmpty())
            return;

        g.setColour (juce::Colour (0xff181d26));
        g.fillRoundedRectangle (rect, 8.0f);
        g.setColour (juce::Colour (0xff2b3342));
        g.drawRoundedRectangle (rect.reduced (0.5f), 8.0f, 1.1f);

        g.setColour (juce::Colour (0xff82b8ff));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, rect.withHeight (24.0f).reduced (10.0f, 0.0f),
                    juce::Justification::centredLeft, false);
    };

    drawCard (echoCardBounds,   "ECHO");
    drawCard (reverbCardBounds, "REVERB");
    drawCard (filterCardBounds, "FILTER");
}

void ThrowFXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header (46 px)
    auto header = area.removeFromTop (46).reduced (14, 9);
    header.removeFromLeft (98);
    bpmLabel.setBounds (header.removeFromLeft (62));
    modeBox.setBounds (header.removeFromLeft (114).reduced (0, 2));
    header.removeFromLeft (8);
    reverseToggle.setBounds (header.removeFromLeft (78));

    captureButton.setBounds (header.removeFromRight (86).reduced (0, 1));
    header.removeFromRight (8);
    bufferLabel.setBounds (header.removeFromRight (64));
    header.removeFromRight (4);
    const auto ledArea = header.removeFromRight (12);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (9.0f, 9.0f);

    // Bottom FX panel (3 compact cards: 146 px)
    auto fxArea = area.removeFromBottom (146).reduced (14, 6);
    const auto cardGap = 10;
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

    echoEnabledToggle.setBounds (echoCard.getRight() - 48, echoCard.getY() + 2, 44, 20);
    reverbEnabledToggle.setBounds (reverbCard.getRight() - 48, reverbCard.getY() + 2, 44, 20);
    filterEnabledToggle.setBounds (filterCard.getRight() - 48, filterCard.getY() + 2, 44, 20);

    // Echo card layout
    auto echoInner = echoCard.withTrimmedTop (24).reduced (8, 4);
    auto echoLeft = echoInner.removeFromLeft (92);
    delayTimeLabel.setBounds (echoLeft.removeFromTop (14));
    delayTimeBox.setBounds (echoLeft.removeFromTop (24).reduced (0, 0));
    echoLeft.removeFromTop (8);
    pingPongToggle.setBounds (echoLeft.removeFromTop (22));

    const auto echoKnobW = echoInner.getWidth() / 2;
    auto fbArea = echoInner.removeFromLeft (echoKnobW);
    delayFeedbackLabel.setBounds (fbArea.removeFromTop (14));
    delayFeedbackSlider.setBounds (fbArea.reduced (2, 0));

    delayMixLabel.setBounds (echoInner.removeFromTop (14));
    delayMixSlider.setBounds (echoInner.reduced (2, 0));

    // Reverb card layout
    auto revInner = reverbCard.withTrimmedTop (24).reduced (6, 4);
    const auto revKnobW = revInner.getWidth() / 3;
    auto rSizeArea = revInner.removeFromLeft (revKnobW);
    reverbSizeLabel.setBounds (rSizeArea.removeFromTop (14));
    reverbSizeSlider.setBounds (rSizeArea.reduced (1, 0));

    auto rDampArea = revInner.removeFromLeft (revKnobW);
    reverbDampingLabel.setBounds (rDampArea.removeFromTop (14));
    reverbDampingSlider.setBounds (rDampArea.reduced (1, 0));

    reverbMixLabel.setBounds (revInner.removeFromTop (14));
    reverbMixSlider.setBounds (revInner.reduced (1, 0));

    // Filter card layout
    auto fltInner = filterCard.withTrimmedTop (24).reduced (6, 4);
    const auto fltKnobW = fltInner.getWidth() / 2;
    auto lcArea = fltInner.removeFromLeft (fltKnobW);
    lowCutLabel.setBounds (lcArea.removeFromTop (14));
    lowCutSlider.setBounds (lcArea.reduced (2, 0));

    highCutLabel.setBounds (fltInner.removeFromTop (14));
    highCutSlider.setBounds (fltInner.reduced (2, 0));

    // Dynamic Stutter bar (only allocates space when Mode == Stutter)
    if (showingStutterBar)
    {
        auto stutterBar = area.removeFromBottom (34).reduced (14, 3);
        stutterBarBounds = stutterBar.toFloat();
        auto sInner = stutterBar.reduced (10, 2);
        stutterRateLabel.setBounds (sInner.removeFromLeft (36));
        stutterRateBox.setBounds (sInner.removeFromLeft (76).reduced (0, 1));
        sInner.removeFromLeft (14);
        stutterRepeatsLabel.setBounds (sInner.removeFromLeft (52));
        stutterRepeatsSlider.setBounds (sInner.removeFromLeft (170));
        sInner.removeFromLeft (14);
        stutterFadeInLabel.setBounds (sInner.removeFromLeft (48));
        stutterFadeInSlider.setBounds (sInner);
    }
    else
    {
        stutterBarBounds = {};
    }

    // Transport & Drag-to-Timeline strip (36 px)
    auto transport = area.removeFromBottom (36).reduced (14, 5);
    dragButton.setBounds (transport.removeFromRight (126));
    transport.removeFromRight (6);
    renderStatusLabel.setBounds (transport.removeFromRight (74));
    transport.removeFromRight (6);
    wetOnlyToggle.setBounds (transport.removeFromRight (78));
    transport.removeFromRight (4);
    mutePassThroughToggle.setBounds (transport.removeFromRight (56));
    transport.removeFromRight (6);
    previewButton.setBounds (transport.removeFromRight (64));
    transport.removeFromRight (8);
    selectionLabel.setBounds (transport);

    // Waveform display takes remaining centre area
    waveformDisplay.setBounds (area.reduced (14, 6));
}

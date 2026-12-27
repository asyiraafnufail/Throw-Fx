#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    captureButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b7fff));
    captureButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1d66d6));
    captureButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    captureButton.onClick = [this] { handleCaptureClicked(); };
    addAndMakeVisible (captureButton);

    bufferLabel.setColour (juce::Label::textColourId, juce::Colour (0xffb7c4d6));
    bufferLabel.setFont (juce::FontOptions (13.0f, juce::Font::plain));
    bufferLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (bufferLabel);

    selectionLabel.setColour (juce::Label::textColourId, juce::Colour (0xff9cb0c9));
    selectionLabel.setFont (juce::FontOptions (13.0f, juce::Font::plain));
    selectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (selectionLabel);

    waveformDisplay.onMarkersChanged = [this] (double inNorm, double outNorm)
    {
        audioProcessor.setMarkerRange (inNorm, outNorm);
        updateSelectionInfoLabel();
    };
    addAndMakeVisible (waveformDisplay);

    if (audioProcessor.hasCapturedAudio())
    {
        waveformDisplay.setAudioData (audioProcessor.getCapturedAudio(),
                                      audioProcessor.getCapturedSampleRate());
    }
    waveformDisplay.setMarkers (audioProcessor.getInMarkerNorm(),
                                audioProcessor.getOutMarkerNorm(),
                                false);
    updateSelectionInfoLabel();

    setSize (820, 460);
    setResizable (true, true);
    setResizeLimits (640, 360, 1400, 900);

    startTimerHz (20);
}

ThrowFXAudioProcessorEditor::~ThrowFXAudioProcessorEditor()
{
    stopTimer();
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

void ThrowFXAudioProcessorEditor::updateSelectionInfoLabel()
{
    const auto totalSec = waveformDisplay.getTotalSeconds();
    if (totalSec <= 0.0)
    {
        selectionLabel.setText ("In: -- | Out: -- | Selection: -- | Micro-Fade: 10 ms",
                                juce::dontSendNotification);
        return;
    }

    const auto inSec = waveformDisplay.getInMarker() * totalSec;
    const auto outSec = waveformDisplay.getOutMarker() * totalSec;
    const auto durSec = std::max (0.0, outSec - inSec);

    selectionLabel.setText (
        "In: " + juce::String (inSec, 2) + "s"
        + "  |  Out: " + juce::String (outSec, 2) + "s"
        + "  |  Selection: " + juce::String (durSec, 2) + "s"
        + "  |  Micro-Fade: 10 ms",
        juce::dontSendNotification);
}

void ThrowFXAudioProcessorEditor::timerCallback()
{
    const auto peak = audioProcessor.consumeLiveInputPeak();
    smoothedPeak = std::max (peak, smoothedPeak * 0.78f);

    const auto bufferedSec = audioProcessor.getBufferedSeconds();
    bufferLabel.setText ("Buffer: " + juce::String (bufferedSec, 1) + "s / 15.0s",
                         juce::dontSendNotification);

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
    const auto headerArea = bounds.withHeight (56.0f).reduced (20.0f, 10.0f);
    g.setColour (juce::Colour (0xfff0f4f8));
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("ThrowFX", headerArea.withWidth (160.0f), juce::Justification::centredLeft, false);

    // Subtle header divider
    g.setColour (juce::Colour (0xff262e3c));
    g.drawHorizontalLine (56, 20.0f, bounds.getWidth() - 20.0f);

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
}

void ThrowFXAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (56).reduced (20, 10);
    captureButton.setBounds (header.removeFromRight (116).reduced (0, 2));
    header.removeFromRight (14);
    bufferLabel.setBounds (header.removeFromRight (160));
    header.removeFromRight (8);

    const auto ledArea = header.removeFromRight (14);
    ledBounds = ledArea.toFloat().withSizeKeepingCentre (10.0f, 10.0f);

    auto footer = area.removeFromBottom (40).reduced (20, 8);
    selectionLabel.setBounds (footer);

    waveformDisplay.setBounds (area.reduced (20, 12));
}

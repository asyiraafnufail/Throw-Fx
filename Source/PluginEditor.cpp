#include "PluginEditor.h"

ThrowFXAudioProcessorEditor::ThrowFXAudioProcessorEditor (ThrowFXAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    juce::ignoreUnused (audioProcessor);
    setSize (720, 420);
    setResizable (true, true);
    setResizeLimits (560, 340, 1280, 800);
}

ThrowFXAudioProcessorEditor::~ThrowFXAudioProcessorEditor() = default;

void ThrowFXAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg (juce::Colour (0xff15181e), 0.0f, 0.0f,
                             juce::Colour (0xff0e1014), 0.0f, bounds.getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    const auto card = bounds.reduced (24.0f);
    g.setColour (juce::Colour (0xff1d222b));
    g.fillRoundedRectangle (card, 12.0f);

    g.setColour (juce::Colour (0xff2e3645));
    g.drawRoundedRectangle (card, 12.0f, 1.5f);

    const auto content = card.reduced (28.0f);
    const auto titleArea = content.withHeight (content.getHeight() * 0.55f);
    const auto statusArea = content.withTrimmedTop (content.getHeight() * 0.55f);

    g.setColour (juce::Colour (0xfff0f4f8));
    g.setFont (juce::FontOptions (42.0f, juce::Font::bold));
    g.drawText ("ThrowFX", titleArea, juce::Justification::centredBottom, false);

    g.setColour (juce::Colour (0xff7cc4fa));
    g.setFont (juce::FontOptions (16.0f, juce::Font::plain));
    g.drawText (juce::String::fromUTF8 ("Milestone 1 \xe2\x80\x94 Pass-Through Ready"),
                statusArea.withTrimmedTop (10.0f), juce::Justification::centredTop, false);
}

void ThrowFXAudioProcessorEditor::resized()
{
}

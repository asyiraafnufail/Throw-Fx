#include "PluginProcessor.h"
#include "PluginEditor.h"

ThrowFXAudioProcessor::ThrowFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

ThrowFXAudioProcessor::~ThrowFXAudioProcessor() = default;

const juce::String ThrowFXAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool ThrowFXAudioProcessor::acceptsMidi() const
{
    return false;
}

bool ThrowFXAudioProcessor::producesMidi() const
{
    return false;
}

bool ThrowFXAudioProcessor::isMidiEffect() const
{
    return false;
}

double ThrowFXAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int ThrowFXAudioProcessor::getNumPrograms()
{
    return 1;
}

int ThrowFXAudioProcessor::getCurrentProgram()
{
    return 0;
}

void ThrowFXAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String ThrowFXAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void ThrowFXAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void ThrowFXAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
}

void ThrowFXAudioProcessor::releaseResources()
{
}

bool ThrowFXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
    {
        return false;
    }

    return mainIn == mainOut;
}

void ThrowFXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

bool ThrowFXAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* ThrowFXAudioProcessor::createEditor()
{
    return new ThrowFXAudioProcessorEditor (*this);
}

void ThrowFXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ignoreUnused (destData);
}

void ThrowFXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThrowFXAudioProcessor();
}

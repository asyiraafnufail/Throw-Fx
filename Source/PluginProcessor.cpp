#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

ThrowFXAudioProcessor::ThrowFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    startTimerHz (30);
}

ThrowFXAudioProcessor::~ThrowFXAudioProcessor()
{
    stopTimer();
}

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
    juce::ignoreUnused (samplesPerBlock);
    ringBuffer.prepare (sampleRate, 15.0, 4.0);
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
    const auto numSamples = buffer.getNumSamples();

    for (auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (totalNumInputChannels > 0 && numSamples > 0)
    {
        float blockPeak = 0.0f;
        for (int ch = 0; ch < std::min (2, totalNumInputChannels); ++ch)
            blockPeak = std::max (blockPeak, buffer.getMagnitude (ch, 0, numSamples));

        auto prevPeak = liveInputPeak.load (std::memory_order_relaxed);
        if (blockPeak > prevPeak)
            liveInputPeak.store (blockPeak, std::memory_order_relaxed);

        ringBuffer.push (buffer);
    }
}

void ThrowFXAudioProcessor::timerCallback()
{
    ringBuffer.drain();
}

bool ThrowFXAudioProcessor::captureLastBuffer()
{
    const bool ok = ringBuffer.captureSnapshot (capturedAudio, capturedSampleRate);
    if (ok)
    {
        inMarkerNorm = std::clamp (inMarkerNorm, 0.0, 0.99);
        outMarkerNorm = std::clamp (outMarkerNorm, inMarkerNorm + 0.005, 1.0);
    }
    return ok;
}

void ThrowFXAudioProcessor::setMarkerRange (double inNorm, double outNorm)
{
    inMarkerNorm = std::clamp (inNorm, 0.0, 0.995);
    outMarkerNorm = std::clamp (outNorm, inMarkerNorm + 0.005, 1.0);
}

juce::AudioBuffer<float> ThrowFXAudioProcessor::getSelectedAudioWithMicroFade (double fadeMs) const
{
    return RingBufferCapture::extractSelectionWithMicroFade (capturedAudio,
                                                             capturedSampleRate,
                                                             inMarkerNorm,
                                                             outMarkerNorm,
                                                             fadeMs);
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

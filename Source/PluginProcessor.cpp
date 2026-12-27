#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

namespace
{
    constexpr double kPreviewTailSeconds = 4.0;
    constexpr double kMaxPreviewSeconds = 19.0; // 15s capture + 4s tail padding
}

juce::AudioProcessorValueTreeState::ParameterLayout ThrowFXAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayTime", 1 }, "Delay Time",
        FXProcessor::getDivisionNames(), 3)); // default 1/4

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayFeedback", 1 }, "Feedback",
        juce::NormalisableRange<float> (0.0f, 0.90f, 0.01f), 0.45f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayMix", 1 }, "Delay Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.65f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "pingPong", 1 }, "Ping-Pong", true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbSize", 1 }, "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbDamping", 1 }, "Reverb Damping",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbMix", 1 }, "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowCut", 1 }, "Low-Cut",
        juce::NormalisableRange<float> (20.0f, 2000.0f, 1.0f, 0.35f), 180.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "highCut", 1 }, "High-Cut",
        juce::NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.35f), 8000.0f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "wetOnly", 1 }, "Wet Only", true));

    return { params.begin(), params.end() };
}

ThrowFXAudioProcessor::ThrowFXAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    paramDelayTime     = apvts.getRawParameterValue ("delayTime");
    paramDelayFeedback = apvts.getRawParameterValue ("delayFeedback");
    paramDelayMix      = apvts.getRawParameterValue ("delayMix");
    paramPingPong      = apvts.getRawParameterValue ("pingPong");
    paramReverbSize    = apvts.getRawParameterValue ("reverbSize");
    paramReverbDamping = apvts.getRawParameterValue ("reverbDamping");
    paramReverbMix     = apvts.getRawParameterValue ("reverbMix");
    paramLowCut        = apvts.getRawParameterValue ("lowCut");
    paramHighCut       = apvts.getRawParameterValue ("highCut");
    paramWetOnly       = apvts.getRawParameterValue ("wetOnly");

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
    return kPreviewTailSeconds;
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
    previewPrepared.store (false, std::memory_order_release);
    previewPlaying.store (false, std::memory_order_release);

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const auto safeBlock = std::max (512, samplesPerBlock);

    ringBuffer.prepare (safeRate, 15.0, 4.0);
    previewFX.prepare (safeRate, safeBlock);

    const auto maxPreviewSamples = std::max (1, static_cast<int> (std::ceil (safeRate * kMaxPreviewSeconds)));
    previewBuffers[0].setSize (2, maxPreviewSamples, false, true, false);
    previewBuffers[1].setSize (2, maxPreviewSamples, false, true, false);
    previewLengthSamples[0].store (0, std::memory_order_release);
    previewLengthSamples[1].store (0, std::memory_order_release);

    previewScratchBuffer.setSize (2, safeBlock, false, true, false);
    previewPlayhead = 0;

    previewPrepared.store (true, std::memory_order_release);
}

void ThrowFXAudioProcessor::releaseResources()
{
    previewPlaying.store (false, std::memory_order_release);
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

FXParameters ThrowFXAudioProcessor::getCurrentFXParameters() const noexcept
{
    FXParameters p;
    p.delayDivisionIndex = paramDelayTime != nullptr ? static_cast<int> (std::llround (paramDelayTime->load (std::memory_order_relaxed))) : 3;
    p.delayFeedback      = paramDelayFeedback != nullptr ? paramDelayFeedback->load (std::memory_order_relaxed) : 0.45f;
    p.delayMix           = paramDelayMix != nullptr ? paramDelayMix->load (std::memory_order_relaxed) : 0.65f;
    p.pingPong           = paramPingPong != nullptr ? (paramPingPong->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.reverbSize         = paramReverbSize != nullptr ? paramReverbSize->load (std::memory_order_relaxed) : 0.55f;
    p.reverbDamping      = paramReverbDamping != nullptr ? paramReverbDamping->load (std::memory_order_relaxed) : 0.45f;
    p.reverbMix          = paramReverbMix != nullptr ? paramReverbMix->load (std::memory_order_relaxed) : 0.35f;
    p.lowCutHz           = paramLowCut != nullptr ? paramLowCut->load (std::memory_order_relaxed) : 180.0f;
    p.highCutHz          = paramHighCut != nullptr ? paramHighCut->load (std::memory_order_relaxed) : 8000.0f;
    p.wetOnly            = paramWetOnly != nullptr ? (paramWetOnly->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.hostBpm            = hostBpm.load (std::memory_order_relaxed);
    return p;
}

void ThrowFXAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();
    const auto numSamples = buffer.getNumSamples();

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
            {
                if (*bpm >= 20.0 && *bpm <= 300.0)
                    hostBpm.store (*bpm, std::memory_order_release);
            }
        }
    }

    for (auto ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (totalNumInputChannels > 0 && numSamples > 0)
    {
        float blockPeak = 0.0f;
        for (int ch = 0; ch < std::min (2, totalNumInputChannels); ++ch)
            blockPeak = std::max (blockPeak, buffer.getMagnitude (ch, 0, numSamples));

        const auto prevPeak = liveInputPeak.load (std::memory_order_relaxed);
        if (blockPeak > prevPeak)
            liveInputPeak.store (blockPeak, std::memory_order_relaxed);

        ringBuffer.push (buffer);
    }

    if (previewPlaying.load (std::memory_order_acquire)
        && previewPrepared.load (std::memory_order_acquire)
        && numSamples > 0)
    {
        if (mutePassThrough.load (std::memory_order_relaxed))
            buffer.clear();

        if (previewResetRequested.exchange (false, std::memory_order_acq_rel))
        {
            previewPlayhead = 0;
            previewFX.reset();
        }

        const auto slot = activePreviewSlot.load (std::memory_order_acquire);
        const auto totalLen = previewLengthSamples[static_cast<size_t> (slot)].load (std::memory_order_acquire);
        const auto& srcBuf = previewBuffers[static_cast<size_t> (slot)];

        if (totalLen > 0 && previewPlayhead < totalLen)
        {
            const auto maxChunk = previewScratchBuffer.getNumSamples();
            const auto fxParams = getCurrentFXParameters();
            int offset = 0;

            while (offset < numSamples && previewPlayhead < totalLen)
            {
                const auto chunk = std::min ({ maxChunk, numSamples - offset, totalLen - previewPlayhead });
                juce::AudioBuffer<float> chunkView (previewScratchBuffer.getArrayOfWritePointers(), 2, chunk);

                chunkView.copyFrom (0, 0, srcBuf, 0, previewPlayhead, chunk);
                chunkView.copyFrom (1, 0, srcBuf, 1, previewPlayhead, chunk);

                previewFX.process (chunkView, fxParams);

                if (totalNumOutputChannels >= 2)
                {
                    buffer.addFrom (0, offset, chunkView, 0, 0, chunk);
                    buffer.addFrom (1, offset, chunkView, 1, 0, chunk);
                }
                else if (totalNumOutputChannels == 1)
                {
                    buffer.addFrom (0, offset, chunkView, 0, 0, chunk, 0.5f);
                    buffer.addFrom (0, offset, chunkView, 1, 0, chunk, 0.5f);
                }

                previewPlayhead += chunk;
                offset += chunk;
            }

            if (previewPlayhead >= totalLen)
                previewPlaying.store (false, std::memory_order_release);
        }
        else
        {
            previewPlaying.store (false, std::memory_order_release);
        }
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

void ThrowFXAudioProcessor::startPreview()
{
    if (! hasCapturedAudio() || ! previewPrepared.load (std::memory_order_acquire))
        return;

    auto selected = getSelectedAudioWithMicroFade (10.0);
    if (selected.getNumSamples() <= 0)
        return;

    const auto nextSlot = 1 - activePreviewSlot.load (std::memory_order_acquire);
    auto& dst = previewBuffers[static_cast<size_t> (nextSlot)];
    const auto capacity = dst.getNumSamples();
    if (capacity <= 0)
        return;

    dst.clear();

    const auto sr = getSampleRate() > 0.0 ? getSampleRate() : capturedSampleRate;
    const auto tailSamples = static_cast<int> (std::llround (sr * kPreviewTailSeconds));
    const auto copyLen = std::min (selected.getNumSamples(), capacity);

    dst.copyFrom (0, 0, selected, 0, 0, copyLen);
    dst.copyFrom (1, 0, selected, 1, 0, copyLen);

    const auto totalLen = std::min (capacity, copyLen + tailSamples);
    previewLengthSamples[static_cast<size_t> (nextSlot)].store (totalLen, std::memory_order_release);
    previewResetRequested.store (true, std::memory_order_release);
    activePreviewSlot.store (nextSlot, std::memory_order_release);
    previewPlaying.store (true, std::memory_order_release);
}

void ThrowFXAudioProcessor::stopPreview() noexcept
{
    previewPlaying.store (false, std::memory_order_release);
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

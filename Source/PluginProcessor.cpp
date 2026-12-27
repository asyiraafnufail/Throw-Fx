#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

namespace
{
    constexpr double kMaxPreviewSeconds = 24.0;
}

juce::AudioProcessorValueTreeState::ParameterLayout ThrowFXAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "echoEnabled", 1 }, "Echo On", true));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "delayTime", 1 }, "Delay Time",
        FXProcessor::getDivisionNames(), 6)); // default 1/4

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayFeedback", 1 }, "Feedback",
        juce::NormalisableRange<float> (0.0f, 0.90f, 0.01f), 0.45f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "delayMix", 1 }, "Delay Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.65f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "pingPong", 1 }, "Ping-Pong", true));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverbEnabled", 1 }, "Reverb On", true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbSize", 1 }, "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "reverbMix", 1 }, "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "filterEnabled", 1 }, "Filter On", true));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowCut", 1 }, "Low-Cut",
        juce::NormalisableRange<float> (20.0f, 2000.0f, 1.0f, 0.35f), 180.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "highCut", 1 }, "High-Cut",
        juce::NormalisableRange<float> (1000.0f, 20000.0f, 1.0f, 0.35f), 8000.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "outputGain", 1 }, "Output",
        juce::NormalisableRange<float> (-12.0f, 6.0f, 0.1f), 0.0f));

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
    paramEchoEnabled   = apvts.getRawParameterValue ("echoEnabled");
    paramDelayTime     = apvts.getRawParameterValue ("delayTime");
    paramDelayFeedback = apvts.getRawParameterValue ("delayFeedback");
    paramDelayMix      = apvts.getRawParameterValue ("delayMix");
    paramPingPong      = apvts.getRawParameterValue ("pingPong");
    paramReverbEnabled = apvts.getRawParameterValue ("reverbEnabled");
    paramReverbSize    = apvts.getRawParameterValue ("reverbSize");
    paramReverbMix     = apvts.getRawParameterValue ("reverbMix");
    paramFilterEnabled = apvts.getRawParameterValue ("filterEnabled");
    paramLowCut        = apvts.getRawParameterValue ("lowCut");
    paramHighCut       = apvts.getRawParameterValue ("highCut");
    paramOutputGain    = apvts.getRawParameterValue ("outputGain");
    paramWetOnly       = apvts.getRawParameterValue ("wetOnly");

    startTimerHz (30);
}

ThrowFXAudioProcessor::~ThrowFXAudioProcessor()
{
    stopTimer();
}

const juce::String ThrowFXAudioProcessor::getName() const { return JucePlugin_Name; }
bool ThrowFXAudioProcessor::acceptsMidi() const { return false; }
bool ThrowFXAudioProcessor::producesMidi() const { return false; }
bool ThrowFXAudioProcessor::isMidiEffect() const { return false; }
double ThrowFXAudioProcessor::getTailLengthSeconds() const { return 8.0; }
int ThrowFXAudioProcessor::getNumPrograms() { return 1; }
int ThrowFXAudioProcessor::getCurrentProgram() { return 0; }
void ThrowFXAudioProcessor::setCurrentProgram (int index) { juce::ignoreUnused (index); }
const juce::String ThrowFXAudioProcessor::getProgramName (int index) { juce::ignoreUnused (index); return {}; }
void ThrowFXAudioProcessor::changeProgramName (int index, const juce::String& newName) { juce::ignoreUnused (index, newName); }

void ThrowFXAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);
    previewPrepared.store (false, std::memory_order_release);
    previewPlaying.store (false, std::memory_order_release);

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    ringBuffer.prepare (safeRate, 30.0, 4.0);

    const auto maxPreviewSamples = std::max (1, static_cast<int> (std::ceil (safeRate * kMaxPreviewSeconds)));
    previewBuffers[0].setSize (2, maxPreviewSamples, false, true, false);
    previewBuffers[1].setSize (2, maxPreviewSamples, false, true, false);
    previewLengthSamples[0].store (0, std::memory_order_release);
    previewLengthSamples[1].store (0, std::memory_order_release);
    previewProgressNorm.store (-1.0f, std::memory_order_release);
    previewPlayhead = 0;

    previewPrepared.store (true, std::memory_order_release);
}

void ThrowFXAudioProcessor::releaseResources()
{
    previewPlaying.store (false, std::memory_order_release);
    previewProgressNorm.store (-1.0f, std::memory_order_release);
}

bool ThrowFXAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn  = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainIn == mainOut;
}

FXParameters ThrowFXAudioProcessor::getCurrentFXParameters() const noexcept
{
    FXParameters p;
    p.echoEnabled        = paramEchoEnabled != nullptr ? (paramEchoEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.delayDivisionIndex = paramDelayTime != nullptr ? static_cast<int> (std::llround (paramDelayTime->load (std::memory_order_relaxed))) : 6;
    p.delayFeedback      = paramDelayFeedback != nullptr ? paramDelayFeedback->load (std::memory_order_relaxed) : 0.45f;
    p.delayMix           = paramDelayMix != nullptr ? paramDelayMix->load (std::memory_order_relaxed) : 0.65f;
    p.pingPong           = paramPingPong != nullptr ? (paramPingPong->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.reverbEnabled      = paramReverbEnabled != nullptr ? (paramReverbEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.reverbSize         = paramReverbSize != nullptr ? paramReverbSize->load (std::memory_order_relaxed) : 0.55f;
    p.reverbMix          = paramReverbMix != nullptr ? paramReverbMix->load (std::memory_order_relaxed) : 0.35f;
    p.filterEnabled      = paramFilterEnabled != nullptr ? (paramFilterEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.lowCutHz           = paramLowCut != nullptr ? paramLowCut->load (std::memory_order_relaxed) : 180.0f;
    p.highCutHz          = paramHighCut != nullptr ? paramHighCut->load (std::memory_order_relaxed) : 8000.0f;
    p.outputGainDb       = paramOutputGain != nullptr ? paramOutputGain->load (std::memory_order_relaxed) : 0.0f;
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
            previewPlayhead = 0;

        const auto slot = activePreviewSlot.load (std::memory_order_acquire);
        const auto totalLen = previewLengthSamples[static_cast<size_t> (slot)].load (std::memory_order_acquire);
        const auto& srcBuf = previewBuffers[static_cast<size_t> (slot)];

        if (totalLen > 0 && previewPlayhead < totalLen)
        {
            const auto toCopy = std::min (numSamples, totalLen - previewPlayhead);

            if (totalNumOutputChannels >= 2)
            {
                buffer.addFrom (0, 0, srcBuf, 0, previewPlayhead, toCopy);
                buffer.addFrom (1, 0, srcBuf, 1, previewPlayhead, toCopy);
            }
            else if (totalNumOutputChannels == 1)
            {
                buffer.addFrom (0, 0, srcBuf, 0, previewPlayhead, toCopy, 0.5f);
                buffer.addFrom (0, 0, srcBuf, 1, previewPlayhead, toCopy, 0.5f);
            }

            previewPlayhead += toCopy;
            if (previewPlayhead >= totalLen)
            {
                previewPlaying.store (false, std::memory_order_release);
                previewProgressNorm.store (-1.0f, std::memory_order_release);
            }
            else
            {
                previewProgressNorm.store (std::clamp (static_cast<float> (previewPlayhead) / static_cast<float> (totalLen), 0.0f, 1.0f),
                                           std::memory_order_release);
            }
        }
        else
        {
            previewPlaying.store (false, std::memory_order_release);
            previewProgressNorm.store (-1.0f, std::memory_order_release);
        }
    }
}

void ThrowFXAudioProcessor::timerCallback()
{
    const bool autoStopped = ringBuffer.drain();
    if (autoStopped)
        stopRecording();

    if (! ringBuffer.isRecording())
        triggerOfflineRenderIfChanged();
}

void ThrowFXAudioProcessor::triggerOfflineRenderIfChanged()
{
    if (! hasCapturedAudio())
        return;

    const auto currentParams = getCurrentFXParameters();
    const bool changed = (! hasRenderedOnce)
        || (captureRevision != lastRenderCaptureRev)
        || (std::abs (inMarkerNorm - lastRenderInNorm) > 1e-5)
        || (std::abs (outMarkerNorm - lastRenderOutNorm) > 1e-5)
        || (currentParams != lastRenderParams);

    if (! changed)
        return;

    hasRenderedOnce = true;
    lastRenderCaptureRev = captureRevision;
    lastRenderInNorm = inMarkerNorm;
    lastRenderOutNorm = outMarkerNorm;
    lastRenderParams = currentParams;

    offlineRenderer.requestRender (getSelectedAudioWithMicroFade (10.0),
                                   capturedSampleRate,
                                   currentParams);
}

void ThrowFXAudioProcessor::startRecording()
{
    stopPreview();
    ringBuffer.startRecording();
}

bool ThrowFXAudioProcessor::stopRecording()
{
    const bool ok = ringBuffer.stopRecordingAndCapture (capturedAudio, capturedSampleRate);
    if (ok)
    {
        ++captureRevision;
        inMarkerNorm = 0.0;
        outMarkerNorm = 1.0;
        hasRenderedOnce = false;
        triggerOfflineRenderIfChanged();
    }
    return ok;
}

void ThrowFXAudioProcessor::setMarkerRange (double inNorm, double outNorm)
{
    inMarkerNorm = std::clamp (inNorm, 0.0, 0.998);
    outMarkerNorm = std::clamp (outNorm, inMarkerNorm + 0.002, 1.0);
}

juce::AudioBuffer<float> ThrowFXAudioProcessor::getSelectedAudioWithMicroFade (double fadeMs) const
{
    return RingBufferCapture::extractSelectionWithMicroFade (capturedAudio,
                                                             capturedSampleRate,
                                                             inMarkerNorm,
                                                             outMarkerNorm,
                                                             fadeMs);
}

void ThrowFXAudioProcessor::queuePreviewBuffer (const juce::AudioBuffer<float>& source, bool isRaw)
{
    if (! previewPrepared.load (std::memory_order_acquire) || source.getNumSamples() <= 0)
        return;

    const auto nextSlot = 1 - activePreviewSlot.load (std::memory_order_acquire);
    auto& dst = previewBuffers[static_cast<size_t> (nextSlot)];
    const auto capacity = dst.getNumSamples();
    if (capacity <= 0)
        return;

    const auto copyLen = std::min (source.getNumSamples(), capacity);
    dst.copyFrom (0, 0, source, 0, 0, copyLen);
    dst.copyFrom (1, 0, source, source.getNumChannels() > 1 ? 1 : 0, 0, copyLen);

    previewLengthSamples[static_cast<size_t> (nextSlot)].store (copyLen, std::memory_order_release);
    previewIsRaw.store (isRaw, std::memory_order_release);
    previewResetRequested.store (true, std::memory_order_release);
    previewProgressNorm.store (0.0f, std::memory_order_release);
    activePreviewSlot.store (nextSlot, std::memory_order_release);
    previewPlaying.store (true, std::memory_order_release);
}

void ThrowFXAudioProcessor::startPreview()
{
    if (! hasCapturedAudio())
        return;

    juce::AudioBuffer<float> rendered;
    double renderedRate = capturedSampleRate;
    if (! offlineRenderer.copyRenderedAudio (rendered, renderedRate))
        return;

    juce::ignoreUnused (renderedRate);
    queuePreviewBuffer (rendered, false);
}

void ThrowFXAudioProcessor::startRawPreview()
{
    if (! hasCapturedAudio())
        return;

    const auto raw = getSelectedAudioWithMicroFade (10.0);
    queuePreviewBuffer (raw, true);
}

void ThrowFXAudioProcessor::stopPreview() noexcept
{
    previewPlaying.store (false, std::memory_order_release);
    previewProgressNorm.store (-1.0f, std::memory_order_release);
}

juce::StringArray ThrowFXAudioProcessor::getPresetNames()
{
    return {
        "Vocal Throw 1/4",
        "Slapback 1/8",
        "Dotted 1/8 Pop",
        "Radio / Telephone 1/4",
        "Lush Fade Out"
    };
}

void ThrowFXAudioProcessor::applyPreset (int presetIndex)
{
    auto setParam = [this] (const juce::String& id, float plainValue)
    {
        if (auto* param = apvts.getParameter (id))
        {
            const auto norm = param->convertTo0to1 (plainValue);
            param->beginChangeGesture();
            param->setValueNotifyingHost (norm);
            param->endChangeGesture();
        }
    };

    switch (presetIndex)
    {
        case 0: // Vocal Throw 1/4
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 6.0f); // 1/4
            setParam ("delayFeedback", 0.45f);
            setParam ("delayMix", 0.65f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.55f);
            setParam ("reverbMix", 0.35f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 180.0f);
            setParam ("highCut", 8000.0f);
            setParam ("outputGain", 0.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 1: // Slapback 1/8
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 3.0f); // 1/8
            setParam ("delayFeedback", 0.28f);
            setParam ("delayMix", 0.60f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.35f);
            setParam ("reverbMix", 0.20f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 240.0f);
            setParam ("highCut", 6500.0f);
            setParam ("outputGain", 0.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 2: // Dotted 1/8 Pop
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 5.0f); // 1/8D
            setParam ("delayFeedback", 0.48f);
            setParam ("delayMix", 0.68f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.50f);
            setParam ("reverbMix", 0.30f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 220.0f);
            setParam ("highCut", 9000.0f);
            setParam ("outputGain", 0.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 3: // Radio / Telephone 1/4
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 6.0f); // 1/4
            setParam ("delayFeedback", 0.52f);
            setParam ("delayMix", 0.75f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.42f);
            setParam ("reverbMix", 0.25f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 550.0f);
            setParam ("highCut", 2800.0f);
            setParam ("outputGain", 1.5f);
            setParam ("wetOnly", 1.0f);
            break;

        case 4: // Lush Fade Out
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 5.0f); // 1/8D
            setParam ("delayFeedback", 0.60f);
            setParam ("delayMix", 0.60f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.82f);
            setParam ("reverbMix", 0.58f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 220.0f);
            setParam ("highCut", 5500.0f);
            setParam ("outputGain", 0.0f);
            setParam ("wetOnly", 1.0f);
            break;

        default:
            break;
    }
}

bool ThrowFXAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* ThrowFXAudioProcessor::createEditor() { return new ThrowFXAudioProcessorEditor (*this); }

void ThrowFXAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("inMarkerNorm", inMarkerNorm, nullptr);
    state.setProperty ("outMarkerNorm", outMarkerNorm, nullptr);
    state.setProperty ("mutePassThrough", mutePassThrough.load (std::memory_order_acquire), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ThrowFXAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    const auto tree = juce::ValueTree::fromXml (*xml);
    const auto savedIn = static_cast<double> (tree.getProperty ("inMarkerNorm", 0.10));
    const auto savedOut = static_cast<double> (tree.getProperty ("outMarkerNorm", 0.90));
    const auto savedMute = static_cast<bool> (tree.getProperty ("mutePassThrough", false));

    setMarkerRange (savedIn, savedOut);
    setMutePassThrough (savedMute);
    apvts.replaceState (tree);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThrowFXAudioProcessor();
}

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

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Mode",
        FXProcessor::getModeNames(), 0)); // default Throw

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "reverse", 1 }, "Reverse", false));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "pitchSemitones", 1 }, "Pitch",
        -12, 12, 0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "doublerMix", 1 }, "Doubler",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "tapeStopCurve", 1 }, "Tape Stop Curve",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f));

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
        juce::ParameterID { "reverbDamping", 1 }, "Reverb Damping",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.45f));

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

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "stutterRate", 1 }, "Stutter Rate",
        FXProcessor::getDivisionNames(), 1)); // default 1/16

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { "stutterRepeats", 1 }, "Stutter Repeats",
        2, 16, 4));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "stutterFadeIn", 1 }, "Stutter Fade In",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));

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
    paramMode           = apvts.getRawParameterValue ("mode");
    paramReverse        = apvts.getRawParameterValue ("reverse");
    paramPitchSemitones = apvts.getRawParameterValue ("pitchSemitones");
    paramDoublerMix     = apvts.getRawParameterValue ("doublerMix");
    paramTapeStopCurve  = apvts.getRawParameterValue ("tapeStopCurve");
    paramEchoEnabled    = apvts.getRawParameterValue ("echoEnabled");
    paramDelayTime      = apvts.getRawParameterValue ("delayTime");
    paramDelayFeedback  = apvts.getRawParameterValue ("delayFeedback");
    paramDelayMix       = apvts.getRawParameterValue ("delayMix");
    paramPingPong       = apvts.getRawParameterValue ("pingPong");
    paramReverbEnabled  = apvts.getRawParameterValue ("reverbEnabled");
    paramReverbSize     = apvts.getRawParameterValue ("reverbSize");
    paramReverbDamping  = apvts.getRawParameterValue ("reverbDamping");
    paramReverbMix      = apvts.getRawParameterValue ("reverbMix");
    paramFilterEnabled  = apvts.getRawParameterValue ("filterEnabled");
    paramLowCut         = apvts.getRawParameterValue ("lowCut");
    paramHighCut        = apvts.getRawParameterValue ("highCut");
    paramStutterRate    = apvts.getRawParameterValue ("stutterRate");
    paramStutterRepeats = apvts.getRawParameterValue ("stutterRepeats");
    paramStutterFadeIn  = apvts.getRawParameterValue ("stutterFadeIn");
    paramWetOnly        = apvts.getRawParameterValue ("wetOnly");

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
    return 4.0;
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
    previewPrepared.store (false, std::memory_order_release);
    previewPlaying.store (false, std::memory_order_release);

    const auto safeRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    ringBuffer.prepare (safeRate, 15.0, 4.0);

    const auto maxPreviewSamples = std::max (1, static_cast<int> (std::ceil (safeRate * kMaxPreviewSeconds)));
    previewBuffers[0].setSize (2, maxPreviewSamples, false, true, false);
    previewBuffers[1].setSize (2, maxPreviewSamples, false, true, false);
    previewLengthSamples[0].store (0, std::memory_order_release);
    previewLengthSamples[1].store (0, std::memory_order_release);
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
    p.modeIndex          = paramMode != nullptr ? static_cast<int> (std::llround (paramMode->load (std::memory_order_relaxed))) : 0;
    p.reverseInput       = paramReverse != nullptr ? (paramReverse->load (std::memory_order_relaxed) >= 0.5f) : false;
    p.pitchSemitones     = paramPitchSemitones != nullptr ? static_cast<int> (std::llround (paramPitchSemitones->load (std::memory_order_relaxed))) : 0;
    p.doublerMix         = paramDoublerMix != nullptr ? paramDoublerMix->load (std::memory_order_relaxed) : 0.0f;
    p.tapeStopCurve      = paramTapeStopCurve != nullptr ? paramTapeStopCurve->load (std::memory_order_relaxed) : 0.55f;
    p.echoEnabled        = paramEchoEnabled != nullptr ? (paramEchoEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.delayDivisionIndex = paramDelayTime != nullptr ? static_cast<int> (std::llround (paramDelayTime->load (std::memory_order_relaxed))) : 6;
    p.delayFeedback      = paramDelayFeedback != nullptr ? paramDelayFeedback->load (std::memory_order_relaxed) : 0.45f;
    p.delayMix           = paramDelayMix != nullptr ? paramDelayMix->load (std::memory_order_relaxed) : 0.65f;
    p.pingPong           = paramPingPong != nullptr ? (paramPingPong->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.reverbEnabled      = paramReverbEnabled != nullptr ? (paramReverbEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.reverbSize         = paramReverbSize != nullptr ? paramReverbSize->load (std::memory_order_relaxed) : 0.55f;
    p.reverbDamping      = paramReverbDamping != nullptr ? paramReverbDamping->load (std::memory_order_relaxed) : 0.45f;
    p.reverbMix          = paramReverbMix != nullptr ? paramReverbMix->load (std::memory_order_relaxed) : 0.35f;
    p.filterEnabled      = paramFilterEnabled != nullptr ? (paramFilterEnabled->load (std::memory_order_relaxed) >= 0.5f) : true;
    p.lowCutHz           = paramLowCut != nullptr ? paramLowCut->load (std::memory_order_relaxed) : 180.0f;
    p.highCutHz          = paramHighCut != nullptr ? paramHighCut->load (std::memory_order_relaxed) : 8000.0f;
    p.stutterRateIndex   = paramStutterRate != nullptr ? static_cast<int> (std::llround (paramStutterRate->load (std::memory_order_relaxed))) : 1;
    p.stutterRepeats     = paramStutterRepeats != nullptr ? static_cast<int> (std::llround (paramStutterRepeats->load (std::memory_order_relaxed))) : 4;
    p.stutterFadeIn      = paramStutterFadeIn != nullptr ? paramStutterFadeIn->load (std::memory_order_relaxed) : 0.35f;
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

bool ThrowFXAudioProcessor::captureLastBuffer()
{
    const bool ok = ringBuffer.captureSnapshot (capturedAudio, capturedSampleRate);
    if (ok)
    {
        ++captureRevision;
        inMarkerNorm = std::clamp (inMarkerNorm, 0.0, 0.99);
        outMarkerNorm = std::clamp (outMarkerNorm, inMarkerNorm + 0.005, 1.0);
        triggerOfflineRenderIfChanged();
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

    juce::AudioBuffer<float> rendered;
    double renderedRate = capturedSampleRate;
    if (! offlineRenderer.copyRenderedAudio (rendered, renderedRate))
        return;

    juce::ignoreUnused (renderedRate);

    const auto nextSlot = 1 - activePreviewSlot.load (std::memory_order_acquire);
    auto& dst = previewBuffers[static_cast<size_t> (nextSlot)];
    const auto capacity = dst.getNumSamples();
    if (capacity <= 0)
        return;

    const auto copyLen = std::min (rendered.getNumSamples(), capacity);
    dst.copyFrom (0, 0, rendered, 0, 0, copyLen);
    dst.copyFrom (1, 0, rendered, rendered.getNumChannels() > 1 ? 1 : 0, 0, copyLen);

    previewLengthSamples[static_cast<size_t> (nextSlot)].store (copyLen, std::memory_order_release);
    previewResetRequested.store (true, std::memory_order_release);
    activePreviewSlot.store (nextSlot, std::memory_order_release);
    previewPlaying.store (true, std::memory_order_release);
}

void ThrowFXAudioProcessor::stopPreview() noexcept
{
    previewPlaying.store (false, std::memory_order_release);
}

juce::StringArray ThrowFXAudioProcessor::getPresetNames()
{
    return {
        "Vocal Throw 1/4",
        "Lush Fade Out",
        "Pre-Vocal Sweep",
        "1/16 Stutter Build",
        "Vinyl Tape Stop",
        "Deep Wide Chop"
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
            setParam ("mode", 0.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", 0.0f);
            setParam ("doublerMix", 0.0f);
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 6.0f); // 1/4
            setParam ("delayFeedback", 0.45f);
            setParam ("delayMix", 0.65f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.55f);
            setParam ("reverbDamping", 0.45f);
            setParam ("reverbMix", 0.35f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 180.0f);
            setParam ("highCut", 8000.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 1: // Lush Fade Out
            setParam ("mode", 0.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", 0.0f);
            setParam ("doublerMix", 0.25f);
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 5.0f); // 1/8D
            setParam ("delayFeedback", 0.58f);
            setParam ("delayMix", 0.60f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.82f);
            setParam ("reverbDamping", 0.35f);
            setParam ("reverbMix", 0.60f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 220.0f);
            setParam ("highCut", 6000.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 2: // Pre-Vocal Sweep
            setParam ("mode", 2.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", 0.0f);
            setParam ("doublerMix", 0.0f);
            setParam ("echoEnabled", 0.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.85f);
            setParam ("reverbDamping", 0.30f);
            setParam ("reverbMix", 0.72f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 200.0f);
            setParam ("highCut", 9000.0f);
            setParam ("wetOnly", 1.0f);
            break;

        case 3: // 1/16 Stutter Build
            setParam ("mode", 1.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", 0.0f);
            setParam ("doublerMix", 0.15f);
            setParam ("stutterRate", 1.0f); // 1/16
            setParam ("stutterRepeats", 6.0f);
            setParam ("stutterFadeIn", 0.65f);
            setParam ("echoEnabled", 0.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.45f);
            setParam ("reverbDamping", 0.50f);
            setParam ("reverbMix", 0.20f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 220.0f);
            setParam ("highCut", 10000.0f);
            setParam ("wetOnly", 0.0f);
            break;

        case 4: // Vinyl Tape Stop
            setParam ("mode", 3.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", 0.0f);
            setParam ("doublerMix", 0.0f);
            setParam ("tapeStopCurve", 0.60f);
            setParam ("echoEnabled", 0.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.40f);
            setParam ("reverbDamping", 0.55f);
            setParam ("reverbMix", 0.15f);
            setParam ("filterEnabled", 0.0f);
            setParam ("wetOnly", 0.0f);
            break;

        case 5: // Deep Wide Chop
            setParam ("mode", 0.0f);
            setParam ("reverse", 0.0f);
            setParam ("pitchSemitones", -12.0f);
            setParam ("doublerMix", 0.75f);
            setParam ("echoEnabled", 1.0f);
            setParam ("delayTime", 3.0f); // 1/8
            setParam ("delayFeedback", 0.35f);
            setParam ("delayMix", 0.45f);
            setParam ("pingPong", 1.0f);
            setParam ("reverbEnabled", 1.0f);
            setParam ("reverbSize", 0.50f);
            setParam ("reverbDamping", 0.45f);
            setParam ("reverbMix", 0.30f);
            setParam ("filterEnabled", 1.0f);
            setParam ("lowCut", 120.0f);
            setParam ("highCut", 7500.0f);
            setParam ("wetOnly", 0.0f);
            break;

        default:
            break;
    }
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

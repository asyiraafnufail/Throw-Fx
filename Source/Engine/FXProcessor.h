#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

struct FXParameters
{
    bool echoEnabled = true;
    int delayDivisionIndex = 6; // default 1/4 in 12-item division list
    float delayFeedback = 0.45f;
    float delayMix = 0.65f;
    bool pingPong = true;

    bool reverbEnabled = true;
    float reverbSize = 0.55f;
    float reverbMix = 0.35f;

    bool filterEnabled = true;
    float lowCutHz = 180.0f;
    float highCutHz = 8000.0f;

    float outputGainDb = 0.0f;

    bool wetOnly = true;
    double hostBpm = 120.0;

    bool operator== (const FXParameters& other) const noexcept
    {
        return echoEnabled == other.echoEnabled
            && delayDivisionIndex == other.delayDivisionIndex
            && std::abs (delayFeedback - other.delayFeedback) < 1e-4f
            && std::abs (delayMix - other.delayMix) < 1e-4f
            && pingPong == other.pingPong
            && reverbEnabled == other.reverbEnabled
            && std::abs (reverbSize - other.reverbSize) < 1e-4f
            && std::abs (reverbMix - other.reverbMix) < 1e-4f
            && filterEnabled == other.filterEnabled
            && std::abs (lowCutHz - other.lowCutHz) < 0.1f
            && std::abs (highCutHz - other.highCutHz) < 0.1f
            && std::abs (outputGainDb - other.outputGainDb) < 0.05f
            && wetOnly == other.wetOnly
            && std::abs (hostBpm - other.hostBpm) < 0.05;
    }

    bool operator!= (const FXParameters& other) const noexcept
    {
        return ! (*this == other);
    }
};

/**
 * Focused stereo Vocal Throw FX chain:
 *   BPM-sync Ping-Pong Echo + Reverb + Tone HPF/LPF + Soft-Clip Safety.
 *
 * OfflineRenderer creates a local stack instance inside renderOffline() so it
 * never shares DSP state with any real-time thread.
 */
class FXProcessor final
{
public:
    FXProcessor() = default;

    static juce::StringArray getDivisionNames();
    static double getBeatsForDivision (int index) noexcept;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void process (juce::AudioBuffer<float>& buffer, const FXParameters& params);

    static juce::AudioBuffer<float> renderOffline (const juce::AudioBuffer<float>& inputSlice,
                                                   double sampleRate,
                                                   const FXParameters& params,
                                                   double minTailSeconds = 3.0,
                                                   std::atomic<bool>* shouldCancel = nullptr);

private:
    static float softClipSafety (float sample) noexcept;
    static float echoWarmth (float sample) noexcept;
    static double computeDynamicTailSeconds (const FXParameters& params, double minTailSeconds) noexcept;
    static void applyFadeOut (juce::AudioBuffer<float>& buffer, double sampleRate, double fadeOutMs) noexcept;
    static void autoTrimTrailingSilence (juce::AudioBuffer<float>& buffer,
                                         double sampleRate,
                                         float threshold = 0.001f);

    void processChunk (float* left, float* right, int numSamples, const FXParameters& params);

    double currentSampleRate = 44100.0;
    int maxDelaySamples = 176400;
    int maxPreDelaySamples = 4096;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLineL { 176400 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLineR { 176400 };

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> revPreDelayL { 8192 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> revPreDelayR { 8192 };

    juce::dsp::StateVariableTPTFilter<float> lowCutL;
    juce::dsp::StateVariableTPTFilter<float> lowCutR;
    juce::dsp::StateVariableTPTFilter<float> highCutL;
    juce::dsp::StateVariableTPTFilter<float> highCutR;

    juce::dsp::StateVariableTPTFilter<float> revLowCutL;
    juce::dsp::StateVariableTPTFilter<float> revLowCutR;
    juce::dsp::StateVariableTPTFilter<float> revHighCutL;
    juce::dsp::StateVariableTPTFilter<float> revHighCutR;

    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> reverbScratch;
    juce::SmoothedValue<float> smoothedDelaySamples;
    bool delayInitialized = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FXProcessor)
};

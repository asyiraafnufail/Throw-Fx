#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>

struct FXParameters
{
    int delayDivisionIndex = 3; // 0:1/16, 1:1/8, 2:1/8T, 3:1/4, 4:1/4D, 5:1/2
    float delayFeedback = 0.45f;
    float delayMix = 0.65f;
    bool pingPong = true;

    float reverbSize = 0.55f;
    float reverbDamping = 0.45f;
    float reverbMix = 0.35f;

    float lowCutHz = 180.0f;
    float highCutHz = 8000.0f;

    bool wetOnly = true;
    double hostBpm = 120.0;
};

/**
 * Self-contained stereo FX chain:
 *   BPM-sync Ping-Pong Delay + Tone HPF/LPF + Reverb + Soft-Clip Safety.
 *
 * OfflineRenderer MUST own a separate FXProcessor instance from the real-time
 * preview instance to avoid DSP state data races.
 */
class FXProcessor final
{
public:
    FXProcessor() = default;

    static juce::StringArray getDivisionNames();
    static double getBeatsForDivision (int index) noexcept;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Real-time safe as long as buffer is processed in chunks <= maxBlockSize. */
    void process (juce::AudioBuffer<float>& buffer, const FXParameters& params);

private:
    static float softClipSafety (float sample) noexcept;
    void processChunk (float* left, float* right, int numSamples, const FXParameters& params);

    double currentSampleRate = 44100.0;
    int maxDelaySamples = 176400;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLineL { 176400 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLineR { 176400 };

    juce::dsp::StateVariableTPTFilter<float> lowCutL;
    juce::dsp::StateVariableTPTFilter<float> lowCutR;
    juce::dsp::StateVariableTPTFilter<float> highCutL;
    juce::dsp::StateVariableTPTFilter<float> highCutR;

    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> reverbScratch;
    juce::SmoothedValue<float> smoothedDelaySamples;
    bool delayInitialized = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FXProcessor)
};

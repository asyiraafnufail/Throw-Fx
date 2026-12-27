#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

struct FXParameters
{
    int modeIndex = 0;          // 0: Throw, 1: Stutter, 2: Sweep, 3: Tape Stop
    bool reverseInput = false;

    int pitchSemitones = 0;     // -12..+12 (0 = bypass)
    float doublerMix = 0.0f;    // 0..1 (0 = bypass)
    float tapeStopCurve = 0.55f;// 0..1 (deceleration curve)

    bool echoEnabled = true;
    int delayDivisionIndex = 6; // default 1/4 in 12-item division list
    float delayFeedback = 0.45f;
    float delayMix = 0.65f;
    bool pingPong = true;

    bool reverbEnabled = true;
    float reverbSize = 0.55f;
    float reverbDamping = 0.45f;
    float reverbMix = 0.35f;

    bool filterEnabled = true;
    float lowCutHz = 180.0f;
    float highCutHz = 8000.0f;

    int stutterRateIndex = 1;   // default 1/16
    int stutterRepeats = 4;     // 2..16
    float stutterFadeIn = 0.35f;// 0..1

    bool wetOnly = true;
    double hostBpm = 120.0;

    bool operator== (const FXParameters& other) const noexcept
    {
        return modeIndex == other.modeIndex
            && reverseInput == other.reverseInput
            && pitchSemitones == other.pitchSemitones
            && std::abs (doublerMix - other.doublerMix) < 1e-4f
            && std::abs (tapeStopCurve - other.tapeStopCurve) < 1e-4f
            && echoEnabled == other.echoEnabled
            && delayDivisionIndex == other.delayDivisionIndex
            && std::abs (delayFeedback - other.delayFeedback) < 1e-4f
            && std::abs (delayMix - other.delayMix) < 1e-4f
            && pingPong == other.pingPong
            && reverbEnabled == other.reverbEnabled
            && std::abs (reverbSize - other.reverbSize) < 1e-4f
            && std::abs (reverbDamping - other.reverbDamping) < 1e-4f
            && std::abs (reverbMix - other.reverbMix) < 1e-4f
            && filterEnabled == other.filterEnabled
            && std::abs (lowCutHz - other.lowCutHz) < 0.1f
            && std::abs (highCutHz - other.highCutHz) < 0.1f
            && stutterRateIndex == other.stutterRateIndex
            && stutterRepeats == other.stutterRepeats
            && std::abs (stutterFadeIn - other.stutterFadeIn) < 1e-4f
            && wetOnly == other.wetOnly
            && std::abs (hostBpm - other.hostBpm) < 0.05;
    }

    bool operator!= (const FXParameters& other) const noexcept
    {
        return ! (*this == other);
    }
};

/**
 * Self-contained stereo FX chain:
 *   Voice shaping (Pitch Shift, Stereo Doubler) +
 *   Modes (Throw, Stutter, Sweep, Tape Stop) +
 *   BPM-sync Ping-Pong Delay + Tone HPF/LPF + Reverb + Soft-Clip Safety.
 *
 * OfflineRenderer MUST use a separate FXProcessor instance (renderOffline creates
 * a local stack instance) to prevent any DSP state data race.
 */
class FXProcessor final
{
public:
    FXProcessor() = default;

    static juce::StringArray getModeNames();
    static juce::StringArray getDivisionNames();
    static double getBeatsForDivision (int index) noexcept;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Real-time safe as long as buffer is processed in chunks <= maxBlockSize. */
    void process (juce::AudioBuffer<float>& buffer, const FXParameters& params);

    /**
     * Full offline render supporting Throw, Stutter, Sweep, Tape Stop, Reverse,
     * Pitch Shift (-12..+12 st), Stereo Doubler, per-module ON/OFF, tail padding,
     * soft-clip safety, and -60 dB auto-trim.
     */
    static juce::AudioBuffer<float> renderOffline (const juce::AudioBuffer<float>& inputSlice,
                                                   double sampleRate,
                                                   const FXParameters& params,
                                                   double tailSeconds = 4.0,
                                                   std::atomic<bool>* shouldCancel = nullptr);

private:
    static float softClipSafety (float sample) noexcept;
    static float readLinearSample (const float* data, int numSamples, double pos) noexcept;
    static void reverseBuffer (juce::AudioBuffer<float>& buffer) noexcept;
    static void applyEdgeFade (juce::AudioBuffer<float>& buffer, double sampleRate, double fadeInMs, double fadeOutMs) noexcept;
    static void applyPitchShift (juce::AudioBuffer<float>& buffer, double sampleRate, int semitones);
    static void applyDoubler (juce::AudioBuffer<float>& buffer, double sampleRate, float mix);
    static void applyTapeStop (juce::AudioBuffer<float>& buffer, double sampleRate, float curve);
    static juce::AudioBuffer<float> buildStutterBuffer (const juce::AudioBuffer<float>& source,
                                                        double sampleRate,
                                                        const FXParameters& params);
    static void autoTrimSilence (juce::AudioBuffer<float>& buffer,
                                 double sampleRate,
                                 bool trimLeading,
                                 bool trimTrailing,
                                 float threshold = 0.001f); // -60 dB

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

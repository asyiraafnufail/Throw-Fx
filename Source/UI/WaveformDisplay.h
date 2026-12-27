#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

class WaveformDisplay final : public juce::Component,
                              public juce::SettableTooltipClient
{
public:
    WaveformDisplay();
    ~WaveformDisplay() override = default;

    void setAudioData (const juce::AudioBuffer<float>& buffer, double sampleRate);
    void setRecordingPreview (const juce::AudioBuffer<float>& buffer, double sampleRate);
    void setMarkers (double inNorm, double outNorm, bool notify = false);
    void setPlayheadNorm (double norm);

    double getInMarker() const noexcept  { return inMarker; }
    double getOutMarker() const noexcept { return outMarker; }
    double getTotalSeconds() const noexcept;

    void zoomIn();
    void zoomOut();
    void resetZoom();
    double getZoomFactor() const noexcept;

    std::function<void (double, double)> onMarkersChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

private:
    enum class DragTarget
    {
        None,
        InMarker,
        OutMarker,
        SelectRegion,
        PanView
    };

    juce::Rectangle<float> getWaveformArea() const noexcept;
    float normToX (double norm) const noexcept;
    double xToNorm (float x) const noexcept;
    double getMinMarkerGap() const noexcept;
    DragTarget hitTestMarker (juce::Point<float> pos) const noexcept;
    void applyZoomAround (double anchorNorm, double factor);
    void clampViewport() noexcept;
    void rebuildPeaks();
    void drawChannelWaveform (juce::Graphics& g,
                              juce::Rectangle<float> area,
                              const std::vector<float>& minPeaks,
                              const std::vector<float>& maxPeaks,
                              juce::Colour colour) const;
    void drawMarker (juce::Graphics& g,
                     juce::Rectangle<float> waveArea,
                     float x,
                     const juce::String& label,
                     juce::Colour colour,
                     bool alignLeft) const;

    juce::AudioBuffer<float> audioData;
    double currentSampleRate = 44100.0;
    bool isShowingRecording = false;

    std::vector<float> minPeaksL;
    std::vector<float> maxPeaksL;
    std::vector<float> minPeaksR;
    std::vector<float> maxPeaksR;
    int cachedWidth = 0;

    double viewStartNorm = 0.0;
    double viewEndNorm = 1.0;

    double inMarker = 0.0;
    double outMarker = 1.0;
    double playheadNorm = -1.0;
    DragTarget activeDrag = DragTarget::None;
    double selectAnchorNorm = 0.0;
    double panStartViewStart = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformDisplay)
};

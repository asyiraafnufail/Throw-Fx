#include "WaveformDisplay.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kTopLabelMargin = 24.0f;
    constexpr float kSidePadding = 10.0f;
    constexpr float kBottomPadding = 10.0f;
    constexpr float kHitTolerancePx = 10.0f;
}

WaveformDisplay::WaveformDisplay()
{
    setOpaque (false);
}

void WaveformDisplay::setAudioData (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    audioData.makeCopyOf (buffer);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    rebuildPeaks();
    repaint();
}

void WaveformDisplay::setMarkers (double inNorm, double outNorm, bool notify)
{
    const auto minGap = getMinMarkerGap();
    auto newIn = std::clamp (inNorm, 0.0, 1.0 - minGap);
    auto newOut = std::clamp (outNorm, newIn + minGap, 1.0);

    inMarker = newIn;
    outMarker = newOut;
    repaint();

    if (notify && onMarkersChanged != nullptr)
        onMarkersChanged (inMarker, outMarker);
}

double WaveformDisplay::getTotalSeconds() const noexcept
{
    if (audioData.getNumSamples() <= 0 || currentSampleRate <= 0.0)
        return 0.0;

    return static_cast<double> (audioData.getNumSamples()) / currentSampleRate;
}

juce::Rectangle<float> WaveformDisplay::getWaveformArea() const noexcept
{
    return getLocalBounds().toFloat()
        .withTrimmedLeft (kSidePadding)
        .withTrimmedRight (kSidePadding)
        .withTrimmedTop (kTopLabelMargin)
        .withTrimmedBottom (kBottomPadding);
}

float WaveformDisplay::normToX (double norm) const noexcept
{
    const auto area = getWaveformArea();
    return area.getX() + static_cast<float> (std::clamp (norm, 0.0, 1.0)) * area.getWidth();
}

double WaveformDisplay::xToNorm (float x) const noexcept
{
    const auto area = getWaveformArea();
    if (area.getWidth() <= 0.0f)
        return 0.0;

    return std::clamp (static_cast<double> ((x - area.getX()) / area.getWidth()), 0.0, 1.0);
}

double WaveformDisplay::getMinMarkerGap() const noexcept
{
    const auto totalSec = getTotalSeconds();
    if (totalSec <= 0.0)
        return 0.01;

    return std::clamp (std::max (0.005, 0.02 / totalSec), 0.005, 0.5);
}

WaveformDisplay::DragTarget WaveformDisplay::hitTestMarker (juce::Point<float> pos) const noexcept
{
    if (audioData.getNumSamples() <= 0)
        return DragTarget::None;

    const auto inX = normToX (inMarker);
    const auto outX = normToX (outMarker);
    const auto distIn = std::abs (pos.x - inX);
    const auto distOut = std::abs (pos.x - outX);

    if (distIn <= kHitTolerancePx && distIn <= distOut)
        return DragTarget::InMarker;
    if (distOut <= kHitTolerancePx)
        return DragTarget::OutMarker;

    return DragTarget::None;
}

void WaveformDisplay::rebuildPeaks()
{
    const auto area = getWaveformArea();
    const auto widthPx = std::max (0, static_cast<int> (std::ceil (area.getWidth())));
    cachedWidth = widthPx;

    minPeaksL.clear();
    maxPeaksL.clear();
    minPeaksR.clear();
    maxPeaksR.clear();

    const auto numSamples = audioData.getNumSamples();
    const auto numChannels = audioData.getNumChannels();
    if (widthPx <= 0 || numSamples <= 0 || numChannels <= 0)
        return;

    minPeaksL.resize (static_cast<size_t> (widthPx), 0.0f);
    maxPeaksL.resize (static_cast<size_t> (widthPx), 0.0f);
    minPeaksR.resize (static_cast<size_t> (widthPx), 0.0f);
    maxPeaksR.resize (static_cast<size_t> (widthPx), 0.0f);

    const auto* left = audioData.getReadPointer (0);
    const auto* right = numChannels > 1 ? audioData.getReadPointer (1) : left;

    for (int x = 0; x < widthPx; ++x)
    {
        const auto start = static_cast<int> ((static_cast<double> (x) / widthPx) * numSamples);
        const auto end = std::min (numSamples,
                                   std::max (start + 1,
                                             static_cast<int> ((static_cast<double> (x + 1) / widthPx) * numSamples)));

        float minL = left[start];
        float maxL = left[start];
        float minR = right[start];
        float maxR = right[start];

        for (int i = start + 1; i < end; ++i)
        {
            minL = std::min (minL, left[i]);
            maxL = std::max (maxL, left[i]);
            minR = std::min (minR, right[i]);
            maxR = std::max (maxR, right[i]);
        }

        const auto idx = static_cast<size_t> (x);
        minPeaksL[idx] = std::clamp (minL, -1.0f, 1.0f);
        maxPeaksL[idx] = std::clamp (maxL, -1.0f, 1.0f);
        minPeaksR[idx] = std::clamp (minR, -1.0f, 1.0f);
        maxPeaksR[idx] = std::clamp (maxR, -1.0f, 1.0f);
    }
}

void WaveformDisplay::drawChannelWaveform (juce::Graphics& g,
                                           juce::Rectangle<float> area,
                                           const std::vector<float>& minPeaks,
                                           const std::vector<float>& maxPeaks,
                                           juce::Colour colour) const
{
    const auto count = static_cast<int> (minPeaks.size());
    if (count <= 0 || area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
        return;

    const auto midY = area.getCentreY();
    const auto halfH = area.getHeight() * 0.45f;

    g.setColour (juce::Colour (0x33708198));
    g.drawHorizontalLine (static_cast<int> (midY), area.getX(), area.getRight());

    juce::Path p;
    for (int i = 0; i < count; ++i)
    {
        const auto x = area.getX() + (static_cast<float> (i) / static_cast<float> (std::max (1, count - 1))) * area.getWidth();
        const auto yTop = midY - maxPeaks[static_cast<size_t> (i)] * halfH;
        const auto yBottom = midY - minPeaks[static_cast<size_t> (i)] * halfH;
        p.addLineSegment (juce::Line<float> (x, yTop, x, std::max (yTop + 1.0f, yBottom)), 1.0f);
    }

    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

void WaveformDisplay::drawMarker (juce::Graphics& g,
                                  juce::Rectangle<float> waveArea,
                                  float x,
                                  const juce::String& label,
                                  juce::Colour colour,
                                  bool alignLeft) const
{
    g.setColour (colour);
    g.drawVerticalLine (static_cast<int> (std::round (x)), waveArea.getY(), waveArea.getBottom());

    constexpr float pillW = 38.0f;
    constexpr float pillH = 18.0f;
    auto pillX = alignLeft ? x - 2.0f : x - pillW + 2.0f;
    pillX = std::clamp (pillX, 2.0f, static_cast<float> (getWidth()) - pillW - 2.0f);

    const juce::Rectangle<float> pill (pillX, 3.0f, pillW, pillH);
    g.setColour (colour);
    g.fillRoundedRectangle (pill, 4.0f);

    g.setColour (juce::Colour (0xff0e1116));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (label, pill, juce::Justification::centred, false);
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff12161d));
    g.fillRoundedRectangle (bounds, 10.0f);

    g.setColour (juce::Colour (0xff2b3342));
    g.drawRoundedRectangle (bounds.reduced (0.75f), 10.0f, 1.5f);

    const auto waveArea = getWaveformArea();

    if (audioData.getNumSamples() <= 0)
    {
        g.setColour (juce::Colour (0xff8a99ad));
        g.setFont (juce::FontOptions (15.0f, juce::Font::plain));
        g.drawText ("Play audio in FL Studio, then click CAPTURE to freeze the last 15 seconds",
                    waveArea, juce::Justification::centred, true);
        return;
    }

    if (cachedWidth != static_cast<int> (std::ceil (waveArea.getWidth())))
        const_cast<WaveformDisplay*> (this)->rebuildPeaks();

    const auto laneGap = 8.0f;
    const auto laneHeight = (waveArea.getHeight() - laneGap) * 0.5f;
    const auto laneL = waveArea.withHeight (laneHeight);
    const auto laneR = waveArea.withTrimmedTop (laneHeight + laneGap);

    g.setColour (juce::Colour (0xff171c25));
    g.fillRoundedRectangle (laneL, 6.0f);
    g.fillRoundedRectangle (laneR, 6.0f);

    drawChannelWaveform (g, laneL, minPeaksL, maxPeaksL, juce::Colour (0xff67c7f9));
    drawChannelWaveform (g, laneR, minPeaksR, maxPeaksR, juce::Colour (0xff58b4e8));

    g.setColour (juce::Colour (0x88b0bfd1));
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("L", laneL.reduced (6.0f, 4.0f), juce::Justification::topLeft, false);
    g.drawText ("R", laneR.reduced (6.0f, 4.0f), juce::Justification::topLeft, false);

    // Selection highlight and dimmed outside regions
    const auto inX = normToX (inMarker);
    const auto outX = normToX (outMarker);

    g.setColour (juce::Colour (0xaa0b0e13));
    if (inX > waveArea.getX())
        g.fillRect (waveArea.getX(), waveArea.getY(), inX - waveArea.getX(), waveArea.getHeight());
    if (outX < waveArea.getRight())
        g.fillRect (outX, waveArea.getY(), waveArea.getRight() - outX, waveArea.getHeight());

    g.setColour (juce::Colour (0x1857d3b4));
    g.fillRect (inX, waveArea.getY(), std::max (0.0f, outX - inX), waveArea.getHeight());

    drawMarker (g, waveArea, inX, "IN", juce::Colour (0xff4ce0b3), true);
    drawMarker (g, waveArea, outX, "OUT", juce::Colour (0xfff6a95b), false);
}

void WaveformDisplay::resized()
{
    rebuildPeaks();
}

void WaveformDisplay::mouseMove (const juce::MouseEvent& event)
{
    const auto target = hitTestMarker (event.position);
    setMouseCursor (target == DragTarget::None
                        ? juce::MouseCursor::NormalCursor
                        : juce::MouseCursor::LeftRightResizeCursor);
}

void WaveformDisplay::mouseDown (const juce::MouseEvent& event)
{
    activeDrag = hitTestMarker (event.position);
    if (activeDrag != DragTarget::None)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void WaveformDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (activeDrag == DragTarget::None)
        return;

    const auto norm = xToNorm (event.position.x);
    const auto minGap = getMinMarkerGap();

    if (activeDrag == DragTarget::InMarker)
        inMarker = std::clamp (norm, 0.0, outMarker - minGap);
    else if (activeDrag == DragTarget::OutMarker)
        outMarker = std::clamp (norm, inMarker + minGap, 1.0);

    repaint();

    if (onMarkersChanged != nullptr)
        onMarkersChanged (inMarker, outMarker);
}

void WaveformDisplay::mouseUp (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);
    activeDrag = DragTarget::None;
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

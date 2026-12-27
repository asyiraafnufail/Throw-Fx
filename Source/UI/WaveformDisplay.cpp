#include "WaveformDisplay.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr float kTopLabelMargin = 22.0f;
    constexpr float kSidePadding = 10.0f;
    constexpr float kBottomPadding = 10.0f;
    constexpr float kHitTolerancePx = 9.0f;
    constexpr double kMinViewSpan = 0.02; // up to 50x zoom
}

WaveformDisplay::WaveformDisplay()
{
    setOpaque (false);
}

void WaveformDisplay::setAudioData (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    isShowingRecording = false;
    audioData.makeCopyOf (buffer);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    viewStartNorm = 0.0;
    viewEndNorm = 1.0;
    playheadNorm = -1.0;
    rebuildPeaks();
    repaint();
}

void WaveformDisplay::setRecordingPreview (const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    isShowingRecording = true;
    audioData.makeCopyOf (buffer);
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    viewStartNorm = 0.0;
    viewEndNorm = 1.0;
    playheadNorm = -1.0;
    rebuildPeaks();
    repaint();
}

void WaveformDisplay::setPlayheadNorm (double norm)
{
    const auto next = (norm >= 0.0 && norm <= 1.0) ? norm : -1.0;
    if ((next < 0.0) == (playheadNorm < 0.0) && std::abs (next - playheadNorm) < 0.0005)
        return;

    playheadNorm = next;
    repaint();
}

void WaveformDisplay::setMarkers (double inNorm, double outNorm, bool notify)
{
    const auto minGap = getMinMarkerGap();
    const auto newIn = std::clamp (inNorm, 0.0, 1.0 - minGap);
    const auto newOut = std::clamp (outNorm, newIn + minGap, 1.0);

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

double WaveformDisplay::getZoomFactor() const noexcept
{
    const auto span = std::max (kMinViewSpan, viewEndNorm - viewStartNorm);
    return 1.0 / span;
}

void WaveformDisplay::clampViewport() noexcept
{
    auto span = std::clamp (viewEndNorm - viewStartNorm, kMinViewSpan, 1.0);
    viewStartNorm = std::clamp (viewStartNorm, 0.0, 1.0 - span);
    viewEndNorm = viewStartNorm + span;
}

void WaveformDisplay::applyZoomAround (double anchorNorm, double factor)
{
    if (audioData.getNumSamples() <= 0 || isShowingRecording)
        return;

    const auto oldSpan = std::max (kMinViewSpan, viewEndNorm - viewStartNorm);
    const auto newSpan = std::clamp (oldSpan * factor, kMinViewSpan, 1.0);
    const auto clampedAnchor = std::clamp (anchorNorm, 0.0, 1.0);
    const auto relPos = (clampedAnchor - viewStartNorm) / oldSpan;

    viewStartNorm = clampedAnchor - relPos * newSpan;
    viewEndNorm = viewStartNorm + newSpan;
    clampViewport();
    rebuildPeaks();
    repaint();
}

void WaveformDisplay::zoomIn()
{
    const auto center = 0.5 * (inMarker + outMarker);
    const auto anchor = (center >= viewStartNorm && center <= viewEndNorm)
        ? center
        : 0.5 * (viewStartNorm + viewEndNorm);
    applyZoomAround (anchor, 0.6);
}

void WaveformDisplay::zoomOut()
{
    applyZoomAround (0.5 * (viewStartNorm + viewEndNorm), 1.65);
}

void WaveformDisplay::resetZoom()
{
    viewStartNorm = 0.0;
    viewEndNorm = 1.0;
    rebuildPeaks();
    repaint();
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
    const auto span = std::max (kMinViewSpan, viewEndNorm - viewStartNorm);
    const auto t = (norm - viewStartNorm) / span;
    return area.getX() + static_cast<float> (t) * area.getWidth();
}

double WaveformDisplay::xToNorm (float x) const noexcept
{
    const auto area = getWaveformArea();
    if (area.getWidth() <= 0.0f)
        return 0.0;

    const auto rel = std::clamp (static_cast<double> ((x - area.getX()) / area.getWidth()), 0.0, 1.0);
    return std::clamp (viewStartNorm + rel * (viewEndNorm - viewStartNorm), 0.0, 1.0);
}

double WaveformDisplay::getMinMarkerGap() const noexcept
{
    const auto totalSec = getTotalSeconds();
    if (totalSec <= 0.0)
        return 0.01;

    return std::clamp (std::max (0.002, 0.02 / totalSec), 0.002, 0.5);
}

WaveformDisplay::DragTarget WaveformDisplay::hitTestMarker (juce::Point<float> pos) const noexcept
{
    if (audioData.getNumSamples() <= 0 || isShowingRecording)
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

    const auto viewStartSample = std::clamp (static_cast<int> (std::floor (viewStartNorm * numSamples)), 0, numSamples - 1);
    const auto viewEndSample = std::clamp (static_cast<int> (std::ceil (viewEndNorm * numSamples)), viewStartSample + 1, numSamples);
    const auto visibleSamples = viewEndSample - viewStartSample;

    for (int x = 0; x < widthPx; ++x)
    {
        const auto start = viewStartSample + static_cast<int> ((static_cast<double> (x) / widthPx) * visibleSamples);
        const auto end = std::min (viewEndSample,
                                   std::max (start + 1,
                                             viewStartSample + static_cast<int> ((static_cast<double> (x + 1) / widthPx) * visibleSamples)));

        const auto clampedStart = std::clamp (start, 0, numSamples - 1);
        float minL = left[clampedStart];
        float maxL = left[clampedStart];
        float minR = right[clampedStart];
        float maxR = right[clampedStart];

        for (int i = clampedStart + 1; i < end; ++i)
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
    if (x < waveArea.getX() - 2.0f || x > waveArea.getRight() + 2.0f)
        return;

    g.setColour (colour);
    g.drawVerticalLine (static_cast<int> (std::round (x)), waveArea.getY(), waveArea.getBottom());

    constexpr float pillW = 34.0f;
    constexpr float pillH = 16.0f;
    auto pillX = alignLeft ? x - 2.0f : x - pillW + 2.0f;
    pillX = std::clamp (pillX, 2.0f, static_cast<float> (getWidth()) - pillW - 2.0f);

    const juce::Rectangle<float> pill (pillX, 3.0f, pillW, pillH);
    g.setColour (colour);
    g.fillRoundedRectangle (pill, 4.0f);

    g.setColour (juce::Colour (0xff0e1116));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (label, pill, juce::Justification::centred, false);
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff12161d));
    g.fillRoundedRectangle (bounds, 9.0f);

    g.setColour (isShowingRecording ? juce::Colour (0xffef4444) : juce::Colour (0xff263042));
    g.drawRoundedRectangle (bounds.reduced (0.75f), 9.0f, isShowingRecording ? 1.6f : 1.2f);

    const auto waveArea = getWaveformArea();

    if (audioData.getNumSamples() <= 0)
    {
        g.setColour (juce::Colour (0xff8a99ad));
        g.setFont (juce::FontOptions (12.5f, juce::Font::plain));
        const auto msg = isShowingRecording
            ? "Recording... play your vocal phrase in FL Studio, then click STOP"
            : "Play FL Studio, click REC to record, then drag on the waveform to select";
        g.drawText (msg, waveArea, juce::Justification::centred, true);
        return;
    }

    if (cachedWidth != static_cast<int> (std::ceil (waveArea.getWidth())))
        const_cast<WaveformDisplay*> (this)->rebuildPeaks();

    const auto laneGap = 6.0f;
    const auto laneHeight = (waveArea.getHeight() - laneGap) * 0.5f;
    const auto laneL = waveArea.withHeight (laneHeight);
    const auto laneR = waveArea.withTrimmedTop (laneHeight + laneGap);

    g.setColour (juce::Colour (0xff171c25));
    g.fillRoundedRectangle (laneL, 5.0f);
    g.fillRoundedRectangle (laneR, 5.0f);

    const auto colL = isShowingRecording ? juce::Colour (0xfff87171) : juce::Colour (0xff67c7f9);
    const auto colR = isShowingRecording ? juce::Colour (0xffef4444) : juce::Colour (0xff58b4e8);
    drawChannelWaveform (g, laneL, minPeaksL, maxPeaksL, colL);
    drawChannelWaveform (g, laneR, minPeaksR, maxPeaksR, colR);

    g.setColour (juce::Colour (0x88b0bfd1));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText ("L", laneL.reduced (5.0f, 3.0f), juce::Justification::topLeft, false);
    g.drawText ("R", laneR.reduced (5.0f, 3.0f), juce::Justification::topLeft, false);

    if (isShowingRecording)
    {
        g.setColour (juce::Colour (0xffef4444));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("RECORDING LIVE", bounds.withHeight (20.0f).reduced (10.0f, 2.0f),
                    juce::Justification::centredLeft, false);
        return;
    }

    // Selection highlight & dimmed outside regions
    const auto rawInX = normToX (inMarker);
    const auto rawOutX = normToX (outMarker);
    const auto inX = std::clamp (rawInX, waveArea.getX(), waveArea.getRight());
    const auto outX = std::clamp (rawOutX, waveArea.getX(), waveArea.getRight());

    g.setColour (juce::Colour (0xaa0b0e13));
    if (inX > waveArea.getX())
        g.fillRect (waveArea.getX(), waveArea.getY(), inX - waveArea.getX(), waveArea.getHeight());
    if (outX < waveArea.getRight())
        g.fillRect (outX, waveArea.getY(), waveArea.getRight() - outX, waveArea.getHeight());

    if (outX > inX)
    {
        g.setColour (juce::Colour (0x2034d399));
        g.fillRect (inX, waveArea.getY(), outX - inX, waveArea.getHeight());
    }

    drawMarker (g, waveArea, rawInX, "IN", juce::Colour (0xff34d399), true);
    drawMarker (g, waveArea, rawOutX, "OUT", juce::Colour (0xfff59e0b), false);

    if (playheadNorm >= 0.0 && playheadNorm <= 1.0)
    {
        const auto phX = normToX (playheadNorm);
        if (phX >= waveArea.getX() && phX <= waveArea.getRight())
        {
            g.setColour (juce::Colour (0x4438bdf8));
            g.drawLine (phX, waveArea.getY(), phX, waveArea.getBottom(), 5.0f);
            g.setColour (juce::Colour (0xfff8fafc));
            g.drawLine (phX, waveArea.getY(), phX, waveArea.getBottom(), 1.5f);
        }
    }

    if (getZoomFactor() > 1.05)
    {
        g.setColour (juce::Colour (0x99cbd5e1));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (juce::String (getZoomFactor(), 1) + "x (Right/Shift-drag to pan)",
                    bounds.withHeight (20.0f).reduced (10.0f, 2.0f),
                    juce::Justification::centredRight, false);

        const auto barY = bounds.getBottom() - 5.0f;
        const auto barX = waveArea.getX() + static_cast<float> (viewStartNorm) * waveArea.getWidth();
        const auto barW = std::max (14.0f, static_cast<float> (viewEndNorm - viewStartNorm) * waveArea.getWidth());
        g.setColour (juce::Colour (0x6664748b));
        g.fillRoundedRectangle (waveArea.getX(), barY, waveArea.getWidth(), 3.0f, 1.5f);
        g.setColour (juce::Colour (0xcc60a5fa));
        g.fillRoundedRectangle (barX, barY, barW, 3.0f, 1.5f);
    }
}

void WaveformDisplay::resized()
{
    rebuildPeaks();
}

void WaveformDisplay::mouseMove (const juce::MouseEvent& event)
{
    if (audioData.getNumSamples() <= 0 || isShowingRecording)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }

    const auto target = hitTestMarker (event.position);
    if (target != DragTarget::None)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (event.mods.isShiftDown() && getZoomFactor() > 1.05)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void WaveformDisplay::mouseDown (const juce::MouseEvent& event)
{
    if (audioData.getNumSamples() <= 0 || isShowingRecording)
        return;

    const bool wantsPan = (event.mods.isRightButtonDown()
                           || event.mods.isMiddleButtonDown()
                           || event.mods.isShiftDown())
                          && getZoomFactor() > 1.05;

    if (wantsPan)
    {
        activeDrag = DragTarget::PanView;
        panStartViewStart = viewStartNorm;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }

    activeDrag = hitTestMarker (event.position);
    if (activeDrag != DragTarget::None)
    {
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        return;
    }

    // Click-and-drag directly on the waveform to select a region!
    activeDrag = DragTarget::SelectRegion;
    selectAnchorNorm = xToNorm (event.position.x);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void WaveformDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (activeDrag == DragTarget::None || isShowingRecording)
        return;

    if (activeDrag == DragTarget::PanView)
    {
        const auto area = getWaveformArea();
        if (area.getWidth() <= 0.0f)
            return;

        const auto span = viewEndNorm - viewStartNorm;
        const auto deltaPx = event.position.x - event.mouseDownPosition.x;
        const auto deltaNorm = -(static_cast<double> (deltaPx) / static_cast<double> (area.getWidth())) * span;

        viewStartNorm = panStartViewStart + deltaNorm;
        viewEndNorm = viewStartNorm + span;
        clampViewport();
        rebuildPeaks();
        repaint();
        return;
    }

    const auto norm = xToNorm (event.position.x);
    const auto minGap = getMinMarkerGap();

    if (activeDrag == DragTarget::SelectRegion)
    {
        if (std::abs (event.position.x - event.mouseDownPosition.x) < 3.0f)
            return;

        const auto lo = std::min (selectAnchorNorm, norm);
        const auto hi = std::max (selectAnchorNorm, norm);
        inMarker = std::clamp (lo, 0.0, 1.0 - minGap);
        outMarker = std::clamp (std::max (hi, inMarker + minGap), inMarker + minGap, 1.0);
    }
    else if (activeDrag == DragTarget::InMarker)
    {
        inMarker = std::clamp (norm, 0.0, outMarker - minGap);
    }
    else if (activeDrag == DragTarget::OutMarker)
    {
        outMarker = std::clamp (norm, inMarker + minGap, 1.0);
    }

    repaint();

    if (onMarkersChanged != nullptr)
        onMarkersChanged (inMarker, outMarker);
}

void WaveformDisplay::mouseUp (const juce::MouseEvent& event)
{
    juce::ignoreUnused (event);
    activeDrag = DragTarget::None;
    mouseMove (event);
}

void WaveformDisplay::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (audioData.getNumSamples() <= 0 || isShowingRecording || std::abs (wheel.deltaY) < 0.001f)
        return;

    const auto anchor = xToNorm (event.position.x);
    const auto factor = wheel.deltaY > 0.0f ? 0.78 : 1.28;
    applyZoomAround (anchor, factor);
}

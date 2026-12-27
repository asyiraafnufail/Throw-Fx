#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>

/**
 * Clean, minimal, dark HiDPI vector LookAndFeel designed specifically for ThrowFX.
 */
class ThrowFXLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ThrowFXLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff191f2a));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe6edf5));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2b7fff));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffd5deea));
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool isMouseOverButton,
                               bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const auto cornerSize = std::min (7.0f, bounds.getHeight() * 0.35f);

        auto base = backgroundColour;
        if (! button.isEnabled())
            base = juce::Colour (0xff222834);
        else if (isButtonDown)
            base = base.darker (0.18f);
        else if (isMouseOverButton)
            base = base.brighter (0.12f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, cornerSize);

        const auto border = button.isEnabled()
            ? base.brighter (isMouseOverButton ? 0.32f : 0.16f).withAlpha (0.6f)
            : juce::Colour (0xff2f3848);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, cornerSize, 1.0f);
    }

    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool isMouseOverButton,
                           bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const auto isOn = button.getToggleState();
        const auto accent = button.findColour (juce::ToggleButton::textColourId);
        const auto corner = std::min (bounds.getHeight() * 0.45f, 7.0f);

        juce::Colour bg = isOn ? accent.withAlpha (0.20f) : juce::Colour (0xff171c25);
        if (! button.isEnabled())
            bg = juce::Colour (0xff141820);
        else if (isButtonDown)
            bg = bg.darker (0.15f);
        else if (isMouseOverButton)
            bg = bg.brighter (0.14f);

        g.setColour (bg);
        g.fillRoundedRectangle (bounds, corner);

        const auto border = isOn
            ? accent.withAlpha (button.isEnabled() ? 0.85f : 0.35f)
            : juce::Colour (0xff2f3848);
        g.setColour (border);
        g.drawRoundedRectangle (bounds, corner, 1.0f);

        const auto textColour = isOn
            ? accent.brighter (0.2f)
            : juce::Colour (0xff94a3b8);
        g.setColour (button.isEnabled() ? textColour : textColour.withAlpha (0.4f));
        g.setFont (juce::FontOptions (10.5f, isOn ? juce::Font::bold : juce::Font::plain));
        g.drawText (button.getButtonText(), bounds, juce::Justification::centred, false);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto radius = std::max (8.0f, std::min (static_cast<float> (width), static_cast<float> (height)) * 0.5f - 4.0f);
        const auto cx = static_cast<float> (x) + static_cast<float> (width) * 0.5f;
        const auto cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const auto angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        const auto enabled = slider.isEnabled();
        const auto trackCol = juce::Colour (0xff2a3342);
        const auto fillCol = enabled ? slider.findColour (juce::Slider::rotarySliderFillColourId)
                                     : juce::Colour (0xff475569);

        // Subtle dark dial body
        g.setColour (juce::Colour (0xff151a23));
        g.fillEllipse (cx - radius + 2.0f, cy - radius + 2.0f, (radius - 2.0f) * 2.0f, (radius - 2.0f) * 2.0f);

        // Background arc
        juce::Path bgArc;
        bgArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (trackCol);
        g.strokePath (bgArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value arc
        if (sliderPosProportional > 0.001f)
        {
            juce::Path valArc;
            valArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour (fillCol);
            g.strokePath (valArc, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Indicator line
        const auto innerR = radius * 0.35f;
        const auto outerR = radius - 3.5f;
        const auto sinA = std::sin (angle);
        const auto cosA = std::cos (angle);

        g.setColour (enabled ? juce::Colour (0xfff1f5f9) : juce::Colour (0xff64748b));
        g.drawLine (cx + sinA * innerR, cy - cosA * innerR,
                    cx + sinA * outerR, cy - cosA * outerR,
                    2.0f);
    }

    void drawComboBox (juce::Graphics& g,
                       int width, int height,
                       bool isButtonDown,
                       int, int, int, int,
                       juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
                                                    static_cast<float> (width) - 1.0f,
                                                    static_cast<float> (height) - 1.0f);
        auto bg = juce::Colour (0xff151a23);
        if (isButtonDown)
            bg = bg.brighter (0.08f);

        g.setColour (bg);
        g.fillRoundedRectangle (bounds, 6.0f);

        g.setColour (box.isEnabled() ? juce::Colour (0xff313b4d) : juce::Colour (0xff232a36));
        g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

        const auto arrowX = static_cast<float> (width) - 14.0f;
        const auto arrowY = static_cast<float> (height) * 0.5f;
        juce::Path chevron;
        chevron.startNewSubPath (arrowX - 3.5f, arrowY - 2.0f);
        chevron.lineTo (arrowX, arrowY + 2.0f);
        chevron.lineTo (arrowX + 3.5f, arrowY - 2.0f);

        g.setColour (box.isEnabled() ? juce::Colour (0xff94a3b8) : juce::Colour (0xff475569));
        g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float, float,
                           juce::Slider::SliderStyle,
                           juce::Slider& slider) override
    {
        const auto trackH = 4.0f;
        const auto cy = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const auto xStart = static_cast<float> (x) + 4.0f;
        const auto xEnd = static_cast<float> (x + width) - 4.0f;
        const auto clampedPos = std::clamp (sliderPos, xStart, xEnd);

        const auto enabled = slider.isEnabled();
        g.setColour (juce::Colour (0xff2a3342));
        g.fillRoundedRectangle (xStart, cy - trackH * 0.5f, std::max (0.0f, xEnd - xStart), trackH, 2.0f);

        g.setColour (enabled ? slider.findColour (juce::Slider::trackColourId) : juce::Colour (0xff475569));
        g.fillRoundedRectangle (xStart, cy - trackH * 0.5f, std::max (0.0f, clampedPos - xStart), trackH, 2.0f);

        constexpr float thumbR = 5.5f;
        g.setColour (enabled ? juce::Colour (0xfff1f5f9) : juce::Colour (0xff64748b));
        g.fillEllipse (clampedPos - thumbR, cy - thumbR, thumbR * 2.0f, thumbR * 2.0f);
    }
};

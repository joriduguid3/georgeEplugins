#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Shapers/ShaperTypes.h"

/**
    Colours and the custom LookAndFeel for the whole UI.

    JUCE draws every built-in widget (sliders, buttons, menus) through a
    LookAndFeel object. By overriding a few draw methods we restyle all of
    them at once, without touching the widgets themselves.
*/
namespace Theme
{
    inline const juce::Colour background   { 0xff121419 };
    inline const juce::Colour panel        { 0xff1b1e25 };
    inline const juce::Colour panelLight   { 0xff252933 };
    inline const juce::Colour outline      { 0xff313643 };
    inline const juce::Colour text         { 0xffe6e8ee };
    inline const juce::Colour textDim      { 0xff8a90a0 };

    /** Each Shaper gets its own accent colour, used for its curve and knobs. */
    inline juce::Colour accentFor (ShaperType t)
    {
        static const juce::uint32 colours[numShaperTypes] = {
            0xff4fc3f7, // volume  - sky blue
            0xffffb74d, // time    - orange
            0xffba68c8, // pitch   - purple
            0xff81c784, // filter  - green
            0xffe57373, // drive   - red
            0xfff06292, // crush   - pink
            0xff4dd0e1, // liquid  - cyan
            0xff9575cd, // reverb  - violet
            0xffbdbdbd, // noise   - grey
            0xfffff176, // pan     - yellow
            0xffaed581, // width   - lime
        };
        return juce::Colour (colours[toIndex (t)]);
    }
}

class ShaperFauxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ShaperFauxLookAndFeel()
    {
        using namespace Theme;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::rotarySliderOutlineColourId, outline);
        setColour (juce::TextButton::buttonColourId, panelLight);
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4fc3f7));
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, background);
        setColour (juce::ComboBox::backgroundColourId, panelLight);
        setColour (juce::ComboBox::outlineColourId, outline);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelLight);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedTextColourId, text);
    }

    /** A flat arc-style knob. The accent colour comes from the slider's
        rotarySliderFillColourId, so each Shaper's knobs match its colour. */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax (2.5f, radius * 0.16f);
        const float arcRadius = radius - lineW * 0.5f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (Theme::outline);
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Pointer dot
        const auto dot = centre.getPointOnCircumference (arcRadius - lineW * 1.6f, angle);
        g.setColour (Theme::text);
        g.fillEllipse (juce::Rectangle<float> (lineW, lineW).withCentre (dot));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return juce::FontOptions (juce::jmin (14.0f, (float) buttonHeight * 0.55f));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f); }
    juce::Font getLabelFont (juce::Label& l) override     { return l.getFont(); }
};

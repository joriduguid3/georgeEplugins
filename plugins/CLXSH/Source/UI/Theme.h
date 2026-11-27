#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    CLXSH's look: the same dark, flat style as ShaperFaux (charcoal panels,
    thin arc knobs with a pointer dot, small grey captions), with two
    accents of its own:

      teal   = CLXSH's processing: the reduction, knob arcs, Learn
      amber  = the sidechain: its spectrum and status

    JUCE draws its built-in widgets through a LookAndFeel object, so
    overriding a few draw methods restyles every knob, button and menu at once.
*/
namespace Theme
{
    inline const juce::Colour background   { 0xff121419 };
    inline const juce::Colour panel        { 0xff1b1e25 };
    inline const juce::Colour panelLight   { 0xff252933 };
    inline const juce::Colour outline      { 0xff313643 };
    inline const juce::Colour text         { 0xffe6e8ee };
    inline const juce::Colour textDim      { 0xff8a90a0 };

    inline const juce::Colour accent       { 0xff35d0ba };   // teal: reduction, CLXSH controls
    inline const juce::Colour sidechain    { 0xffffb74d };   // amber: the sidechain
    inline const juce::Colour mainSignal   { 0xff6b7386 };   // grey-blue: the main signal
    inline const juce::Colour warning      { 0xffe57373 };

    /** One tint per band region on the display (Low .. High). */
    inline juce::Colour bandTint (int band)
    {
        static const juce::uint32 tints[] = { 0xff4fc3f7, 0xff81c784, 0xffba68c8, 0xfffff176 };
        return juce::Colour (tints[(size_t) juce::jlimit (0, 3, band)]);
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }
}

class ClxshLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ClxshLookAndFeel()
    {
        using namespace Theme;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxBackgroundColourId, background);
        setColour (juce::Slider::textBoxOutlineColourId, outline);
        setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
        setColour (juce::Slider::rotarySliderFillColourId, accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, outline);
        setColour (juce::TextEditor::backgroundColourId, background);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, outline);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::CaretComponent::caretColourId, accent);
        setColour (juce::TextButton::buttonColourId, panelLight);
        setColour (juce::TextButton::buttonOnColourId, accent);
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
        setColour (juce::PopupMenu::headerTextColourId, textDim);
        setColour (juce::TooltipWindow::backgroundColourId, panel);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, outline);
        setColour (juce::AlertWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, outline);
    }

    /** A flat arc-style knob (as in ShaperFaux). The arc colour comes from
        the slider's rotarySliderFillColourId. Bipolar knobs (Balance) draw
        their arc from the centre. */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float lineW = juce::jmax (2.5f, radius * 0.16f);
        const float arcRadius = radius - lineW * 0.5f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (Theme::outline.withMultipliedAlpha (alpha));
        g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const bool bipolar = slider.getProperties().getWithDefault ("bipolar", false);
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha));
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Pointer dot
        const auto dot = centre.getPointOnCircumference (arcRadius - lineW * 1.6f, angle);
        g.setColour (Theme::text.withMultipliedAlpha (alpha));
        g.fillEllipse (juce::Rectangle<float> (lineW, lineW).withCentre (dot));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down) override
    {
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : colour;
        if (over || down)
            c = c.brighter (down ? 0.2f : 0.08f);
        if (! b.isEnabled())
            c = c.withMultipliedAlpha (0.5f);
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (c);
        g.fillRoundedRectangle (r, 4.0f);
        if (! b.getToggleState())
        {
            g.setColour (Theme::outline);
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return Theme::font (juce::jmin (14.0f, (float) buttonHeight * 0.55f));
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (slider);
        l->setFont (Theme::font (13.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Theme::font (14.0f); }
    juce::Font getPopupMenuFont() override               { return Theme::font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override     { return l.getFont(); }
};

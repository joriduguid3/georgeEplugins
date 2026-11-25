#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Smooth's look: slate / periwinkle blues with pink accents, black knobs
    with a white (main controls) or pink (band controls) value ring, and dark
    value boxes under each control.

    JUCE draws its built-in widgets through a LookAndFeel object, so
    overriding a few draw methods restyles every knob, box and menu at once.
*/
namespace Theme
{
    inline const juce::Colour sideTop      { 0xff3d4b74 };
    inline const juce::Colour sideBottom   { 0xff34416a };
    inline const juce::Colour bandColumn   { 0xff4a5a89 };
    inline const juce::Colour bandSection  { 0xff56679b };
    inline const juce::Colour graphTop     { 0xff4b5b8e };
    inline const juce::Colour graphMiddle  { 0xff7182ba };
    inline const juce::Colour graphDark    { 0xff1d2338 };
    inline const juce::Colour graphDarkLow { 0xff252c47 };
    inline const juce::Colour hintBar      { 0xff46558a };
    inline const juce::Colour valueBox     { 0xff1c2236 };
    inline const juce::Colour knobBody     { 0xff0e1018 };
    inline const juce::Colour ringTrack    { 0xff7e8ab8 };
    inline const juce::Colour text         { 0xffffffff };
    inline const juce::Colour textDim      { 0xffb9c3e6 };
    inline const juce::Colour pink         { 0xfff59be0 };
    inline const juce::Colour pinkLine     { 0xffcf7fd6 };
    inline const juce::Colour curve        { 0xffffffff };
    inline const juce::Colour panel        { 0xf02f3a5e };   // advanced drawer / browser

    /** One colour per depth-curve band (node colours on the graph). */
    inline juce::Colour bandColour (int index)
    {
        static const juce::uint32 colours[] = { 0xff0f1526, 0xff7ef5dc, 0xffffe44d, 0xffff9be6,
                                                0xffb199ff, 0xffe2f0ff, 0xffffb36b, 0xff8be08b };
        return juce::Colour (colours[(size_t) index % 8]);
    }

    inline juce::Font font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }
}

class SmoothLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SmoothLookAndFeel()
    {
        using namespace Theme;
        setColour (juce::ResizableWindow::backgroundColourId, sideBottom);
        setColour (juce::Label::textColourId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxBackgroundColourId, valueBox);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, pink.withAlpha (0.4f));
        setColour (juce::Slider::rotarySliderFillColourId, text);
        setColour (juce::Slider::rotarySliderOutlineColourId, ringTrack);
        setColour (juce::TextEditor::backgroundColourId, valueBox);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, pink.withAlpha (0.6f));
        setColour (juce::CaretComponent::caretColourId, pink);
        setColour (juce::TextButton::buttonColourId, valueBox.withAlpha (0.6f));
        setColour (juce::TextButton::buttonOnColourId, pink);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, valueBox);
        setColour (juce::ComboBox::backgroundColourId, valueBox);
        setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff27304f));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, bandSection);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::ScrollBar::thumbColourId, ringTrack);
        setColour (juce::TooltipWindow::backgroundColourId, valueBox);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, ringTrack);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff27304f));
        setColour (juce::AlertWindow::textColourId, text);
    }

    /** Black knob body with a value ring around it. The ring colour comes from
        the slider's rotarySliderFillColourId (white or pink). */
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float ringW = juce::jmax (2.5f, radius * 0.09f);
        const float ringR = radius - ringW * 0.5f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
        g.setColour (Theme::ringTrack.withAlpha (0.55f * alpha));
        g.strokePath (track, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        juce::Path value;
        value.addCentredArc (centre.x, centre.y, ringR, ringR, 0.0f, startAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha));
        g.strokePath (value, juce::PathStrokeType (ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

        const float bodyR = radius - ringW * 1.9f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));   // soft shadow
        g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre.translated (0.0f, bodyR * 0.06f)));
        g.setColour (Theme::knobBody.withMultipliedAlpha (alpha));
        g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));
    }

    /** Number boxes (mix, trim, ...) are vertical "linear bar" sliders: drag
        up/down or double-click to type. Draw just the dark box. */
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float, float, float,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearBarVertical || style == juce::Slider::LinearBar)
        {
            g.setColour (Theme::valueBox);
            g.fillRoundedRectangle (juce::Rectangle<int> (x, y, width, height).toFloat(), 3.0f);
            return;
        }
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, 0, 0, 0, style, slider);
    }

    juce::Label* createSliderTextBox (juce::Slider& slider) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (slider);
        l->setFont (Theme::font (15.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& ed) override
    {
        g.setColour (ed.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (juce::Rectangle<int> (w, h).toFloat(), 3.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down) override
    {
        auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : colour;
        if (over || down)
            c = c.brighter (down ? 0.25f : 0.12f);
        g.setColour (c);
        g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), 3.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return Theme::font (juce::jmin (14.0f, (float) buttonHeight * 0.6f));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return Theme::font (13.0f); }
    juce::Font getPopupMenuFont() override               { return Theme::font (14.0f); }
    juce::Font getLabelFont (juce::Label& l) override     { return l.getFont(); }
};

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

/**
    The small set of controls Smooth's window is built from. Each one is
    bound to a parameter through a JUCE "attachment", which keeps widget and
    parameter in sync both ways (moving the control changes the parameter;
    automation/presets/undo move the control).

      Knob        label, black knob with value ring, value box below
      NumberBox   label + a dark box you drag up/down (mix, trim)
      DotToggle   "( ) delta" style radio dot or "(•) enable" dot
      PowerButton the sidechain on/off symbol
      ChoiceBox   label + drop-down for choice parameters

    Every control also carries a short help text. The hint bar at the top of
    the graph shows it (with the live value) when the mouse is over the control.
*/
namespace Hint
{
    inline const juce::Identifier name { "hintName" }, help { "hintHelp" }, param { "hintParam" };

    inline void set (juce::Component& c, const juce::String& hintName, const juce::String& helpText,
                     const juce::String& paramId = {})
    {
        c.getProperties().set (name, hintName);
        c.getProperties().set (help, helpText);
        c.getProperties().set (param, paramId);
        // The same text doubles as the tooltip (shown if tooltips are switched on).
        if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (&c))
            tip->setTooltip (helpText);
    }
}

/** Shows "<value> <unit>" in a slider's text box, using the parameter's own
    formatting (e.g. "2k0 Hz", "4.8 dB"). Must be set after the attachment. */
inline void addUnitToSlider (juce::Slider& slider, juce::RangedAudioParameter& param, bool showUnit)
{
    auto base = slider.textFromValueFunction;
    const auto unit = showUnit ? param.getLabel() : juce::String();
    slider.textFromValueFunction = [base, unit] (double v)
    {
        const auto t = base ? base (v) : juce::String (v, 1);
        return unit.isEmpty() ? t : t + " " + unit;
    };
    auto baseParse = slider.valueFromTextFunction;
    slider.valueFromTextFunction = [baseParse, unit] (const juce::String& text)
    {
        const auto t = unit.isEmpty() ? text : text.upToFirstOccurrenceOf (" " + unit, false, true).trim();
        return baseParse ? baseParse (t) : t.getDoubleValue();
    };
    slider.updateText();
}

//==============================================================================
class Knob : public juce::Component,
             public juce::SettableTooltipClient
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    Knob (const juce::String& labelText, juce::Colour ring,
          const juce::String& leftCaption = {}, const juce::String& rightCaption = {}, bool showUnit = true)
        : captions { leftCaption, rightCaption }, withUnit (showUnit)
    {
        label.setText (labelText, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Theme::font (19.0f));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setColour (juce::Slider::rotarySliderFillColourId, ring);
        slider.setRotaryParameters (juce::degreesToRadians (215.0f), juce::degreesToRadians (505.0f), true);
        slider.setVelocityBasedMode (false);
        slider.setMouseDragSensitivity (220);
        addAndMakeVisible (slider);

        // The value box is a second, knob-less view of the same parameter.
        box.setSliderStyle (juce::Slider::LinearBarVertical);
        box.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 0, 0);
        box.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (box);
    }

    /** Connects (or re-connects) this knob to a parameter. */
    void bind (APVTS& state, const juce::String& paramId, const juce::String& help)
    {
        attachment.reset();
        boxAttachment.reset();
        auto* param = state.getParameter (paramId);
        jassert (param != nullptr);
        attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
        boxAttachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, box);
        addUnitToSlider (box, *param, withUnit);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        Hint::set (*this, label.getText(), help, paramId);
        slider.setTooltip (help);
        box.setTooltip (help);
        setEnabled (true);
    }

    /** Smaller label and box, for the advanced drawer. */
    void setCompact()
    {
        compact = true;
        label.setFont (Theme::font (14.0f));
        label.setColour (juce::Label::textColourId, Theme::textDim);
        resized();
    }

    void unbind()
    {
        attachment.reset();
        boxAttachment.reset();
        box.textFromValueFunction = [] (double) { return juce::String ("-"); };
        box.updateText();
        Hint::set (*this, label.getText(), "select a band on the graph first");
        setEnabled (false);
    }


    void paint (juce::Graphics& g) override
    {
        if (captions[0].isEmpty())
            return;
        g.setFont (Theme::font (14.0f));
        g.setColour (Theme::textDim);
        g.drawText (captions[0], captionArea, juce::Justification::centredLeft);
        g.drawText (captions[1], captionArea, juce::Justification::centredRight);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (compact ? 18 : 26));
        auto boxArea = r.removeFromBottom (compact ? 24 : 30);
        box.setBounds (boxArea.withSizeKeepingCentre (juce::jmin (116, boxArea.getWidth() - 4), compact ? 22 : 28));
        if (captions[0].isNotEmpty())
            captionArea = r.removeFromBottom (20).withSizeKeepingCentre (juce::jmin (r.getWidth(), 124), 20);
        r.removeFromBottom (4);
        const int size = juce::jmin (r.getWidth(), r.getHeight());
        slider.setBounds (r.withSizeKeepingCentre (size, size));
    }

    juce::Slider slider, box;

private:
    juce::Label label;
    std::array<juce::String, 2> captions;
    juce::Rectangle<int> captionArea;
    bool withUnit = true, compact = false;
    std::unique_ptr<APVTS::SliderAttachment> attachment, boxAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Knob)
};

//==============================================================================
class NumberBox : public juce::Component
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    NumberBox (APVTS& state, const juce::String& paramId, const juce::String& labelText, const juce::String& help)
    {
        label.setText (labelText, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Theme::font (19.0f));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        box.setSliderStyle (juce::Slider::LinearBarVertical);
        box.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 0, 0);
        box.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, box);
        if (auto* p = state.getParameter (paramId))
        {
            addUnitToSlider (box, *p, true);
            box.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        }
        addAndMakeVisible (box);
        Hint::set (*this, labelText, help, paramId);
        box.setTooltip (help);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (26));
        box.setBounds (r.withSizeKeepingCentre (juce::jmin (108, r.getWidth() - 4), 28));
    }

private:
    juce::Label label;
    juce::Slider box;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
/** A round dot + text. Radio style ("( ) bypass" / "(•) delta") or the band
    column's filled "enable" dot. */
class DotToggle : public juce::Button
{
public:
    enum class Style { radio, filledDot };

    DotToggle (const juce::String& buttonText, Style s = Style::radio) : juce::Button (buttonText), style (s)
    {
        setClickingTogglesState (true);
    }

    void bind (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& help)
    {
        attachment.reset();
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, *this);
        Hint::set (*this, getButtonText(), help, paramId);
    }

    void unbind() { attachment.reset(); }

    void setFontSize (float size) { fontSize = size; repaint(); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat();
        const float d = juce::jmin (16.0f, r.getHeight() - 4.0f);
        auto dot = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + d * 0.5f + 4.0f, r.getCentreY() });
        const float alpha = isEnabled() ? 1.0f : 0.4f;

        if (style == Style::filledDot)
        {
            g.setColour ((getToggleState() ? Theme::pink : Theme::textDim.withAlpha (0.5f)).withMultipliedAlpha (alpha));
            g.fillEllipse (dot);
        }
        else
        {
            g.setColour (Theme::text.withAlpha (alpha));
            g.drawEllipse (dot.reduced (1.0f), 1.6f);
            if (getToggleState())
                g.fillEllipse (dot.reduced (d * 0.3f));
        }

        g.setColour ((over ? Theme::text : Theme::text.withAlpha (0.92f)).withMultipliedAlpha (alpha));
        g.setFont (Theme::font (fontSize));
        g.drawText (getButtonText(), r.withTrimmedLeft (d + 12.0f), juce::Justification::centredLeft);
    }

private:
    Style style;
    float fontSize = 19.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
class PowerButton : public juce::Button
{
public:
    PowerButton() : juce::Button ("power") { setClickingTogglesState (true); }

    void bind (juce::AudioProcessorValueTreeState& state, const juce::String& paramId)
    {
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, *this);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat();
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.8f;
        const auto c = r.getCentre();
        juce::Path p;
        p.addCentredArc (c.x, c.y + s * 0.05f, s * 0.38f, s * 0.38f, 0.0f,
                         juce::degreesToRadians (35.0f), juce::degreesToRadians (325.0f), true);
        p.startNewSubPath (c.x, c.y - s * 0.45f);
        p.lineTo (c.x, c.y - s * 0.05f);
        auto colour = getToggleState() ? Theme::pink : Theme::text.withAlpha (over ? 0.95f : 0.75f);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (s * 0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

//==============================================================================
class ChoiceBox : public juce::Component
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    ChoiceBox (APVTS& state, const juce::String& paramId, const juce::String& labelText, const juce::String& help)
    {
        label.setText (labelText, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Theme::font (15.0f));
        label.setColour (juce::Label::textColourId, Theme::textDim);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
            combo.addItemList (choice->choices, 1);   // items must exist before attaching
        else
            combo.addItemList ({ "Off", "On" }, 1);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, combo);
        addAndMakeVisible (combo);
        Hint::set (*this, labelText, help, paramId);
        combo.setTooltip (help);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (20));
        combo.setBounds (r.withSizeKeepingCentre (r.getWidth() - 6, 26));
    }

private:
    juce::Label label;
    juce::ComboBox combo;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

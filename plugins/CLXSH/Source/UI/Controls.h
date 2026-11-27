#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "../Parameters/ParamIDs.h"

/**
    The few controls CLXSH's window is built from. Each one is bound to a
    parameter through a JUCE "attachment", which keeps widget and parameter
    in sync both ways (moving the control changes the parameter; automation,
    presets and undo move the control).

      Knob          caption, arc knob, value box below (drag or type)
      ChoiceButtons one button per option of a choice parameter
                    (Dynamic | Steady, L/R | M/S)
      ToggleBox     an on/off parameter as a lit button (Delta, Bypass)

    Every control carries a tooltip with what it does.
*/

/** Shows "<value> <unit>" in a slider's text box, using the parameter's own
    formatting (e.g. "1k2 Hz", "6.0 dB"). Must be set after the attachment. */
inline void addUnitToSlider (juce::Slider& slider, juce::RangedAudioParameter& param)
{
    auto base = slider.textFromValueFunction;
    const auto unit = param.getLabel();
    slider.textFromValueFunction = [base, unit] (double v)
    {
        const auto t = base ? base (v) : juce::String (v, 1);
        return unit.isEmpty() ? t : t + " " + unit;
    };
    auto baseParse = slider.valueFromTextFunction;
    slider.valueFromTextFunction = [baseParse, unit] (const juce::String& text)
    {
        const auto t = unit.isEmpty() ? text : text.upToFirstOccurrenceOf (unit, false, true).trim();
        return baseParse ? baseParse (t) : t.getDoubleValue();
    };
    slider.updateText();
}

//==============================================================================
class Knob : public juce::Component
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    Knob (APVTS& state, const juce::String& paramId, const juce::String& caption, const juce::String& help,
          juce::Colour colour = Theme::accent)
    {
        auto* param = state.getParameter (paramId);
        jassert (param != nullptr);

        label.setText (caption, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (Theme::font (12.0f));
        label.setColour (juce::Label::textColourId, Theme::textDim);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
        slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
        slider.setMouseDragSensitivity (220);
        attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
        addUnitToSlider (slider, *param);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        slider.setTooltip (help);
        addAndMakeVisible (slider);
    }

    /** Draw the arc from the middle (for -100..+100 % controls). */
    void setBipolar() { slider.getProperties().set ("bipolar", true); }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (16));
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (r.getWidth(), 80), 18);
        slider.setBounds (r);
    }

    juce::Slider slider;
    juce::Label label;

private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

//==============================================================================
class ChoiceButtons : public juce::Component,
                      private juce::AudioProcessorValueTreeState::Listener,
                      private juce::AsyncUpdater
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    ChoiceButtons (APVTS& s, const juce::String& id, const juce::StringArray& helps = {})
        : state (s), paramId (id)
    {
        auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId));
        jassert (choice != nullptr);
        for (int i = 0; i < choice->choices.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (choice->choices[i]));
            b->setClickingTogglesState (false);
            b->setTooltip (helps[i]);
            b->onClick = [i, choice]
            {
                choice->beginChangeGesture();
                choice->setValueNotifyingHost (choice->convertTo0to1 ((float) i));
                choice->endChangeGesture();
            };
            addAndMakeVisible (b);
        }
        state.addParameterListener (paramId, this);
        update();
    }

    ~ChoiceButtons() override { state.removeParameterListener (paramId, this); }

    void resized() override
    {
        auto r = getLocalBounds();
        const int w = r.getWidth() / juce::jmax (1, buttons.size());
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (i == buttons.size() - 1 ? r : r.removeFromLeft (w).withTrimmedRight (3));
    }

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { update(); }

    void update()
    {
        const int selected = juce::roundToInt (state.getRawParameterValue (paramId)->load());
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == selected, juce::dontSendNotification);
    }

    APVTS& state;
    juce::String paramId;
    juce::OwnedArray<juce::TextButton> buttons;
};

//==============================================================================
class ToggleBox : public juce::TextButton
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    ToggleBox (APVTS& state, const juce::String& paramId, const juce::String& buttonText, const juce::String& help,
               juce::Colour onColour = Theme::accent)
        : juce::TextButton (buttonText)
    {
        setClickingTogglesState (true);
        setColour (juce::TextButton::buttonOnColourId, onColour);
        setTooltip (help);
        attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, *this);
    }

private:
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

//==============================================================================
/** A small grey section heading, e.g. "SOURCE". */
inline void drawSectionTitle (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (11.0f, true));
    g.drawText (title, area, juce::Justification::centredLeft);
}

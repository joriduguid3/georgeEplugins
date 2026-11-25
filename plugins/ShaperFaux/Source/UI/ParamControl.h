#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

/**
    One on-screen control for one parameter, picked automatically:

        AudioParameterBool   -> toggle button
        AudioParameterChoice -> drop-down menu
        AudioParameterFloat  -> rotary knob with a value read-out

    It uses JUCE's "attachments", which keep the widget and the parameter in
    sync in both directions (moving the knob changes the parameter; host
    automation moves the knob) and handle undo/automation gestures.
*/
class ParamControl : public juce::Component
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    ParamControl (APVTS& state, const juce::String& paramId, juce::Colour accent)
    {
        auto* param = state.getParameter (paramId);
        jassert (param != nullptr);   // unknown parameter ID

        label.setText (param->getName (24), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (12.0f));
        label.setColour (juce::Label::textColourId, Theme::textDim);
        label.setInterceptsMouseClicks (false, false);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            kind = Kind::choice;
            combo.addItemList (choice->choices, 1);   // items must exist before attaching
            comboAttachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, combo);
            addAndMakeVisible (combo);
            addAndMakeVisible (label);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            kind = Kind::toggle;
            button.setButtonText (param->getName (24));
            button.setClickingTogglesState (true);
            button.setColour (juce::TextButton::buttonOnColourId, accent);
            buttonAttachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, button);
            addAndMakeVisible (button);
        }
        else
        {
            kind = Kind::knob;
            slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
            slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
            sliderAttachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
            addAndMakeVisible (slider);
            addAndMakeVisible (label);
        }
    }

    static constexpr int preferredWidth = 76;
    static constexpr int preferredHeight = 84;

    void resized() override
    {
        auto r = getLocalBounds();
        switch (kind)
        {
            case Kind::knob:
                label.setBounds (r.removeFromTop (16));
                slider.setBounds (r);
                break;
            case Kind::choice:
                label.setBounds (r.removeFromTop (16));
                combo.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, 24).withY (r.getY() + 10));
                break;
            case Kind::toggle:
                button.setBounds (r.withSizeKeepingCentre (r.getWidth() - 4, 26).withY (r.getY() + 26));
                break;
        }
    }

private:
    enum class Kind { knob, choice, toggle };
    Kind kind = Kind::knob;

    juce::Label label;
    juce::Slider slider;
    juce::ComboBox combo;
    juce::TextButton button;

    std::unique_ptr<APVTS::SliderAttachment> sliderAttachment;
    std::unique_ptr<APVTS::ComboBoxAttachment> comboAttachment;
    std::unique_ptr<APVTS::ButtonAttachment> buttonAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamControl)
};

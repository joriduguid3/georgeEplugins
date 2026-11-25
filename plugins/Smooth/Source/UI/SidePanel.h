#pragma once

#include "Controls.h"
#include "../Parameters/ParamIDs.h"

/**
    Left column: plugin name and version, then the three main controls,
    Depth (big), Detail (broad .. fine) and Attack (fast .. slow).
*/
class SidePanel : public juce::Component
{
public:
    explicit SidePanel (juce::AudioProcessorValueTreeState& apvts)
    {
        depth.bind (apvts, ParamIDs::depth, "overall amount of resonance suppression");
        detail.bind (apvts, ParamIDs::detail, "width of the cuts: broad build-ups (low) .. narrow, surgical notches (high)");
        attack.bind (apvts, ParamIDs::attack, "how fast cuts react: slower lets more transient through");
        for (auto* k : { &depth, &detail, &attack })
            addAndMakeVisible (k);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (Theme::sideTop, 0.0f, 0.0f, Theme::sideBottom, 0.0f, r.getBottom(), false));
        g.fillRect (r);

        g.setColour (Theme::text);
        g.setFont (Theme::font (52.0f, true).withExtraKerningFactor (-0.02f));
        g.drawText ("smooth", juce::Rectangle<float> (0.0f, 14.0f, r.getWidth(), 58.0f), juce::Justification::centred);
        g.setFont (Theme::font (14.0f));
        g.setColour (Theme::textDim);
        g.drawText ("version " + juce::String (JucePlugin_VersionString),
                    juce::Rectangle<float> (30.0f, 72.0f, r.getWidth() - 30.0f, 20.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 0);
        r.removeFromTop (110);
        const int h = r.getHeight();
        depth.setBounds (r.removeFromTop (h * 44 / 100));
        detail.setBounds (r.removeFromTop (h * 28 / 100).reduced (34, 6));
        attack.setBounds (r.reduced (34, 6));
    }

private:
    Knob depth  { "depth",  Theme::text, {}, {}, false };
    Knob detail { "detail", Theme::text, "broad", "fine", false };
    Knob attack { "attack", Theme::text, "fast", "slow", false };
};

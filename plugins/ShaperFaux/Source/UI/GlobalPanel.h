#pragma once

#include "ParamControl.h"
#include "Scope.h"
#include "../PluginProcessor.h"

/**
    Bottom strip with the plugin-wide settings:
      Input, Mix, Output | envelope follower | transient threshold | crossovers
    and the scope display filling the remaining space on the right.
*/
class GlobalPanel : public juce::Component
{
public:
    explicit GlobalPanel (ShaperFauxProcessor& p) : scope (p)
    {
        addAndMakeVisible (scope);
        const auto accent = juce::Colour (0xff8a90a0);
        for (const auto& id : { ParamIDs::inputGain, ParamIDs::mix, ParamIDs::outputGain,
                                ParamIDs::envAttack, ParamIDs::envRelease, ParamIDs::envSensitivity,
                                ParamIDs::triggerSensitivity, ParamIDs::crossoverLow, ParamIDs::crossoverHigh })
        {
            controls.push_back (std::make_unique<ParamControl> (p.apvts, id, accent));
            addAndMakeVisible (*controls.back());
        }
    }

    static int preferredWidth() { return 9 * ParamControl::preferredWidth + 20; }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        for (size_t i = 0; i < controls.size(); ++i)
        {
            if (i == 3 || i == 6 || i == 7)
                r.removeFromLeft (4);   // small gaps between groups
            controls[i]->setBounds (r.removeFromLeft (ParamControl::preferredWidth));
        }
        r.removeFromLeft (8);
        scope.setBounds (r);
    }

    Scope scope;

private:
    std::vector<std::unique_ptr<ParamControl>> controls;
};

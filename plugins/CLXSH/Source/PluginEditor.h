#pragma once

#include "PluginProcessor.h"

/** Placeholder window: just the name. The real UI arrives in later steps. */
class ClxshEditor : public juce::AudioProcessorEditor
{
public:
    explicit ClxshEditor (ClxshProcessor&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClxshEditor)
};

#pragma once

#include "PluginProcessor.h"

/** The plugin window (a placeholder until the custom UI commits). */
class SmoothEditor : public juce::AudioProcessorEditor
{
public:
    explicit SmoothEditor (SmoothProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    SmoothProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SmoothEditor)
};

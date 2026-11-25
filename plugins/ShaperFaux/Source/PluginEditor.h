#pragma once

#include "PluginProcessor.h"

/** The plugin window. A placeholder for now; the real UI comes later. */
class ShaperFauxEditor : public juce::AudioProcessorEditor
{
public:
    explicit ShaperFauxEditor (ShaperFauxProcessor&);
    ~ShaperFauxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    [[maybe_unused]] ShaperFauxProcessor& processorRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperFauxEditor)
};

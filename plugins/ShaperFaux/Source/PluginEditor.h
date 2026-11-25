#pragma once

#include "PluginProcessor.h"

/**
    The plugin window.

    Until the custom UI is built, we embed JUCE's GenericAudioProcessorEditor,
    which automatically shows a slider/menu for every parameter. That lets you
    try each new feature in Logic as soon as it is added.
*/
class ShaperFauxEditor : public juce::AudioProcessorEditor
{
public:
    explicit ShaperFauxEditor (ShaperFauxProcessor&);
    ~ShaperFauxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ShaperFauxProcessor& processorRef;
    juce::GenericAudioProcessorEditor genericEditor { processorRef };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperFauxEditor)
};

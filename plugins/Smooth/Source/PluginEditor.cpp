#include "PluginEditor.h"

SmoothEditor::SmoothEditor (SmoothProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setSize (600, 300);
}

void SmoothEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff3c4a6e));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (40.0f));
    g.drawText ("smooth", getLocalBounds(), juce::Justification::centred);
}

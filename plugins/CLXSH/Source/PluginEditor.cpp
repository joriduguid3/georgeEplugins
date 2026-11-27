#include "PluginEditor.h"

ClxshEditor::ClxshEditor (ClxshProcessor& p)
    : AudioProcessorEditor (&p)
{
    setSize (600, 300);
}

void ClxshEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff121419));
    g.setColour (juce::Colour (0xffe6e8ee));
    g.setFont (juce::FontOptions (32.0f, juce::Font::bold));
    g.drawText ("CLXSH", getLocalBounds(), juce::Justification::centred);
}

#include "PluginEditor.h"

ShaperFauxEditor::ShaperFauxEditor (ShaperFauxProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setSize (600, 300);
}

void ShaperFauxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawFittedText ("ShaperFaux", getLocalBounds(), juce::Justification::centred, 1);
}

void ShaperFauxEditor::resized() {}

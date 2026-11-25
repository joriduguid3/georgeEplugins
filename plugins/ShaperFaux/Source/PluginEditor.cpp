#include "PluginEditor.h"

ShaperFauxEditor::ShaperFauxEditor (ShaperFauxProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    addAndMakeVisible (genericEditor);
    setResizable (true, true);
    setSize (600, 500);
}

void ShaperFauxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("ShaperFaux", getLocalBounds().removeFromTop (40), juce::Justification::centred);
}

void ShaperFauxEditor::resized()
{
    genericEditor.setBounds (getLocalBounds().withTrimmedTop (40));
}

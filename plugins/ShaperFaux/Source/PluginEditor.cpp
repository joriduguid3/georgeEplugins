#include "PluginEditor.h"

ShaperFauxEditor::ShaperFauxEditor (ShaperFauxProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    addAndMakeVisible (presetBar);
    addAndMakeVisible (genericEditor);
    setResizable (true, true);
    setSize (600, 500);
}

void ShaperFauxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("ShaperFaux", getLocalBounds().removeFromTop (40).withTrimmedLeft (12), juce::Justification::centredLeft);
}

void ShaperFauxEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (40);
    presetBar.setBounds (header.withTrimmedLeft (160).reduced (8, 6));
    genericEditor.setBounds (r);
}

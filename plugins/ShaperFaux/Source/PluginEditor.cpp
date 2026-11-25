#include "PluginEditor.h"

ShaperFauxEditor::ShaperFauxEditor (ShaperFauxProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (presetBar);
    addAndMakeVisible (chainList);
    addAndMakeVisible (shaperPanel);
    addAndMakeVisible (globalPanel);

    selectShaper (ShaperType::volume);
    chainList.setSelected (ShaperType::volume);

    setResizable (true, true);
    setResizeLimits (980, 640, 1800, 1200);
    setSize (1060, 720);
}

ShaperFauxEditor::~ShaperFauxEditor()
{
    // Children must stop using our LookAndFeel before it is destroyed.
    setLookAndFeel (nullptr);
}

void ShaperFauxEditor::selectShaper (ShaperType t)
{
    shaperPanel.setShaper (t);
    globalPanel.scope.setAccent (Theme::accentFor (t));
    processorRef.scopeShaper.store (toIndex (t));
}

void ShaperFauxEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("ShaperFaux", 14, 0, 200, 48, juce::Justification::centredLeft);
}

void ShaperFauxEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    auto header = r.removeFromTop (40);
    presetBar.setBounds (header.withSizeKeepingCentre (420, 30));

    globalPanel.setBounds (r.removeFromBottom (ParamControl::preferredHeight + 10));
    r.removeFromBottom (8);

    chainList.setBounds (r.removeFromLeft (210));
    r.removeFromLeft (10);
    shaperPanel.setBounds (r);
}

#include "PluginProcessor.h"
#include "PluginEditor.h"

ClxshProcessor::ClxshProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          // Optional sidechain input (off until the user picks a source in Logic)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false))
{
}

void ClxshProcessor::prepareToPlay (double, int)
{
}

void ClxshProcessor::releaseResources()
{
}

bool ClxshProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Main bus: mono->mono or stereo->stereo. Input and output must match.
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;

    // Sidechain bus: disabled, mono or stereo.
    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void ClxshProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // `buffer` holds ALL channels: main input/output first, then sidechain.
    // The main channels pass through untouched; the sidechain channels must
    // not leak into the output.
    const int mainChannels = getMainBusNumOutputChannels();
    for (int ch = mainChannels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* ClxshProcessor::createEditor()
{
    return new ClxshEditor (*this);
}

void ClxshProcessor::getStateInformation (juce::MemoryBlock&)
{
}

void ClxshProcessor::setStateInformation (const void*, int)
{
}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ClxshProcessor();
}

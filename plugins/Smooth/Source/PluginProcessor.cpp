#include "PluginProcessor.h"
#include "PluginEditor.h"

SmoothProcessor::SmoothProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          // Optional sidechain input (off until the user picks a source in Logic)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false))
{
}

void SmoothProcessor::prepareToPlay (double, int)
{
}

void SmoothProcessor::releaseResources()
{
}

bool SmoothProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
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

void SmoothProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Pass-through for now. The sidechain channels (if any) come after the
    // main channels in `buffer`; they must not leak into the output.
    auto mainBuffer = getBusBuffer (buffer, false, 0);
    for (int ch = mainBuffer.getNumChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* SmoothProcessor::createEditor()
{
    return new SmoothEditor (*this);
}

void SmoothProcessor::getStateInformation (juce::MemoryBlock&)
{
}

void SmoothProcessor::setStateInformation (const void*, int)
{
}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SmoothProcessor();
}

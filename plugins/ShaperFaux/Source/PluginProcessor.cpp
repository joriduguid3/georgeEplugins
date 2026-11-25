#include "PluginProcessor.h"
#include "PluginEditor.h"

ShaperFauxProcessor::ShaperFauxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void ShaperFauxProcessor::prepareToPlay (double /*sampleRate*/, int /*samplesPerBlock*/)
{
    // Called before playback starts (and whenever sample rate / block size
    // change). Allocate buffers here, never inside processBlock().
}

void ShaperFauxProcessor::releaseResources() {}

bool ShaperFauxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // We support mono->mono and stereo->stereo. Input and output must match.
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void ShaperFauxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Prevents tiny "denormal" numbers from eating CPU in filters/reverbs.
    juce::ScopedNoDenormals noDenormals;

    // Clear any output channels that have no matching input channel.
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    // Pass-through: the input buffer IS the output buffer, so doing nothing
    // leaves the audio untouched.
}

juce::AudioProcessorEditor* ShaperFauxProcessor::createEditor()
{
    return new ShaperFauxEditor (*this);
}

void ShaperFauxProcessor::getStateInformation (juce::MemoryBlock&) {}
void ShaperFauxProcessor::setStateInformation (const void*, int) {}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShaperFauxProcessor();
}

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters/ParameterLayout.h"

ShaperFauxProcessor::ShaperFauxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ShaperFaux", ParameterLayout::create())
{
    inputGainParam  = apvts.getRawParameterValue (ParamIDs::inputGain);
    outputGainParam = apvts.getRawParameterValue (ParamIDs::outputGain);
    mixParam        = apvts.getRawParameterValue (ParamIDs::mix);
}

void ShaperFauxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Called before playback starts (and whenever sample rate / block size
    // change). Allocate buffers here, never inside processBlock().
    const juce::dsp::ProcessSpec spec { sampleRate,
                                        (juce::uint32) samplesPerBlock,
                                        (juce::uint32) getTotalNumOutputChannels() };

    inputGain.prepare (spec);
    outputGain.prepare (spec);
    inputGain.setRampDurationSeconds (0.02);   // smooth knob moves -> no clicks
    outputGain.setRampDurationSeconds (0.02);

    dryWet.prepare (spec);

    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}

void ShaperFauxProcessor::releaseResources()
{
    dryWet.reset();
    engine.reset();
}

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

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    // 1. Input gain
    inputGain.setGainDecibels (inputGainParam->load());
    inputGain.process (context);

    // 2. Remember the dry signal for the Mix knob
    dryWet.setWetMixProportion (mixParam->load());
    dryWet.pushDrySamples (block);

    // 3. The Shaper chain
    engine.process (buffer, readTransport());

    // 4. Blend dry and wet, then output gain
    dryWet.mixWetSamples (block);
    outputGain.setGainDecibels (outputGainParam->load());
    outputGain.process (context);
}

/** Copies tempo / position / time signature from the host into a TransportInfo. */
TransportInfo ShaperFauxProcessor::readTransport() const
{
    TransportInfo t;

    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (auto bpm = pos->getBpm())
                t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition())
                t.ppqPosition = *ppq;
            if (auto sig = pos->getTimeSignature())
                t.quarterNotesPerBar = sig->numerator * 4.0 / juce::jmax (1, sig->denominator);
            t.isPlaying = pos->getIsPlaying();
        }
    }
    return t;
}

juce::AudioProcessorEditor* ShaperFauxProcessor::createEditor()
{
    return new ShaperFauxEditor (*this);
}

//==============================================================================
// The host calls these to save/restore the plugin with your Logic project.
// We serialise the APVTS ValueTree (all parameter values) plus an "Engine"
// child (chain order + drawn shapes) to XML, then to binary.
void ShaperFauxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName (ShaperEngine::engineTag), nullptr);
    state.appendChild (engine.toValueTree(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ShaperFauxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            engine.fromValueTree (state.getChildWithName (ShaperEngine::engineTag));
            apvts.replaceState (state);
        }
    }
}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShaperFauxProcessor();
}

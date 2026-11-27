#include "PluginProcessor.h"
#include "PluginEditor.h"

ClxshProcessor::ClxshProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          // Optional sidechain input (off until the user picks a source in Logic)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "CLXSH", ParameterLayout::create())
{
    using namespace ParamIDs;
    params.content    = params.get (apvts, content);
    params.mode       = params.get (apvts, mode);
    params.reduction  = params.get (apvts, reduction);
    params.precision  = params.get (apvts, precision);
    params.attack     = params.get (apvts, attack);
    params.release    = params.get (apvts, release);
    params.stereoMode = params.get (apvts, stereoMode);
    params.balance    = params.get (apvts, balance);
    params.outGain    = params.get (apvts, outGain);
    params.delta      = params.get (apvts, delta);
    params.bypass     = params.get (apvts, bypass);
    for (int b = 0; b < numBands; ++b)
        params.bandAmount[(size_t) b] = params.get (apvts, bandAmount (b));
    for (int x = 0; x < 3; ++x)
        params.crossover[(size_t) x] = params.get (apvts, crossover (x));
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

//==============================================================================
// The host calls these to save/restore the plugin with your Logic project.
juce::ValueTree ClxshProcessor::getFullState()
{
    auto state = apvts.copyState();
    state.setProperty (stateVersionId, currentStateVersion, nullptr);
    return state;
}

void ClxshProcessor::setFullState (const juce::ValueTree& state)
{
    if (! state.hasType (apvts.state.getType()))
        return;

    apvts.replaceState (migrateState (state, apvts));
    undoManager.clearUndoHistory();   // undoing "into" another project makes no sense
}

juce::ValueTree ClxshProcessor::migrateState (const juce::ValueTree& source, juce::AudioProcessorValueTreeState& state)
{
    auto result = source.createCopy();

    // Any parameter the saved state doesn't know about (added in a later
    // version) gets its default value instead of whatever was there before.
    for (auto* p : state.processor.getParameters())
    {
        auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p);
        if (withId == nullptr || result.getChildWithProperty ("id", withId->paramID).isValid())
            continue;

        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        juce::ValueTree param ("PARAM");
        param.setProperty ("id", withId->paramID, nullptr);
        param.setProperty ("value", ranged != nullptr ? ranged->convertFrom0to1 (ranged->getDefaultValue()) : 0.0f, nullptr);
        result.appendChild (param, nullptr);
    }

    // Future format changes go here, e.g. if (version < 2) { ...rename... }
    result.setProperty (stateVersionId, currentStateVersion, nullptr);
    return result;
}

void ClxshProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = getFullState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ClxshProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        setFullState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ClxshProcessor();
}

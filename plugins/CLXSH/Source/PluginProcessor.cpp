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

SeparationEngine::Settings ClxshProcessor::readEngineSettings() const
{
    SeparationEngine::Settings s;
    s.content     = juce::roundToInt (params.content->load());
    s.steady      = params.mode->load() > 0.5f;
    s.reductionDb = params.reduction->load();
    s.precision   = params.precision->load();
    s.attackMs    = params.attack->load();
    s.releaseMs   = params.release->load();
    for (size_t b = 0; b < s.bandAmounts.size(); ++b)
        s.bandAmounts[b] = params.bandAmount[b]->load();

    // Crossovers must stay in order (each one at least 1/3 octave above the last)
    float lowest = 20.0f;
    for (size_t x = 0; x < s.crossovers.size(); ++x)
    {
        s.crossovers[x] = juce::jmax (params.crossover[x]->load(), lowest * 1.26f);
        lowest = s.crossovers[x];
    }
    return s;
}

void ClxshProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Called before playback starts (and whenever sample rate / block size
    // change). Allocate everything here, never inside processBlock().
    const int numChannels = juce::jmax (1, getMainBusNumOutputChannels());
    engine.applySettings (readEngineSettings());
    engine.prepare (sampleRate, numChannels);
    dryBuffer.setSize (numChannels, juce::jmax (1, samplesPerBlock));
    sidechainMono.setSize (1, juce::jmax (1, samplesPerBlock));

    for (auto* v : { &outputGain, &bypassAmount })
        v->reset (sampleRate, 0.03);   // 30 ms ramps: no zipper noise or clicks
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.outGain->load()));
    bypassAmount.setCurrentAndTargetValue (params.bypass->load());

    // The STFT delays the audio by its FFT size; Logic compensates for it.
    setLatencySamples (engine.getLatencySamples());
}

void ClxshProcessor::releaseResources()
{
    engine.reset();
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
    auto mainBuffer = getBusBuffer (buffer, false, 0);
    const int numChannels = juce::jmin (mainBuffer.getNumChannels(), dryBuffer.getNumChannels());

    engine.applySettings (readEngineSettings());

    // The sidechain counts only if the host actually sends one
    // (in Logic: the Side Chain menu in the plugin header).
    const bool hasSidechain = getBusCount (true) > 1 && getBus (true, 1)->isEnabled()
                              && getBus (true, 1)->getNumberOfChannels() > 0;
    sidechainConnected.store (hasSidechain);
    auto sidechain = hasSidechain ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (params.outGain->load()));
    bypassAmount.setTargetValue (params.bypass->load() > 0.5f ? 1.0f : 0.0f);

    // Work through the buffer in chunks that fit our pre-allocated buffers
    // (some hosts send bigger blocks than they announced).
    for (int start = 0; start < mainBuffer.getNumSamples(); start += dryBuffer.getNumSamples())
    {
        const int n = juce::jmin (dryBuffer.getNumSamples(), mainBuffer.getNumSamples() - start);
        float* audio[SeparationEngine::maxChannels] {};
        float* dry[SeparationEngine::maxChannels] {};
        for (int ch = 0; ch < numChannels; ++ch)
        {
            audio[ch] = mainBuffer.getWritePointer (ch, start);
            dry[ch] = dryBuffer.getWritePointer (ch);
        }

        // 1. The sidechain, mixed to mono for analysis
        float* sc = nullptr;
        if (hasSidechain)
        {
            sc = sidechainMono.getWritePointer (0);
            const int scChannels = sidechain.getNumChannels();
            juce::FloatVectorOperations::copy (sc, sidechain.getReadPointer (0, start), n);
            for (int ch = 1; ch < scChannels; ++ch)
                juce::FloatVectorOperations::add (sc, sidechain.getReadPointer (ch, start), n);
            juce::FloatVectorOperations::multiply (sc, 1.0f / (float) scChannels, n);
        }

        // 2. Analyse + carve
        engine.process (audio, sc, dry, n);

        // 3. Output stage, sample by sample so every ramp is smooth:
        //    out gain -> soft bypass crossfade to the latency-aligned dry.
        for (int i = 0; i < n; ++i)
        {
            const float out = outputGain.getNextValue();
            const float bypass = bypassAmount.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float processed = audio[ch][i] * out;
                audio[ch][i] = processed + bypass * (dry[ch][i] - processed);
            }
        }
    }

    // The sidechain channels (if any) must not leak into the output.
    for (int ch = mainBuffer.getNumChannels(); ch < buffer.getNumChannels(); ++ch)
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

#include "PluginProcessor.h"
#include "PluginEditor.h"

SmoothProcessor::SmoothProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          // Optional sidechain input (off until the user picks a source in Logic)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "Smooth", ParameterLayout::create())
{
    using namespace ParamIDs;
    params.mode        = params.get (apvts, mode);
    params.depth       = params.get (apvts, depth);
    params.detail      = params.get (apvts, detail);
    params.attack      = params.get (apvts, attack);
    params.release     = params.get (apvts, release);
    params.maxCut      = params.get (apvts, maxCut);
    params.detailTilt  = params.get (apvts, detailTilt);
    params.attackTilt  = params.get (apvts, attackTilt);
    params.releaseTilt = params.get (apvts, releaseTilt);
    params.stereoMode  = params.get (apvts, stereoMode);
    params.stereoLink  = params.get (apvts, stereoLink);
    params.stereoFocus = params.get (apvts, stereoFocus);
    params.wetTrim     = params.get (apvts, wetTrim);
    params.mix         = params.get (apvts, mix);
    params.outGain     = params.get (apvts, outGain);
    params.bypass      = params.get (apvts, bypass);
    params.delta       = params.get (apvts, delta);
    params.quality     = params.get (apvts, quality);
    params.phase       = params.get (apvts, phase);
    params.lowLatency  = params.get (apvts, lowLatency);
    params.scEnable    = params.get (apvts, scEnable);
    params.scListen    = params.get (apvts, scListen);

    for (int b = 0; b < numBands; ++b)
    {
        auto& band = params.bands[(size_t) b];
        band.active = params.get (apvts, ParamIDs::band (b, BandParam::active));
        band.enable = params.get (apvts, ParamIDs::band (b, BandParam::enable));
        band.type   = params.get (apvts, ParamIDs::band (b, BandParam::type));
        band.freq   = params.get (apvts, ParamIDs::band (b, BandParam::freq));
        band.sens   = params.get (apvts, ParamIDs::band (b, BandParam::sens));
        band.width  = params.get (apvts, ParamIDs::band (b, BandParam::width));
        band.focus  = params.get (apvts, ParamIDs::band (b, BandParam::focus));
    }

    // Latency can change when Quality / Phase / Low Latency are switched.
    // Hosts must be told on the message thread, so we check a few times a second.
    startTimerHz (5);

    // A brand-new instance starts from your default preset (if you set one).
    // When a project is reopened, the host restores the saved state afterwards.
    presetManager.loadDefaultPreset();
}

SuppressorEngine::Settings SmoothProcessor::readEngineSettings() const
{
    SuppressorEngine::Settings s;
    s.detector.hardMode   = params.mode->load() > 0.5f;
    s.detector.depth      = params.depth->load();
    s.detector.detail     = params.detail->load();
    s.detector.detailTilt = params.detailTilt->load();
    s.detector.maxCutDb   = params.maxCut->load();
    s.attackMs    = params.attack->load();
    s.releaseMs   = params.release->load();
    s.attackTilt  = params.attackTilt->load();
    s.releaseTilt = params.releaseTilt->load();
    s.quality     = juce::roundToInt (params.quality->load());
    s.linearPhase = params.phase->load() > 0.5f;
    s.lowLatency  = params.lowLatency->load() > 0.5f;
    s.link        = params.stereoLink->load();
    s.focus       = params.stereoFocus->load();
    return s;
}

DepthCurve::Bands SmoothProcessor::readBands() const
{
    DepthCurve::Bands bands;
    for (size_t b = 0; b < bands.size(); ++b)
    {
        const auto& p = params.bands[b];
        auto& band = bands[b];
        band.active  = p.active->load() > 0.5f;
        band.enabled = p.enable->load() > 0.5f;
        band.type    = (DepthCurve::BandType) juce::jlimit (0, DepthCurve::numBandTypes - 1, juce::roundToInt (p.type->load()));
        band.freq    = p.freq->load();
        band.sens    = p.sens->load();
        band.width   = p.width->load();
        band.focus   = p.focus->load();
    }
    return bands;
}

void SmoothProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Called before playback starts (and whenever sample rate / block size
    // change). Allocate everything here, never inside processBlock().
    const int numChannels = juce::jmax (1, getMainBusNumOutputChannels());
    engine.applySettings (readEngineSettings());
    engine.setDepthCurve (readBands());
    engine.prepare (sampleRate, numChannels);
    analysisFeed.prepare (engine.getBinHz(), engine.getNumBins());
    dryBuffer.setSize (numChannels, juce::jmax (1, samplesPerBlock));
    detectionBuffer.setSize (numChannels, juce::jmax (1, samplesPerBlock));
    bandListen.prepare (sampleRate);

    for (auto* v : { &trimGain, &mixAmount, &outputGain, &bypassAmount, &deltaAmount })
        v->reset (sampleRate, 0.03);   // 30 ms ramps: no zipper noise or clicks
    trimGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.wetTrim->load()));
    mixAmount.setCurrentAndTargetValue (params.mix->load());
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (params.outGain->load()));
    bypassAmount.setCurrentAndTargetValue (params.bypass->load());
    deltaAmount.setCurrentAndTargetValue (params.delta->load());

    setLatencySamples (engine.getLatencySamples());
}

void SmoothProcessor::releaseResources()
{
    engine.reset();
}

void SmoothProcessor::timerCallback()
{
    const int latency = engine.getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);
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

    // `buffer` holds ALL channels: main input/output first, then sidechain.
    auto mainBuffer = getBusBuffer (buffer, false, 0);
    const int numChannels = juce::jmin (mainBuffer.getNumChannels(), dryBuffer.getNumChannels());
    const bool midSide = numChannels == 2 && params.stereoMode->load() > 0.5f;

    engine.applySettings (readEngineSettings());
    const auto bands = readBands();
    engine.setDepthCurve (bands);

    // Band Listen: only for a band that exists
    const int listenIndex = listenBand.load();
    const bool listening = juce::isPositiveAndBelow (listenIndex, (int) bands.size()) && bands[(size_t) listenIndex].active;
    const bool listenToInput = listenSolo.load();
    if (listening)
    {
        if (! wasListening)
            bandListen.reset();   // start from silence, not from an old filter state
        bandListen.setBand (bands[(size_t) listenIndex]);
    }
    wasListening = listening;

    // External sidechain: only if switched on AND the host actually sends one
    // (in Logic: the Side Chain menu in the plugin header).
    const bool hasSidechainBus = getBusCount (true) > 1 && getBus (true, 1)->isEnabled()
                                 && getBus (true, 1)->getNumberOfChannels() > 0;
    const bool useSidechain = hasSidechainBus && params.scEnable->load() > 0.5f;
    const bool listenToSidechain = useSidechain && params.scListen->load() > 0.5f;
    sidechainActive.store (useSidechain);
    auto sidechain = hasSidechainBus ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();

    trimGain.setTargetValue (juce::Decibels::decibelsToGain (params.wetTrim->load()));
    mixAmount.setTargetValue (params.mix->load());
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (params.outGain->load()));
    bypassAmount.setTargetValue (params.bypass->load() > 0.5f ? 1.0f : 0.0f);
    deltaAmount.setTargetValue (params.delta->load() > 0.5f ? 1.0f : 0.0f);

    // Work through the buffer in chunks that fit our pre-allocated dry buffer
    // (some hosts send bigger blocks than they announced).
    for (int start = 0; start < mainBuffer.getNumSamples(); start += dryBuffer.getNumSamples())
    {
        const int n = juce::jmin (dryBuffer.getNumSamples(), mainBuffer.getNumSamples() - start);
        float* audio[SuppressorEngine::maxChannels] {};
        float* dry[SuppressorEngine::maxChannels] {};
        float* detect[SuppressorEngine::maxChannels] {};
        for (int ch = 0; ch < numChannels; ++ch)
        {
            audio[ch] = mainBuffer.getWritePointer (ch, start);
            dry[ch] = dryBuffer.getWritePointer (ch);
            detect[ch] = detectionBuffer.getWritePointer (ch);
        }

        // The sidechain, one channel per main channel (a mono sidechain feeds both)
        if (useSidechain)
            for (int ch = 0; ch < numChannels; ++ch)
                juce::FloatVectorOperations::copy (detect[ch],
                                                   sidechain.getReadPointer (juce::jmin (ch, sidechain.getNumChannels() - 1), start), n);

        // 1. L/R -> M/S (M = (L+R)/2, S = (L-R)/2) so the engine sees mid and side
        auto encode = [n] (float* const* bufs)
        {
            for (int i = 0; i < n; ++i)
            {
                const float l = bufs[0][i], r = bufs[1][i];
                bufs[0][i] = 0.5f * (l + r);
                bufs[1][i] = 0.5f * (l - r);
            }
        };
        if (midSide)
        {
            encode (audio);
            if (useSidechain)
                encode (detect);
        }

        // 2. Detect + filter. Detection runs on the sidechain if there is one,
        //    otherwise on the input itself.
        engine.process (audio, useSidechain ? detect : audio, dry, n);

        // 3. M/S -> L/R, for both wet and dry
        if (midSide)
            for (auto* bufs : { audio, dry })
                for (int i = 0; i < n; ++i)
                {
                    const float m = bufs[0][i], sd = bufs[1][i];
                    bufs[0][i] = m + sd;
                    bufs[1][i] = m - sd;
                }

        // 4. Output stage, sample by sample so every ramp is smooth:
        //    trim the wet -> mix with dry -> (or Delta: what was removed)
        //    -> out gain -> soft bypass crossfade to the latency-aligned dry.
        for (int i = 0; i < n; ++i)
        {
            const float trim = trimGain.getNextValue();
            const float mix = mixAmount.getNextValue();
            const float out = outputGain.getNextValue();
            const float bypass = bypassAmount.getNextValue();
            const float deltaMix = deltaAmount.getNextValue();

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float d = dry[ch][i];
                const float w = audio[ch][i];
                const float normal = d + mix * (w * trim - d);
                const float removed = d - w;
                float processed = (normal + deltaMix * (removed - normal)) * out;
                if (listening)   // hear one band's range: the input there, or what's removed there
                    processed = bandListen.processSample (ch, listenToInput ? d : removed) * out;
                if (listenToSidechain)   // hear the raw sidechain instead
                    processed = sidechain.getSample (juce::jmin (ch, sidechain.getNumChannels() - 1), start + i);
                audio[ch][i] = processed + bypass * (d - processed);
            }
        }
    }

    // Hand the newest analysis to the graph (at most once per block).
    if (engine.getAnalysisCount() != lastAnalysisCount)
    {
        lastAnalysisCount = engine.getAnalysisCount();
        const float* reduction[SuppressorEngine::maxChannels] {};
        const float* spectrum[SuppressorEngine::maxChannels] {};
        for (int ch = 0; ch < numChannels; ++ch)
        {
            reduction[ch] = engine.getReduction (ch);
            spectrum[ch] = engine.getSpectrum (ch);
        }
        analysisFeed.publish (reduction, spectrum, numChannels);
    }

    // The sidechain channels (if any) must not leak into the output.
    for (int ch = mainBuffer.getNumChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* SmoothProcessor::createEditor()
{
    return new SmoothEditor (*this);
}

//==============================================================================
// The host calls these to save/restore the plugin with your Logic project.
juce::ValueTree SmoothProcessor::getFullState()
{
    auto state = apvts.copyState();
    state.setProperty (stateVersionId, currentStateVersion, nullptr);
    return state;
}

void SmoothProcessor::setFullState (const juce::ValueTree& state)
{
    if (! state.hasType (apvts.state.getType()))
        return;

    apvts.replaceState (migrateState (state, apvts));
    undoManager.clearUndoHistory();   // undoing "into" another project makes no sense
}

juce::ValueTree SmoothProcessor::migrateState (const juce::ValueTree& source, juce::AudioProcessorValueTreeState& state)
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

void SmoothProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = getFullState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SmoothProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        setFullState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
void SmoothProcessor::switchToSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;

    abSlots[(size_t) activeSlot] = getFullState();
    activeSlot = slot;

    // (Switching clears the undo history: undo works within one slot.)
    if (abSlots[(size_t) slot].isValid())
        apvts.replaceState (abSlots[(size_t) slot].createCopy());
}

void SmoothProcessor::copyToOtherSlot()
{
    abSlots[(size_t) (1 - activeSlot)] = getFullState();
}

//==============================================================================
// JUCE calls this to create new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SmoothProcessor();
}

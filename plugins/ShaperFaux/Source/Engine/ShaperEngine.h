#pragma once

#include "../Shapers/ShaperRegistry.h"
#include "../Modulation/EnvelopeFollower.h"
#include "../Modulation/TransientDetector.h"
#include "MultibandSplitter.h"

/**
    Owns every Shaper and runs them in the user's chosen order.

    Signal flow for one block:

        input --> [envelope followers + transient detectors measure input,
                   sidechain; MIDI note-ons are collected as triggers]
              --> split into Low / Mid / High (only if any Shaper uses a band)
                    Low : band Shapers in chain order
                    Mid : band Shapers in chain order
                    High: band Shapers in chain order
              --> sum the bands back together
              --> Full-band Shapers in chain order --> output

    So each band gets its own independent effects and modulation, and the
    "Full" Shapers then process the recombined signal (e.g. a final
    VolumeShaper pump over everything).

    The chain order is a permutation of all 11 types. It is changed from the
    UI thread and handed to the audio thread with RealtimeSync, so the order
    can never change halfway through a block.
*/
class ShaperEngine
{
public:
    using ChainOrder = std::array<ShaperType, numShaperTypes>;

    explicit ShaperEngine (juce::AudioProcessorValueTreeState& apvts)
    {
        for (const auto& info : shaperInfos)
        {
            const auto i = (size_t) toIndex (info.type);
            shapers[i] = ShaperRegistry::create (info.type, apvts);
            if (shapers[i] != nullptr)
                defaultShapes[i] = shapers[i]->getShape();   // remember for "Init"
        }

        for (int i = 0; i < numShaperTypes; ++i)
            order[(size_t) i] = shaperTypeFromIndex (i);
        audioOrder = order;

        envAttack      = apvts.getRawParameterValue (ParamIDs::envAttack);
        envRelease     = apvts.getRawParameterValue (ParamIDs::envRelease);
        envSensitivity = apvts.getRawParameterValue (ParamIDs::envSensitivity);
        crossoverLow   = apvts.getRawParameterValue (ParamIDs::crossoverLow);
        crossoverHigh  = apvts.getRawParameterValue (ParamIDs::crossoverHigh);
        triggerSens    = apvts.getRawParameterValue (ParamIDs::triggerSensitivity);
    }

    /** Parameters owned by the engine (envelope follower + all Shapers). */
    static void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using namespace juce;
        auto env = std::make_unique<AudioProcessorParameterGroup> ("env", "Envelope Follower", " | ");
        auto ms = AudioParameterFloatAttributes().withLabel ("ms");
        env->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::envAttack), "Env Attack",
                                                              NormalisableRange<float> (0.1f, 200.0f, 0.0f, 0.4f), 5.0f, ms));
        env->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::envRelease), "Env Release",
                                                              NormalisableRange<float> (5.0f, 2000.0f, 0.0f, 0.4f), 150.0f, ms));
        env->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::envSensitivity), "Env Sensitivity",
                                                              NormalisableRange<float> (-24.0f, 24.0f), 0.0f,
                                                              AudioParameterFloatAttributes().withLabel ("dB")));
        layout.add (std::move (env));

        auto trig = std::make_unique<AudioProcessorParameterGroup> ("trigger", "Triggering", " | ");
        trig->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::triggerSensitivity), "Transient Threshold",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.4f));
        layout.add (std::move (trig));

        auto bands = std::make_unique<AudioProcessorParameterGroup> ("bands", "Multiband", " | ");
        auto hz = AudioParameterFloatAttributes().withLabel ("Hz");
        NormalisableRange<float> lowRange (40.0f, 1000.0f), highRange (500.0f, 12000.0f);
        lowRange.setSkewForCentre (200.0f);
        highRange.setSkewForCentre (2500.0f);
        bands->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::crossoverLow), "Low/Mid Crossover",
                                                                lowRange, 200.0f, hz));
        bands->addChild (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::crossoverHigh), "Mid/High Crossover",
                                                                highRange, 2500.0f, hz));
        layout.add (std::move (bands));

        ShaperRegistry::addParameters (layout);
    }

    //==========================================================================
    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        maxBlockSize = juce::jmax (1, maxBlock);
        envelopeFollower.prepare (sampleRate);
        sidechainFollower.prepare (sampleRate);
        inputTransients.prepare (sampleRate);
        sidechainTransients.prepare (sampleRate);

        envelopeBuffer.assign ((size_t) maxBlockSize, 0.0f);
        sidechainEnvelopeBuffer.assign ((size_t) maxBlockSize, 0.0f);
        midiTriggers.assign ((size_t) maxBlockSize, 0);
        audioTriggers.assign ((size_t) maxBlockSize, 0);
        sidechainTriggers.assign ((size_t) maxBlockSize, 0);

        splitter.prepare (sampleRate, maxBlockSize, numChannels);
        for (auto& b : bandBuffers)
            b.setSize (numChannels, maxBlockSize);
        splitterActive = false;

        for (auto& s : shapers)
            if (s != nullptr)
                s->prepare (sampleRate, maxBlockSize, numChannels);

        currentSampleRate = sampleRate;
    }

    void reset()
    {
        envelopeFollower.reset();
        sidechainFollower.reset();
        inputTransients.reset();
        sidechainTransients.reset();
        splitter.reset();
        for (auto& s : shapers)
            if (s != nullptr)
                s->reset();
    }

    /** Processes `buffer` in place. sidechain and midi are optional. */
    void process (juce::AudioBuffer<float>& buffer, const TransportInfo& transport,
                  const juce::AudioBuffer<float>* sidechain = nullptr, const juce::MidiBuffer* midi = nullptr)
    {
        orderSync.fetch (audioOrder);

        for (auto* f : { &envelopeFollower, &sidechainFollower })
        {
            f->setAttackMs (envAttack->load());
            f->setReleaseMs (envRelease->load());
            f->setSensitivityDb (envSensitivity->load());
        }
        inputTransients.setThreshold (triggerSens->load());
        sidechainTransients.setThreshold (triggerSens->load());

        if (sidechain != nullptr && sidechain->getNumChannels() == 0)
            sidechain = nullptr;
        splitter.setCrossovers (crossoverLow->load(), crossoverHigh->load());

        // Only split into bands when something actually uses them: the
        // crossover filters cost CPU and add a little phase shift.
        const bool needsBands = anyActiveBandShaper();
        if (needsBands && ! splitterActive)
            splitter.reset();
        splitterActive = needsBands;

        const int total = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        auto chunkTransport = transport;

        // Hosts may occasionally send more samples than promised in
        // prepareToPlay, so work in chunks no bigger than maxBlockSize.
        for (int start = 0; start < total; start += maxBlockSize)
        {
            const int n = juce::jmin (maxBlockSize, total - start);
            juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), numChannels, start, n);

            measureInputs (chunk, n, sidechain, start, midi);

            ModInputs inputs;
            inputs.envelope = envelopeBuffer.data();
            inputs.audioTriggers = audioTriggers.data();
            inputs.midiTriggers = midiTriggers.data();
            if (sidechain != nullptr)
            {
                inputs.sidechainEnvelope = sidechainEnvelopeBuffer.data();
                inputs.sidechainTriggers = sidechainTriggers.data();
            }

            if (needsBands)
            {
                splitter.split (chunk, bandBuffers, n);

                for (int b = 0; b < MultibandSplitter::numBands; ++b)
                {
                    juce::AudioBuffer<float> band (bandBuffers[(size_t) b].getArrayOfWritePointers(), numChannels, 0, n);
                    runChain (band, n, chunkTransport, inputs, (Shaper::Band) (b + 1));
                }

                // Recombine: chunk = low + mid + high
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    chunk.copyFrom (ch, 0, bandBuffers[0], ch, 0, n);
                    chunk.addFrom (ch, 0, bandBuffers[1], ch, 0, n);
                    chunk.addFrom (ch, 0, bandBuffers[2], ch, 0, n);
                }
            }

            runChain (chunk, n, chunkTransport, inputs, Shaper::Band::full);

            chunkTransport.ppqPosition += n * transport.bpm / 60.0 / currentSampleRate;
        }
    }

    //==========================================================================
    // Message-thread API

    Shaper* getShaper (ShaperType t) const { return shapers[(size_t) toIndex (t)].get(); }

    const ChainOrder& getOrder() const { return order; }

    void setOrder (const ChainOrder& newOrder)
    {
        order = newOrder;
        orderSync.publish (order);
    }

    /** Puts every shape and the chain order back to how they were at startup. */
    void resetToDefaults()
    {
        for (size_t i = 0; i < shapers.size(); ++i)
            if (shapers[i] != nullptr)
                shapers[i]->setShape (defaultShapes[i]);

        ChainOrder defaultOrder {};
        for (int i = 0; i < numShaperTypes; ++i)
            defaultOrder[(size_t) i] = shaperTypeFromIndex (i);
        setOrder (defaultOrder);
    }

    /** Moves one Shaper to a new slot in the chain. */
    void moveShaper (int fromSlot, int toSlot)
    {
        if (! juce::isPositiveAndBelow (fromSlot, numShaperTypes) || ! juce::isPositiveAndBelow (toSlot, numShaperTypes))
            return;
        auto newOrder = order;
        const auto moving = newOrder[(size_t) fromSlot];
        std::vector<ShaperType> list (newOrder.begin(), newOrder.end());
        list.erase (list.begin() + fromSlot);
        list.insert (list.begin() + toSlot, moving);
        std::copy (list.begin(), list.end(), newOrder.begin());
        setOrder (newOrder);
    }

    //==========================================================================
    // Saving the parts of the state that are not parameters: the chain order
    // and every drawn shape.

    static inline const juce::Identifier engineTag { "Engine" }, orderId { "order" },
                                         shaperTag { "Shaper" }, keyId { "key" };

    juce::ValueTree toValueTree() const
    {
        juce::ValueTree tree (engineTag);

        juce::StringArray keys;
        for (auto t : order)
            keys.add (::getInfo (t).key);
        tree.setProperty (orderId, keys.joinIntoString (","), nullptr);

        for (const auto& s : shapers)
        {
            if (s == nullptr)
                continue;
            juce::ValueTree st (shaperTag);
            st.setProperty (keyId, s->getInfo().key, nullptr);
            st.appendChild (s->getShape().toValueTree(), nullptr);
            tree.appendChild (st, nullptr);
        }
        return tree;
    }

    void fromValueTree (const juce::ValueTree& tree)
    {
        if (! tree.hasType (engineTag))
            return;

        // Rebuild the order from saved keys; any type missing from the saved
        // list (e.g. an effect added in a newer version) goes at the end.
        ChainOrder newOrder {};
        std::vector<bool> used ((size_t) numShaperTypes, false);
        int slot = 0;
        for (const auto& key : juce::StringArray::fromTokens (tree[orderId].toString(), ",", {}))
        {
            ShaperType t = ShaperType::volume;
            if (shaperTypeFromKey (key, t) && ! used[(size_t) toIndex (t)] && slot < numShaperTypes)
            {
                newOrder[(size_t) slot++] = t;
                used[(size_t) toIndex (t)] = true;
            }
        }
        for (int i = 0; i < numShaperTypes; ++i)
            if (! used[(size_t) i])
                newOrder[(size_t) slot++] = shaperTypeFromIndex (i);
        setOrder (newOrder);

        for (const auto& st : tree)
        {
            ShaperType t = ShaperType::volume;
            if (st.hasType (shaperTag) && shaperTypeFromKey (st[keyId].toString(), t))
                if (auto* s = getShaper (t))
                    s->setShape (ModShape::fromValueTree (st.getChildWithName (ModShape::shapeTag)));
        }
    }

private:
    /** Runs every Shaper assigned to `band`, in chain order. */
    void runChain (juce::AudioBuffer<float>& audio, int n, const TransportInfo& transport,
                   const ModInputs& inputs, Shaper::Band band)
    {
        for (auto t : audioOrder)
            if (auto* s = shapers[(size_t) toIndex (t)].get())
                if (s->getBand() == band)
                    s->process (audio, n, transport, inputs);
    }

    bool anyActiveBandShaper() const
    {
        for (const auto& s : shapers)
            if (s != nullptr && s->getBand() != Shaper::Band::full && s->isActive())
                return true;
        return false;
    }

    static float monoSample (const juce::AudioBuffer<float>& b, int index)
    {
        const int numChannels = b.getNumChannels();
        float sum = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            sum += b.getSample (ch, index);
        return numChannels > 0 ? sum / (float) numChannels : 0.0f;
    }

    /** Fills the envelope and trigger buffers for one chunk. */
    void measureInputs (const juce::AudioBuffer<float>& chunk, int n,
                        const juce::AudioBuffer<float>* sidechain, int chunkStart, const juce::MidiBuffer* midi)
    {
        for (int i = 0; i < n; ++i)
        {
            const float mono = monoSample (chunk, i);
            envelopeBuffer[(size_t) i] = envelopeFollower.process (mono);
            audioTriggers[(size_t) i] = inputTransients.process (mono) ? 1 : 0;

            if (sidechain != nullptr)
            {
                const float sc = monoSample (*sidechain, chunkStart + i);
                sidechainEnvelopeBuffer[(size_t) i] = sidechainFollower.process (sc);
                sidechainTriggers[(size_t) i] = sidechainTransients.process (sc) ? 1 : 0;
            }
        }

        std::fill (midiTriggers.begin(), midiTriggers.begin() + n, uint8_t (0));
        if (midi != nullptr)
        {
            for (const auto metadata : *midi)
            {
                const int pos = metadata.samplePosition - chunkStart;
                if (pos >= 0 && pos < n && metadata.getMessage().isNoteOn())
                    midiTriggers[(size_t) pos] = 1;
            }
        }
    }

    std::array<std::unique_ptr<Shaper>, numShaperTypes> shapers;
    std::array<ModShape, numShaperTypes> defaultShapes;

    ChainOrder order {};          // message thread
    ChainOrder audioOrder {};     // audio thread
    RealtimeSync<ChainOrder> orderSync;

    EnvelopeFollower envelopeFollower;
    std::vector<float> envelopeBuffer;

    EnvelopeFollower sidechainFollower;
    std::vector<float> sidechainEnvelopeBuffer;
    TransientDetector inputTransients, sidechainTransients;
    std::vector<uint8_t> midiTriggers, audioTriggers, sidechainTriggers;
    std::atomic<float>* triggerSens = nullptr;
    std::atomic<float>* envAttack = nullptr;
    std::atomic<float>* envRelease = nullptr;
    std::atomic<float>* envSensitivity = nullptr;

    MultibandSplitter splitter;
    std::array<juce::AudioBuffer<float>, MultibandSplitter::numBands> bandBuffers;
    std::atomic<float>* crossoverLow = nullptr;
    std::atomic<float>* crossoverHigh = nullptr;
    bool splitterActive = false;

    double currentSampleRate = 44100.0;
    int maxBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperEngine)
};

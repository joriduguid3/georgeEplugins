#pragma once

#include "../Shapers/ShaperRegistry.h"
#include "../Modulation/EnvelopeFollower.h"

/**
    Owns every Shaper and runs them in the user's chosen order.

    Signal flow for one block:

        input --> [envelope follower measures loudness]
              --> Shaper #1 --> Shaper #2 --> ... --> output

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
            shapers[(size_t) toIndex (info.type)] = ShaperRegistry::create (info.type, apvts);

        for (int i = 0; i < numShaperTypes; ++i)
            order[(size_t) i] = shaperTypeFromIndex (i);
        audioOrder = order;

        envAttack      = apvts.getRawParameterValue (ParamIDs::envAttack);
        envRelease     = apvts.getRawParameterValue (ParamIDs::envRelease);
        envSensitivity = apvts.getRawParameterValue (ParamIDs::envSensitivity);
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

        ShaperRegistry::addParameters (layout);
    }

    //==========================================================================
    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        maxBlockSize = juce::jmax (1, maxBlock);
        envelopeFollower.prepare (sampleRate);
        envelopeBuffer.assign ((size_t) maxBlockSize, 0.0f);

        for (auto& s : shapers)
            if (s != nullptr)
                s->prepare (sampleRate, maxBlockSize, numChannels);

        currentSampleRate = sampleRate;
    }

    void reset()
    {
        envelopeFollower.reset();
        for (auto& s : shapers)
            if (s != nullptr)
                s->reset();
    }

    void process (juce::AudioBuffer<float>& buffer, const TransportInfo& transport)
    {
        orderSync.fetch (audioOrder);

        envelopeFollower.setAttackMs (envAttack->load());
        envelopeFollower.setReleaseMs (envRelease->load());
        envelopeFollower.setSensitivityDb (envSensitivity->load());

        const int total = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        auto chunkTransport = transport;

        // Hosts may occasionally send more samples than promised in
        // prepareToPlay, so work in chunks no bigger than maxBlockSize.
        for (int start = 0; start < total; start += maxBlockSize)
        {
            const int n = juce::jmin (maxBlockSize, total - start);
            juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), numChannels, start, n);

            measureEnvelope (chunk, n);

            for (auto t : audioOrder)
                if (auto* s = shapers[(size_t) toIndex (t)].get())
                    s->process (chunk, n, chunkTransport, envelopeBuffer.data());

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
    void measureEnvelope (const juce::AudioBuffer<float>& chunk, int n)
    {
        const int numChannels = chunk.getNumChannels();
        const float scale = numChannels > 0 ? 1.0f / (float) numChannels : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += chunk.getSample (ch, i);
            envelopeBuffer[(size_t) i] = envelopeFollower.process (mono * scale);
        }
    }

    std::array<std::unique_ptr<Shaper>, numShaperTypes> shapers;

    ChainOrder order {};          // message thread
    ChainOrder audioOrder {};     // audio thread
    RealtimeSync<ChainOrder> orderSync;

    EnvelopeFollower envelopeFollower;
    std::vector<float> envelopeBuffer;
    std::atomic<float>* envAttack = nullptr;
    std::atomic<float>* envRelease = nullptr;
    std::atomic<float>* envSensitivity = nullptr;

    double currentSampleRate = 44100.0;
    int maxBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperEngine)
};

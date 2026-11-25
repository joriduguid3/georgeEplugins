#include "Parameters/ParameterLayout.h"

/**
    Runs the full Shaper engine outside of a DAW.

    A tiny stand-in AudioProcessor owns the parameters, exactly like the real
    plugin does. We then feed audio through and check the output is sane.
*/
namespace
{
    struct TestProcessor : juce::AudioProcessor
    {
        TestProcessor() : apvts (*this, nullptr, "ShaperFaux", ParameterLayout::create()) {}

        const juce::String getName() const override { return "Test"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override { return 0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}

        juce::AudioProcessorValueTreeState apvts;
    };

    void setParam (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float normalised)
    {
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (normalised);
    }

    juce::AudioBuffer<float> makeNoise (int channels, int samples, juce::Random& rng, float level = 0.5f)
    {
        juce::AudioBuffer<float> b (channels, samples);
        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < samples; ++i)
                b.setSample (ch, i, (rng.nextFloat() * 2.0f - 1.0f) * level);
        return b;
    }

    bool isSane (const juce::AudioBuffer<float>& b, float limit = 8.0f)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float s = b.getSample (ch, i);
                if (! std::isfinite (s) || std::abs (s) > limit)
                    return false;
            }
        return true;
    }
}

struct EngineTests : juce::UnitTest
{
    EngineTests() : juce::UnitTest ("Engine", "ShaperFaux") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;
        constexpr int block = 256;
        juce::Random rng (1234);

        beginTest ("Every implemented Shaper produces finite output with random settings");
        {
            for (const auto& entry : ShaperRegistry::entries())
            {
                TestProcessor proc;
                ShaperEngine engine (proc.apvts);
                const auto* key = getInfo (entry.type).key;

                for (int trial = 0; trial < 8; ++trial)
                {
                    // Randomise every parameter that belongs to this Shaper.
                    for (auto* p : proc.getParameters())
                        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
                            if (withId->getParameterID().startsWith (juce::String (key) + "_"))
                                p->setValueNotifyingHost (rng.nextFloat());
                    setParam (proc.apvts, ParamIDs::forShaper (key, ParamIDs::ShaperSuffix::enabled), 1.0f);

                    engine.prepare (sr, block, 2);
                    TransportInfo t;
                    t.isPlaying = true;

                    bool ok = true;
                    for (int b = 0; b < 40; ++b)
                    {
                        auto buffer = makeNoise (2, block, rng);
                        engine.process (buffer, t);
                        t.ppqPosition += block * t.bpm / 60.0 / sr;
                        ok = ok && isSane (buffer);
                    }
                    expect (ok, juce::String (getInfo (entry.type).name) + " produced invalid output");
                }
            }
        }

        beginTest ("Oversized host blocks are processed in chunks");
        {
            TestProcessor proc;
            ShaperEngine engine (proc.apvts);
            engine.prepare (sr, 64, 2);
            auto buffer = makeNoise (2, 1000, rng);
            engine.process (buffer, {});
            expect (isSane (buffer));
        }

        beginTest ("VolumeShaper at full depth follows the shape");
        {
            TestProcessor proc;
            ShaperEngine engine (proc.apvts);
            setParam (proc.apvts, "vol_on", 1.0f);
            engine.getShaper (ShaperType::volume)->setShape (ModShape::flat (0.0f));   // always silent
            engine.prepare (sr, block, 2);

            juce::AudioBuffer<float> buffer (2, block);
            for (int b = 0; b < 20; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    juce::FloatVectorOperations::fill (buffer.getWritePointer (ch), 1.0f, block);
                engine.process (buffer, {});
            }
            expectLessThan (buffer.getMagnitude (0, block), 0.001f);
        }

        beginTest ("Chain order and shapes survive save/load");
        {
            TestProcessor proc;
            ShaperEngine engine (proc.apvts);
            engine.moveShaper (0, 5);
            engine.getShaper (ShaperType::volume)->setShape (ModShape::square());
            auto saved = engine.toValueTree();

            TestProcessor proc2;
            ShaperEngine engine2 (proc2.apvts);
            engine2.fromValueTree (saved);
            expect (engine2.getOrder() == engine.getOrder());
            expect (engine2.getShaper (ShaperType::volume)->getShape() == ModShape::square());
        }
    }
};

static EngineTests engineTests;

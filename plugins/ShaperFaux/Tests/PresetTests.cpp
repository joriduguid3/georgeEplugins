#include "Presets/FactoryPresets.h"
#include "TestProcessor.h"


struct FactoryPresetTests : juce::UnitTest
{
    FactoryPresetTests() : juce::UnitTest ("Factory presets", "ShaperFaux") {}

    void runTest() override
    {
        beginTest ("Every factory preset applies and the result processes cleanly");
        for (const auto& preset : FactoryPresets::all())
        {
            TestProcessor proc;
            ShaperEngine engine (proc.apvts);
            FactoryPresets::Builder builder { proc.apvts, engine };
            preset.apply (builder);

            engine.prepare (48000.0, 256, 2);
            TransportInfo t;
            t.isPlaying = true;
            juce::Random rng (7);
            bool ok = true;
            for (int b = 0; b < 50; ++b)
            {
                juce::AudioBuffer<float> buffer (2, 256);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 256; ++i)
                        buffer.setSample (ch, i, rng.nextFloat() - 0.5f);
                engine.process (buffer, t);
                t.ppqPosition += 256 * t.bpm / 60.0 / 48000.0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 256; ++i)
                        ok = ok && std::isfinite (buffer.getSample (ch, i));
            }
            expect (ok, preset.name);
        }
    }
};

static FactoryPresetTests factoryPresetTests;

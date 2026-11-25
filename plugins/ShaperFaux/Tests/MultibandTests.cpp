#include "Engine/MultibandSplitter.h"

struct MultibandTests : juce::UnitTest
{
    MultibandTests() : juce::UnitTest ("Multiband splitter", "ShaperFaux") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;
        constexpr int n = 4096;

        auto rmsOfSine = [&] (float freq, int bandToKeep) -> float
        {
            MultibandSplitter splitter;
            splitter.prepare (sr, n, 1);
            splitter.setCrossovers (200.0f, 2500.0f);

            juce::AudioBuffer<float> in (1, n);
            for (int i = 0; i < n; ++i)
                in.setSample (0, i, std::sin (juce::MathConstants<float>::twoPi * freq * (float) i / (float) sr));

            std::array<juce::AudioBuffer<float>, 3> bands;
            for (auto& b : bands)
                b.setSize (1, n);
            splitter.split (in, bands, n);

            if (bandToKeep < 0)   // sum of all bands
            {
                bands[0].addFrom (0, 0, bands[1], 0, 0, n);
                bands[0].addFrom (0, 0, bands[2], 0, 0, n);
                bandToKeep = 0;
            }
            return bands[(size_t) bandToKeep].getRMSLevel (0, n / 2, n / 2);   // skip the start-up transient
        };

        const float sineRms = std::sqrt (0.5f);

        beginTest ("Each band passes its own frequencies");
        expectGreaterThan (rmsOfSine (60.0f, 0), sineRms * 0.9f);
        expectGreaterThan (rmsOfSine (800.0f, 1), sineRms * 0.8f);
        expectGreaterThan (rmsOfSine (9000.0f, 2), sineRms * 0.9f);

        beginTest ("And rejects the others");
        expectLessThan (rmsOfSine (9000.0f, 0), sineRms * 0.05f);
        expectLessThan (rmsOfSine (60.0f, 2), sineRms * 0.05f);

        beginTest ("Bands sum back to the original level");
        for (float f : { 50.0f, 200.0f, 1000.0f, 2500.0f, 10000.0f })
            expectWithinAbsoluteError (rmsOfSine (f, -1), sineRms, 0.02f);
    }
};

static MultibandTests multibandTests;

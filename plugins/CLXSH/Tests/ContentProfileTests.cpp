#include <juce_core/juce_core.h>
#include "Dsp/ContentProfiles.h"
#include "Parameters/ParameterLayout.h"

struct ContentProfileTests : juce::UnitTest
{
    ContentProfileTests() : juce::UnitTest ("Content profiles", "CLXSH") {}

    void runTest() override
    {
        using namespace ContentProfiles;

        beginTest ("There is one profile per content type in the Content menu");
        expectEquals ((int) numTypes, ParameterLayout::contentNames.size());

        beginTest ("Every profile stays within 0..1 and has a region at full weight");
        for (int t = 0; t < numTypes; ++t)
        {
            const auto w = weighting (t);
            float peak = 0.0f;
            for (auto v : w)
            {
                expect (v >= 0.0f && v <= 1.0f);
                peak = juce::jmax (peak, v);
            }
            expectWithinAbsoluteError (peak, 1.0f, 0.02f, ParameterLayout::contentNames[t]);
        }

        beginTest ("Profiles put their weight where the source lives");
        auto at = [] (int type, float hz) { return LogBands::valueAt (weighting (type), hz); };
        expect (at (kick, 60.0f) > 0.9f, "kick thump");
        expect (at (kick, 600.0f) < 0.2f, "kick has little low-mid");
        expect (at (kick, 3500.0f) > at (kick, 1000.0f), "kick beater click");
        expect (at (bass, 80.0f) > 0.9f && at (bass, 5000.0f) < 0.05f, "bass is low");
        expect (at (vocals, 2500.0f) > 0.9f && at (vocals, 60.0f) < 0.05f, "vocal presence, no rumble");
        expect (at (dialogue, 2000.0f) > at (dialogue, 200.0f), "speech intelligibility region");
        expect (at (snare, 220.0f) > 0.9f, "snare body");
        expect (at (fullRange, 1000.0f) > 0.99f && at (fullRange, 100.0f) > 0.99f, "full range is flat");

        beginTest ("Out-of-range types fall back safely");
        expect (weighting (-3) == weighting (0));
        expect (weighting (99) == weighting (numTypes - 1));
    }
};

static ContentProfileTests contentProfileTests;

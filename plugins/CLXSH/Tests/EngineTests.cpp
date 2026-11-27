#include <juce_dsp/juce_dsp.h>
#include "Dsp/SeparationEngine.h"

/**
    End-to-end tests of the separation engine on synthetic signals: tones on
    the main input, a tone (or nothing) on the sidechain.
*/
struct EngineTests : juce::UnitTest
{
    EngineTests() : juce::UnitTest ("Separation engine", "CLXSH") {}

    static constexpr double sampleRate = 48000.0;
    static constexpr int blockSize = 256;

    static float sine (double hz, int i, float amp = 1.0f)
    {
        return amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sampleRate);
    }

    struct Run
    {
        std::vector<float> outL, outR, dryL;
    };

    /** Runs `seconds` of audio. mainFn(i) gives the main input, scFn(i) the
        sidechain (or pass no scFn for "no sidechain connected"). */
    template <typename MainFn, typename ScFn>
    static Run run (SeparationEngine& engine, float seconds, MainFn mainFn, ScFn scFn, bool withSidechain = true)
    {
        juce::AudioBuffer<float> main (2, blockSize), dry (2, blockSize);
        std::vector<float> sc ((size_t) blockSize);
        Run r;
        const int total = (int) (seconds * sampleRate);
        for (int start = 0; start < total; start += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float x = mainFn (start + i);
                main.setSample (0, i, x);
                main.setSample (1, i, x);
                sc[(size_t) i] = scFn (start + i);
            }
            engine.process (main.getArrayOfWritePointers(), withSidechain ? sc.data() : nullptr,
                            dry.getArrayOfWritePointers(), blockSize);
            for (int i = 0; i < blockSize; ++i)
            {
                r.outL.push_back (main.getSample (0, i));
                r.outR.push_back (main.getSample (1, i));
                r.dryL.push_back (dry.getSample (0, i));
            }
        }
        return r;
    }

    /** Level (dB) of one frequency in x between two times (Goertzel). */
    static float levelDb (const std::vector<float>& x, double hz, float fromSec, float toSec)
    {
        const int a = (int) (fromSec * sampleRate), b = (int) (toSec * sampleRate);
        const double w = juce::MathConstants<double>::twoPi * hz / sampleRate;
        double s1 = 0, s2 = 0;
        for (int i = a; i < b; ++i)
        {
            const double s0 = x[(size_t) i] + 2.0 * std::cos (w) * s1 - s2;
            s2 = s1; s1 = s0;
        }
        const double amp = std::sqrt (s1 * s1 + s2 * s2 - 2.0 * std::cos (w) * s1 * s2) * 2.0 / (b - a);
        return juce::Decibels::gainToDecibels ((float) amp, -150.0f);
    }

    static SeparationEngine::Settings settingsFor (int content, float reductionDb = 12.0f)
    {
        SeparationEngine::Settings s;
        s.content = content;
        s.reductionDb = reductionDb;
        s.attackMs = 5.0f;
        s.releaseMs = 100.0f;
        return s;
    }

    void runTest() override
    {
        auto twoTones = [] (int i) { return sine (80.0, i, 0.3f) + sine (2000.0, i, 0.3f); };

        beginTest ("Without a sidechain the output is the input, just delayed");
        {
            SeparationEngine engine;
            engine.applySettings (settingsFor (ContentProfiles::fullRange));
            engine.prepare (sampleRate, 2);
            expectEquals (engine.getLatencySamples(), 2048);
            auto r = run (engine, 1.0f, twoTones, [] (int) { return 0.0f; }, false);
            float maxErr = 0.0f, maxDryErr = 0.0f;
            for (int i = 4096; i < (int) r.outL.size(); ++i)
            {
                maxErr = juce::jmax (maxErr, std::abs (r.outL[(size_t) i] - twoTones (i - 2048)));
                maxDryErr = juce::jmax (maxDryErr, std::abs (r.dryL[(size_t) i] - twoTones (i - 2048)));
            }
            expectLessThan (maxErr, 1.0e-4f);
            expectLessThan (maxDryErr, 1.0e-6f);
        }

        beginTest ("Kick on the sidechain ducks the bass, not the mids");
        {
            SeparationEngine engine;
            engine.applySettings (settingsFor (ContentProfiles::kick));
            engine.prepare (sampleRate, 2);
            // Kick: a 60 Hz burst for the first 0.25 s of every second
            auto kick = [] (int i) { return (i % (int) sampleRate) < (int) (0.25 * sampleRate) ? sine (60.0, i, 0.8f) : 0.0f; };
            auto r = run (engine, 3.0f, twoTones, kick);

            // Output is 2048 samples (~43 ms) late; look inside the 2nd and 3rd kick
            const float lowDuring  = levelDb (r.outL, 80.0, 2.10f, 2.25f);
            const float lowBetween = levelDb (r.outL, 80.0, 2.70f, 2.95f);
            const float midDuring  = levelDb (r.outL, 2000.0, 2.10f, 2.25f);
            const float ref = juce::Decibels::gainToDecibels (0.3f);
            logMessage ("80 Hz during kick " + juce::String (lowDuring - ref, 1) + " dB, between "
                        + juce::String (lowBetween - ref, 1) + " dB; 2 kHz during kick " + juce::String (midDuring - ref, 1) + " dB");
            expectLessThan (lowDuring - ref, -6.0f, "bass reduced while the kick plays");
            expectGreaterThan (lowBetween - ref, -1.0f, "bass back between kicks");
            expectGreaterThan (midDuring - ref, -1.0f, "mids untouched");
        }

        beginTest ("A vocal-like sidechain carves the mids, and only where it sings");
        {
            SeparationEngine engine;
            engine.applySettings (settingsFor (ContentProfiles::vocals));
            engine.prepare (sampleRate, 2);
            auto vocal = [] (int i) { return sine (2000.0, i, 0.3f) + sine (1000.0, i, 0.15f); };
            auto r = run (engine, 1.5f, twoTones, vocal);
            const float ref = juce::Decibels::gainToDecibels (0.3f);
            const float mid = levelDb (r.outL, 2000.0, 1.0f, 1.5f) - ref;
            const float low = levelDb (r.outL, 80.0, 1.0f, 1.5f) - ref;
            logMessage ("2 kHz " + juce::String (mid, 1) + " dB, 80 Hz " + juce::String (low, 1) + " dB");
            expectLessThan (mid, -8.0f);
            expectGreaterThan (low, -0.5f);
            expect (engine.getReductionDb()[(size_t) juce::roundToInt (LogBands::positionOf (2000.0f))] > 8.0f);
        }

        beginTest ("A band amount of 0 % switches that band off");
        {
            auto s = settingsFor (ContentProfiles::vocals);
            s.bandAmounts = { 1.0f, 1.0f, 0.0f, 1.0f };   // High-Mid (800 Hz .. 5 kHz) off
            SeparationEngine engine;
            engine.applySettings (s);
            engine.prepare (sampleRate, 2);
            auto r = run (engine, 1.5f, twoTones, [] (int i) { return sine (2000.0, i, 0.3f); });
            expectGreaterThan (levelDb (r.outL, 2000.0, 1.0f, 1.5f) - juce::Decibels::gainToDecibels (0.3f), -0.5f);
        }

        beginTest ("Lower precision spreads the cut wider");
        {
            auto reductionAt = [&] (float precision, float hz)
            {
                auto s = settingsFor (ContentProfiles::fullRange);
                s.precision = precision;
                SeparationEngine engine;
                engine.applySettings (s);
                engine.prepare (sampleRate, 2);
                run (engine, 1.0f, twoTones, [] (int i) { return sine (1000.0, i, 0.3f); });
                return LogBands::valueAt (engine.getReductionDb(), hz);
            };
            const float wideOctaveAway = reductionAt (0.0f, 2000.0f), narrowOctaveAway = reductionAt (1.0f, 2000.0f);
            const float wideCentre = reductionAt (0.0f, 1000.0f), narrowCentre = reductionAt (1.0f, 1000.0f);
            logMessage ("1 octave from the conflict: " + juce::String (wideOctaveAway, 1) + " dB (precision 0) vs "
                        + juce::String (narrowOctaveAway, 1) + " dB (precision 100)");
            expectGreaterThan (wideOctaveAway, narrowOctaveAway + 3.0f);
            expectWithinAbsoluteError (wideCentre, narrowCentre, 1.5f);
        }

        beginTest ("Steady mode holds the cut through short gaps; Dynamic lets go");
        {
            // Sidechain plays for 1 s, then stops
            auto phrase = [] (int i) { return i < (int) sampleRate ? sine (2000.0, i, 0.3f) : 0.0f; };
            auto cutAfterStop = [&] (bool steady, float seconds)
            {
                auto s = settingsFor (ContentProfiles::vocals);
                s.steady = steady;
                SeparationEngine engine;
                engine.applySettings (s);
                engine.prepare (sampleRate, 2);
                run (engine, 1.0f + seconds, twoTones, phrase);
                return LogBands::valueAt (engine.getReductionDb(), 2000.0f);
            };
            expectGreaterThan (cutAfterStop (true, 1.0f), 8.0f, "steady: still cutting 1 s after the phrase");
            expectLessThan (cutAfterStop (false, 1.0f), 0.5f, "dynamic: released");
            expectLessThan (cutAfterStop (true, 3.5f), 0.5f, "steady: released after the hold");
        }

        beginTest ("Channel amounts (Balance) scale the cut per channel");
        {
            auto s = settingsFor (ContentProfiles::vocals);
            s.channelAmount = { 1.0f, 0.0f };
            SeparationEngine engine;
            engine.applySettings (s);
            engine.prepare (sampleRate, 2);
            auto r = run (engine, 1.5f, twoTones, [] (int i) { return sine (2000.0, i, 0.3f); });
            const float ref = juce::Decibels::gainToDecibels (0.3f);
            expectLessThan (levelDb (r.outL, 2000.0, 1.0f, 1.5f) - ref, -8.0f);
            expectGreaterThan (levelDb (r.outR, 2000.0, 1.0f, 1.5f) - ref, -0.2f);
        }

        beginTest ("A learned profile replaces the content curve");
        {
            SeparationEngine engine;
            engine.applySettings (settingsFor (ContentProfiles::fullRange));
            engine.prepare (sampleRate, 2);
            SeparationEngine::Curve onlyLows {};
            for (int k = 0; k < LogBands::numBands; ++k)
                onlyLows[(size_t) k] = LogBands::centreHz (k) < 300.0f ? 1.0f : 0.0f;
            engine.setLearnedProfile (&onlyLows);
            auto r = run (engine, 1.5f, twoTones, [] (int i) { return sine (2000.0, i, 0.3f) + sine (80.0, i, 0.3f); });
            const float ref = juce::Decibels::gainToDecibels (0.3f);
            expect (engine.isUsingLearnedProfile());
            expectGreaterThan (levelDb (r.outL, 2000.0, 1.0f, 1.5f) - ref, -0.5f, "not in the profile: untouched");
            expectLessThan (levelDb (r.outL, 80.0, 1.0f, 1.5f) - ref, -6.0f, "in the profile: reduced");
        }
    }
};

static EngineTests engineTests;

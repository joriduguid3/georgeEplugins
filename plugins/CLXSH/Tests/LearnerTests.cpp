#include <juce_dsp/juce_dsp.h>
#include "Dsp/SeparationEngine.h"

struct LearnerTests : juce::UnitTest
{
    LearnerTests() : juce::UnitTest ("Learn", "CLXSH") {}

    using Curve = LogBands::Curve;

    /** Band levels in dB with a few tones at given levels, and a floor. */
    static Curve spectrum (std::initializer_list<std::pair<float, float>> tones, float floorDb = -100.0f)
    {
        Curve c;
        c.fill (floorDb);
        for (auto [hz, db] : tones)
            c[(size_t) juce::roundToInt (LogBands::positionOf (hz))] = db;
        return c;
    }

    void runTest() override
    {
        const auto flat = ContentProfiles::weighting (ContentProfiles::fullRange);
        const float frame = 0.01f;

        beginTest ("The profile peaks where both signals have energy");
        {
            const auto sc = spectrum ({ { 300.0f, -20.0f }, { 1000.0f, -15.0f }, { 2500.0f, -15.0f } });
            const auto main = spectrum ({ { 80.0f, -12.0f }, { 1000.0f, -15.0f }, { 5000.0f, -20.0f } });
            Curve profile;
            expect (Learner::computeProfile (sc, main, flat, profile));
            auto at = [&] (float hz) { return LogBands::valueAt (profile, hz); };
            expectWithinAbsoluteError (at (1000.0f), 1.0f, 0.05f, "shared region = deepest");
            expect (at (2500.0f) < 0.5f && at (2500.0f) > 0.1f, "sidechain only: a little");
            expect (at (80.0f) < 0.02f, "main only: nothing");
            expect (at (5000.0f) < 0.02f, "main only: nothing");
        }

        beginTest ("The content weighting keeps irrelevant regions out");
        {
            const auto sc = spectrum ({ { 60.0f, -10.0f }, { 2000.0f, -15.0f } });   // rumble + voice
            const auto main = spectrum ({ { 60.0f, -10.0f }, { 2000.0f, -15.0f } });
            Curve profile;
            expect (Learner::computeProfile (sc, main, ContentProfiles::weighting (ContentProfiles::vocals), profile));
            expect (LogBands::valueAt (profile, 60.0f) < 0.02f);
            expectWithinAbsoluteError (LogBands::valueAt (profile, 2000.0f), 1.0f, 0.05f);
        }

        beginTest ("Silence on the sidechain doesn't count towards the learn time");
        {
            Learner learner;
            learner.start();
            const auto silent = spectrum ({}, -120.0f);
            const auto voice = spectrum ({ { 1000.0f, -20.0f } });
            for (int i = 0; i < 1000; ++i)
                expect (! learner.addFrame (silent, voice, frame, flat));
            expectEquals (learner.getProgress(), 0.0f);
            expect (learner.isActive());

            int framesToFinish = 0;
            while (! learner.addFrame (voice, voice, frame, flat) && framesToFinish < 10000)
                ++framesToFinish;
            expectWithinAbsoluteError ((float) (framesToFinish + 1) * frame, Learner::targetSeconds, 0.02f);
            expect (! learner.isActive());
            expectWithinAbsoluteError (LogBands::valueAt (learner.getResult(), 1000.0f), 1.0f, 0.05f);
        }

        beginTest ("Stopping early needs at least a second of sidechain");
        {
            Learner learner;
            learner.start();
            const auto voice = spectrum ({ { 1000.0f, -20.0f } });
            for (int i = 0; i < 50; ++i)
                learner.addFrame (voice, voice, frame, flat);
            expect (! learner.finish (flat), "0.5 s is not enough");
            expect (! learner.isActive());

            learner.start();
            for (int i = 0; i < 150; ++i)
                learner.addFrame (voice, voice, frame, flat);
            expect (learner.finish (flat), "1.5 s is");
        }

        beginTest ("Learning through the engine switches it to the learned profile");
        {
            constexpr double sr = 48000.0;
            SeparationEngine engine;
            SeparationEngine::Settings s;
            s.content = ContentProfiles::fullRange;
            engine.applySettings (s);
            engine.prepare (sr, 1);
            engine.startLearning();

            juce::AudioBuffer<float> main (1, 512), dry (1, 512);
            std::vector<float> sc (512);
            int n = 0;
            while (engine.isLearning() && n < (int) (sr * 10))
            {
                for (int i = 0; i < 512; ++i, ++n)
                {
                    const double t = (double) n / sr;
                    main.setSample (0, i, 0.3f * (float) (std::sin (juce::MathConstants<double>::twoPi * 500.0 * t)
                                                          + std::sin (juce::MathConstants<double>::twoPi * 4000.0 * t)));
                    sc[(size_t) i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 500.0 * t);
                }
                engine.process (main.getArrayOfWritePointers(), sc.data(), dry.getArrayOfWritePointers(), 512);
            }
            expect (! engine.isLearning());
            expectEquals (engine.getLearnCount(), 1);
            expect (engine.isUsingLearnedProfile());
            expectWithinAbsoluteError (n / sr, (double) Learner::targetSeconds, 0.1);
            expectGreaterThan (LogBands::valueAt (engine.getProfile(), 500.0f), 0.9f);
            expectLessThan (LogBands::valueAt (engine.getProfile(), 4000.0f), 0.05f);
        }
    }
};

static LearnerTests learnerTests;

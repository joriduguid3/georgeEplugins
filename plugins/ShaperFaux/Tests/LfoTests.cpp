#include "Modulation/Lfo.h"

struct LfoTests : juce::UnitTest
{
    LfoTests() : juce::UnitTest ("Lfo", "ShaperFaux") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;

        beginTest ("Synced 1/4 at 120 BPM takes half a second per cycle");
        {
            Lfo lfo;
            lfo.prepare (sr);
            lfo.setSynced (true);
            lfo.setDivision (TempoDivisions::defaultIndex);   // 1/4
            TransportInfo t;
            t.bpm = 120.0;
            lfo.beginBlock (t);
            expectWithinAbsoluteError (lfo.samplesPerCycle(), 24000.0, 0.01);
        }

        beginTest ("Locks to song position while playing");
        {
            Lfo lfo;
            lfo.prepare (sr);
            lfo.setDivision (TempoDivisions::defaultIndex);
            TransportInfo t;
            t.isPlaying = true;
            t.ppqPosition = 10.25;   // a quarter of the way through a beat
            lfo.beginBlock (t);
            expectWithinAbsoluteError (lfo.next(), 0.25f, 1e-5f);
        }

        beginTest ("Bars use the time signature");
        {
            expectWithinAbsoluteError (TempoDivisions::lengthInQuarterNotes (3, 3.0), 3.0, 1e-9);   // 1 bar of 3/4
            expectWithinAbsoluteError (TempoDivisions::lengthInQuarterNotes (9, 4.0), 2.0 / 3.0, 1e-9); // 1/4T
        }

        beginTest ("Free mode runs in Hz");
        {
            Lfo lfo;
            lfo.prepare (sr);
            lfo.setSynced (false);
            lfo.setRateHz (2.0f);
            lfo.beginBlock ({});
            for (int i = 0; i < 6000; ++i)
                lfo.next();
            expectWithinAbsoluteError (lfo.current(), 0.25f, 1e-4f);
        }

        beginTest ("Retrigger restarts the cycle");
        {
            Lfo lfo;
            lfo.prepare (sr);
            lfo.setSynced (false);
            lfo.setRateHz (5.0f);
            lfo.beginBlock ({});
            for (int i = 0; i < 1234; ++i)
                lfo.next();
            lfo.retrigger();
            expectEquals (lfo.next(), 0.0f);
        }
    }
};

static LfoTests lfoTests;

struct LfoOneShotTests : juce::UnitTest
{
    LfoOneShotTests() : juce::UnitTest ("Lfo one-shot", "ShaperFaux") {}

    void runTest() override
    {
        beginTest ("One-shot holds at the end until retriggered");
        Lfo lfo;
        lfo.prepare (1000.0);
        lfo.setSynced (false);
        lfo.setRateHz (10.0f);     // 100 samples per cycle
        lfo.setLooping (false);
        lfo.reset();
        lfo.beginBlock ({});

        expectEquals (lfo.next(), 1.0f);   // idle until first trigger
        lfo.retrigger();
        expectEquals (lfo.next(), 0.0f);
        for (int i = 0; i < 150; ++i)
            lfo.next();
        expectEquals (lfo.next(), 1.0f);   // finished, holding
        lfo.retrigger();
        expectLessThan (lfo.next(), 0.01f);
    }
};

static LfoOneShotTests lfoOneShotTests;

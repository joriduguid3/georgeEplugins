#include <juce_core/juce_core.h>
#include "Dsp/LogBands.h"

struct LogBandsTests : juce::UnitTest
{
    LogBandsTests() : juce::UnitTest ("Log bands", "CLXSH") {}

    void runTest() override
    {
        using namespace LogBands;

        beginTest ("The grid runs from 20 Hz to 20 kHz, about 12 bands per octave");
        expectWithinAbsoluteError (centreHz (0), 20.0f, 0.01f);
        expectWithinAbsoluteError (centreHz (numBands - 1), 20000.0f, 1.0f);
        expectWithinAbsoluteError (1.0f / bandWidthOctaves(), 12.0f, 0.1f);
        for (int k = 1; k < numBands; ++k)
            expect (centreHz (k) > centreHz (k - 1));

        beginTest ("positionOf is the inverse of centreHz");
        for (int k = 0; k < numBands; k += 7)
            expectWithinAbsoluteError (positionOf (centreHz (k)), (float) k, 0.001f);

        beginTest ("Smoothing keeps a flat curve flat and spreads a spike");
        Curve flat;
        flat.fill (0.7f);
        for (auto v : smooth (flat, 1.0f))
            expectWithinAbsoluteError (v, 0.7f, 1.0e-5f);

        Curve spike {};
        spike[60] = 1.0f;
        const auto wide = smooth (spike, 2.0f), narrow = smooth (spike, 0.25f);
        expect (wide[60] < narrow[60], "a wider kernel lowers the peak");
        expect (wide[72] > narrow[72], "a wider kernel reaches further (1 octave away)");
        // Full width at half maximum: one octave either side of 2 octaves wide
        expectWithinAbsoluteError (wide[60 + 12] / wide[60], 0.5f, 0.05f);

        beginTest ("The four band weights add up to 1 everywhere");
        const std::array<float, 3> xovers { 120.0f, 800.0f, 5000.0f };
        for (float hz = 20.0f; hz < 20000.0f; hz *= 1.07f)
        {
            float sum = 0.0f;
            for (int b = 0; b < numUserBands; ++b)
                sum += userBandWeight (b, hz, xovers);
            expectWithinAbsoluteError (sum, 1.0f, 1.0e-5f);
        }
        expectWithinAbsoluteError (userBandWeight (0, 50.0f, xovers), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (userBandWeight (1, 300.0f, xovers), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (userBandWeight (2, 2000.0f, xovers), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (userBandWeight (3, 10000.0f, xovers), 1.0f, 1.0e-6f);
        expectWithinAbsoluteError (userBandWeight (1, 800.0f, xovers), 0.5f, 1.0e-5f);

        beginTest ("The band curve blends the four amounts");
        const auto curve = userBandCurve ({ 0.0f, 1.0f, 2.0f, 0.5f }, xovers);
        expectWithinAbsoluteError (valueAt (curve, 40.0f), 0.0f, 1.0e-5f);
        expectWithinAbsoluteError (valueAt (curve, 300.0f), 1.0f, 0.01f);
        expectWithinAbsoluteError (valueAt (curve, 2000.0f), 2.0f, 0.01f);
        expectWithinAbsoluteError (valueAt (curve, 12000.0f), 0.5f, 0.01f);

        beginTest ("Bin map: band power of white-ish input, and band -> bin curve");
        BinMap map;
        map.prepare (48000.0, 2048);
        expectEquals (map.getNumBins(), 1025);
        std::vector<float> power ((size_t) map.getNumBins(), 2.0f);
        Curve bands {};
        map.bandPower (power.data(), bands);
        for (auto v : bands)
            expectWithinAbsoluteError (v, 2.0f, 1.0e-5f);

        Curve ramp {};
        for (int k = 0; k < numBands; ++k)
            ramp[(size_t) k] = (float) k;
        std::vector<float> perBin ((size_t) map.getNumBins());
        map.binCurve (ramp, perBin.data());
        const int bin1k = juce::roundToInt (1000.0f / map.getBinHz());
        expectWithinAbsoluteError (perBin[(size_t) bin1k], positionOf ((float) bin1k * map.getBinHz()), 1.0e-3f);
    }
};

static LogBandsTests logBandsTests;

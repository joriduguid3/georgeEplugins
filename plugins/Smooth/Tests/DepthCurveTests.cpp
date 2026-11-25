#include <juce_core/juce_core.h>
#include "Dsp/DepthCurve.h"

struct DepthCurveTests : juce::UnitTest
{
    DepthCurveTests() : juce::UnitTest ("Depth curve", "Smooth") {}

    static DepthCurve::Band band (DepthCurve::BandType type, float freq, float sens, float width = 2.0f)
    {
        DepthCurve::Band b;
        b.active = true;
        b.type = type;
        b.freq = freq;
        b.sens = sens;
        b.width = width;
        return b;
    }

    void runTest() override
    {
        using T = DepthCurve::BandType;
        DepthCurve::Bands bands {};

        beginTest ("No bands = flat curve");
        expectEquals (DepthCurve::totalDb (bands, 1000.0f), 0.0f);

        beginTest ("Bell peaks at its frequency and is half height at the width edges");
        auto bell = band (T::bell, 1000.0f, 12.0f, 2.0f);
        expectWithinAbsoluteError (DepthCurve::bandDb (bell, 1000.0f), 12.0f, 0.01f);
        expectWithinAbsoluteError (DepthCurve::bandDb (bell, 2000.0f), 6.0f, 0.1f);
        expectWithinAbsoluteError (DepthCurve::bandDb (bell, 500.0f), 6.0f, 0.1f);

        beginTest ("Cuts: pass side ~0 dB, cut side very low");
        auto lowCut = band (T::lowCut, 200.0f, 0.0f, 1.0f);
        expectWithinAbsoluteError (DepthCurve::bandDb (lowCut, 2000.0f), 0.0f, 0.1f);
        expect (DepthCurve::bandDb (lowCut, 50.0f) < -40.0f);
        auto highCut = band (T::highCut, 5000.0f, 0.0f, 1.0f);
        expect (DepthCurve::bandDb (highCut, 20000.0f) < -40.0f);
        expectWithinAbsoluteError (DepthCurve::bandDb (highCut, 500.0f), 0.0f, 0.1f);

        beginTest ("Shelves and tilt");
        expectWithinAbsoluteError (DepthCurve::bandDb (band (T::lowShelf, 300.0f, 6.0f, 1.0f), 30.0f), 6.0f, 0.1f);
        expectWithinAbsoluteError (DepthCurve::bandDb (band (T::highShelf, 3000.0f, 6.0f, 1.0f), 30.0f), 0.0f, 0.1f);
        expect (DepthCurve::bandDb (band (T::tilt, 1000.0f, 6.0f), 10000.0f) > 4.0f);
        expect (DepthCurve::bandDb (band (T::tilt, 1000.0f, 6.0f), 100.0f) < -4.0f);

        beginTest ("Band pass keeps the middle, band reject removes it");
        auto bp = band (T::bandPass, 1000.0f, 0.0f, 2.0f);
        expect (DepthCurve::bandDb (bp, 1000.0f) > -1.0f);
        expect (DepthCurve::bandDb (bp, 50.0f) < -20.0f);
        auto br = band (T::bandReject, 1000.0f, 0.0f, 1.0f);
        expect (DepthCurve::bandDb (br, 1000.0f) < -50.0f);
        expect (DepthCurve::bandDb (br, 4000.0f) > -1.0f);

        beginTest ("Disabled bands don't count; focus picks a channel");
        bands[0] = bell;
        expectWithinAbsoluteError (DepthCurve::totalDb (bands, 1000.0f), 12.0f, 0.01f);
        bands[0].enabled = false;
        expectEquals (DepthCurve::totalDb (bands, 1000.0f), 0.0f);
        bands[0].enabled = true;
        bands[0].focus = 1.0f;   // right/side only
        expectEquals (DepthCurve::totalDb (bands, 1000.0f, 0), 0.0f);
        expectWithinAbsoluteError (DepthCurve::totalDb (bands, 1000.0f, 1), 12.0f, 0.01f);

        beginTest ("Scale: cut regions become exactly zero");
        bands[0] = lowCut;
        std::vector<float> scale (1025);
        DepthCurve::computeScale (bands, -1, 48000.0f / 2048.0f, scale.data(), 1025);
        expectEquals (scale[1], 0.0f);
        expectWithinAbsoluteError (scale[500], 1.0f, 0.02f);
    }
};

static DepthCurveTests depthCurveTests;

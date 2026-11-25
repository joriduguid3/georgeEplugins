#include <juce_core/juce_core.h>
#include "Dsp/SpectralTools.h"

struct SpectralToolsTests : juce::UnitTest
{
    SpectralToolsTests() : juce::UnitTest ("Spectral tools", "Smooth") {}

    void runTest() override
    {
        beginTest ("Tilt position spans -1 .. +1 across the audio band");
        expectWithinAbsoluteError (Spectral::tiltPosition (20.0f), -1.0f, 0.01f);
        expectWithinAbsoluteError (Spectral::tiltPosition (632.46f), 0.0f, 0.01f);
        expectWithinAbsoluteError (Spectral::tiltPosition (20000.0f), 1.0f, 0.01f);

        beginTest ("FFT size follows the sample rate");
        expectEquals (Spectral::fftOrderForSampleRate (48000.0), 11);
        expectEquals (Spectral::fftOrderForSampleRate (96000.0), 12);
        expectEquals (Spectral::fftOrderForSampleRate (192000.0), 13);

        beginTest ("Smoothing keeps a flat spectrum flat");
        Spectral::OctaveSmoother smoother;
        smoother.prepare (1025);
        smoother.setWidths ([] (int) { return 1.0f; });
        std::vector<float> in (1025, -40.0f), out (1025);
        smoother.process (in.data(), out.data());
        for (auto v : out)
            expectWithinAbsoluteError (v, -40.0f, 1.0e-4f);

        beginTest ("A peak is spread wider at high frequencies than at low ones");
        auto spread = [&] (int bin)
        {
            std::fill (in.begin(), in.end(), 0.0f);
            in[(size_t) bin] = 1.0f;
            smoother.process (in.data(), out.data());
            int touched = 0;
            for (auto v : out)
                touched += v > 0.0f ? 1 : 0;
            return touched;
        };
        expect (spread (800) > spread (50) * 4);
    }
};

static SpectralToolsTests spectralToolsTests;

#include <juce_dsp/juce_dsp.h>
#include "Dsp/FilterDesigner.h"
#include "Dsp/TimeVaryingFir.h"

struct DynamicFilterTests : juce::UnitTest
{
    DynamicFilterTests() : juce::UnitTest ("Dynamic filter", "Smooth") {}

    static constexpr int order = 11, fftSize = 1 << order, numBins = fftSize / 2 + 1, firLength = fftSize / 2;

    /** Magnitude (dB) of an impulse response at FFT bin k. */
    static float responseDb (const std::vector<float>& h, int k)
    {
        std::complex<double> sum;
        for (size_t n = 0; n < h.size(); ++n)
            sum += (double) h[n] * std::polar (1.0, -juce::MathConstants<double>::twoPi * (double) k * (double) n / fftSize);
        return Spectral::gainToDb ((float) std::abs (sum));
    }

    void runTest() override
    {
        FilterDesigner designer;
        designer.prepare (order, firLength);
        std::vector<float> h ((size_t) firLength);

        // A broad 12 dB cut centred on bin 100 (about 2.3 kHz at 48 kHz)
        std::vector<float> curve ((size_t) numBins);
        for (int k = 0; k < numBins; ++k)
            curve[(size_t) k] = -12.0f * std::exp (-0.5f * juce::square (((float) k - 100.0f) / 12.0f));

        beginTest ("A flat curve gives an identity filter");
        std::vector<float> flat ((size_t) numBins, 0.0f);
        expect (designer.design (flat.data(), false, h.data()));
        expectEquals (h[0], 1.0f);

        for (bool linear : { false, true })
        {
            beginTest (juce::String (linear ? "Linear" : "Minimum") + " phase matches the requested curve");
            expect (! designer.design (curve.data(), linear, h.data()));
            expectWithinAbsoluteError (responseDb (h, 100), -12.0f, 1.0f);
            expectWithinAbsoluteError (responseDb (h, 300), 0.0f, 0.3f);
            expectWithinAbsoluteError (responseDb (h, 20), 0.0f, 0.3f);
        }

        beginTest ("Minimum phase puts its energy at the start");
        designer.design (curve.data(), false, h.data());
        double early = 0, total = 0;
        for (int i = 0; i < firLength; ++i)
        {
            total += h[(size_t) i] * h[(size_t) i];
            if (i < firLength / 8)
                early += h[(size_t) i] * h[(size_t) i];
        }
        expect (early / total > 0.95);

        beginTest ("Identity filters pass audio through with the right delay");
        TimeVaryingFir fir;
        fir.prepare (firLength);
        fir.setLength (firLength, designer.getLinearPhaseDelay());
        const int delay = designer.getLinearPhaseDelay();
        float delayedOutput = 0.0f;
        for (int n = 0; n <= delay; ++n)
            delayedOutput = fir.processSample (n == 0 ? 1.0f : 0.0f);
        expectEquals (delayedOutput, 1.0f);

        beginTest ("Switching filters is click-free");
        fir.setLength (firLength, 0);
        float last = 0.0f, biggestJump = 0.0f;
        for (int n = 0; n < 20000; ++n)
        {
            if (n % 256 == 0)
            {
                const bool cut = (n / 256) % 2 == 0;
                std::fill (flat.begin(), flat.end(), 0.0f);
                const bool identity = designer.design (cut ? curve.data() : flat.data(), false, h.data());
                fir.setFilter (h.data(), identity, 0, 256);
            }
            const float x = std::sin ((float) n * 0.3f);   // ~2.3 kHz, right in the cut
            const float y = fir.processSample (x);
            if (n > 2000)
                biggestJump = juce::jmax (biggestJump, std::abs (y - last));
            last = y;
        }
        expect (biggestJump < 0.35f, "largest sample step " + juce::String (biggestJump));
    }
};

static DynamicFilterTests dynamicFilterTests;

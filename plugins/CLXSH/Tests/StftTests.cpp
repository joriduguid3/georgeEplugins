#include <juce_dsp/juce_dsp.h>
#include "Dsp/Stft.h"

struct StftTests : juce::UnitTest
{
    StftTests() : juce::UnitTest ("STFT", "CLXSH") {}

    void runTest() override
    {
        constexpr int order = 11, size = 1 << order;

        beginTest ("An untouched spectrum comes back exactly, delayed by the FFT size");
        {
            Stft stft;
            stft.prepare (order, 2, 1);
            expectEquals (stft.getLatencySamples(), size);
            expectEquals (stft.getHopSize(), size / 4);

            juce::Random rng (7);
            const int total = size * 6;
            std::vector<float> in ((size_t) total), outL ((size_t) total), outR ((size_t) total), sc ((size_t) total);
            for (auto& v : in) v = rng.nextFloat() * 2.0f - 1.0f;
            outL = in;
            for (int i = 0; i < total; ++i) outR[(size_t) i] = -0.5f * in[(size_t) i];

            int frames = 0;
            // Odd block sizes, to make sure frames don't depend on how the host chops the audio
            for (int start = 0; start < total;)
            {
                const int n = juce::jmin (total - start, 37 + (start % 300));
                float* main[] = { outL.data() + start, outR.data() + start };
                const float* analysis[] = { sc.data() + start };
                stft.process (main, analysis, n, [&frames] (Stft&) { ++frames; });
                start += n;
            }
            expectEquals (frames, total / (size / 4));

            float maxErr = 0.0f;
            for (int i = size * 2; i < total; ++i)   // after the window has filled up
            {
                maxErr = juce::jmax (maxErr, std::abs (outL[(size_t) i] - in[(size_t) (i - size)]));
                maxErr = juce::jmax (maxErr, std::abs (outR[(size_t) i] + 0.5f * in[(size_t) (i - size)]));
            }
            expectLessThan (maxErr, 1.0e-4f);
        }

        beginTest ("Zeroing a range of bins removes those frequencies, and only those");
        {
            Stft stft;
            stft.prepare (order, 1, 0);
            const double sr = 48000.0;
            const int total = size * 8;
            std::vector<float> x ((size_t) total);
            auto sine = [sr] (double hz, int i) { return (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr); };
            for (int i = 0; i < total; ++i)
                x[(size_t) i] = sine (100.0, i) + sine (3000.0, i);

            const float binHz = (float) sr / (float) size;
            for (int start = 0; start < total; start += 512)
            {
                float* main[] = { x.data() + start };
                stft.process (main, nullptr, 512, [binHz] (Stft& s)
                {
                    auto* spec = s.spectrum (0);
                    for (int k = (int) (2000.0f / binHz); k < (int) (4000.0f / binHz); ++k)
                        spec[k] = {};
                });
            }

            // Measure what's left of each tone in the last part (Goertzel)
            auto level = [&] (double hz)
            {
                const int n = size * 3;
                const double w = juce::MathConstants<double>::twoPi * hz / sr;
                double s1 = 0, s2 = 0;
                for (int i = 0; i < n; ++i)
                {
                    const double s0 = x[(size_t) (total - n + i)] + 2.0 * std::cos (w) * s1 - s2;
                    s2 = s1; s1 = s0;
                }
                return std::sqrt (s1 * s1 + s2 * s2 - 2.0 * std::cos (w) * s1 * s2) * 2.0 / n;
            };
            expectWithinAbsoluteError ((float) level (100.0), 1.0f, 0.02f);
            expectLessThan ((float) level (3000.0), 0.01f);
        }
    }
};

static StftTests stftTests;

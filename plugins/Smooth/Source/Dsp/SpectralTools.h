#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <vector>

/**
    Small building blocks for working on a spectrum (one value per FFT bin).

    Smooth thinks about frequency the way ears do: logarithmically. A width of
    "1/3 octave" covers 33 Hz around 100 Hz but 3.3 kHz around 10 kHz, so most
    helpers here work in octaves rather than in bins.
*/
namespace Spectral
{
    inline constexpr float minHz = 20.0f;
    inline constexpr float maxHz = 20000.0f;

    /** FFT size grows with the sample rate so the frequency resolution (Hz per
        bin) stays roughly the same: 2048 at 44.1/48k, 4096 at 88.2/96k, 8192 above. */
    inline int fftOrderForSampleRate (double sampleRate)
    {
        return sampleRate <= 50000.0 ? 11 : (sampleRate <= 100000.0 ? 12 : 13);
    }

    /** Where a frequency sits for the "Tilt" controls: -1 at 20 Hz, 0 at
        ~630 Hz (the log-centre of the audio band), +1 at 20 kHz. */
    inline float tiltPosition (float hz)
    {
        constexpr float centreHz = 632.46f;                 // sqrt (20 * 20000)
        const float halfSpanOctaves = std::log2 (1000.0f) * 0.5f;
        return juce::jlimit (-1.0f, 1.0f, std::log2 (juce::jmax (hz, 1.0f) / centreHz) / halfSpanOctaves);
    }

    inline float gainToDb (float g)   { return 20.0f * std::log10 (juce::jmax (g, 1.0e-10f)); }
    inline float dbToGain (float db)  { return std::pow (10.0f, db * 0.05f); }
    inline float powerToDb (float p)  { return 10.0f * std::log10 (p + 1.0e-20f); }

    //==========================================================================
    /**
        Averages a spectrum over a window that can be a different number of
        octaves wide at every bin.

        Uses a running sum, so the cost is the same for a 1/24-octave window
        as for a 3-octave one: one pass to build the sum, one pass to read it.
        Allocates only in prepare().
    */
    class OctaveSmoother
    {
    public:
        void prepare (int numBinsToUse)
        {
            numBins = numBinsToUse;
            lo.assign ((size_t) numBins, 0);
            hi.assign ((size_t) numBins, 0);
            prefix.assign ((size_t) numBins + 1, 0.0);
        }

        /** Sets the window width at each bin. `octavesAt (bin)` returns the
            full width in octaves (e.g. 1.0 = half an octave either side). */
        template <typename Fn>
        void setWidths (Fn&& octavesAt)
        {
            for (int k = 0; k < numBins; ++k)
            {
                const float octaves = juce::jmax (0.0f, (float) octavesAt (k));
                const float ratio = std::exp2 (octaves * 0.5f);
                // bin k is at k * binHz, so the edges are at k / ratio and k * ratio
                lo[(size_t) k] = juce::jlimit (0, numBins - 1, (int) std::floor ((float) k / ratio + 0.5f));
                hi[(size_t) k] = juce::jlimit (0, numBins - 1, (int) std::floor ((float) k * ratio + 0.5f));
            }
        }

        /** out[k] = average of in[] across bin k's window. in and out may not alias. */
        void process (const float* in, float* out) const noexcept
        {
            double sum = 0.0;
            prefix[0] = 0.0;
            for (int k = 0; k < numBins; ++k)
            {
                sum += in[k];
                prefix[(size_t) k + 1] = sum;
            }

            for (int k = 0; k < numBins; ++k)
            {
                const auto a = (size_t) lo[(size_t) k];
                const auto b = (size_t) hi[(size_t) k];
                out[k] = (float) ((prefix[b + 1] - prefix[a]) / (double) (b - a + 1));
            }
        }

        int getNumBins() const noexcept { return numBins; }

    private:
        int numBins = 0;
        std::vector<int> lo, hi;
        mutable std::vector<double> prefix;
    };
}

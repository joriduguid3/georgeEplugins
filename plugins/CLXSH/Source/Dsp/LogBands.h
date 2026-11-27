#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

/**
    The frequency grid CLXSH thinks in.

    An FFT gives evenly spaced bins (e.g. every 23 Hz), which is far too fine
    in the highs and too coarse in the lows for musical decisions. So all of
    the analysis (learning, activity, the reduction curve, the display) runs
    on 120 log-spaced "analysis bands" from 20 Hz to 20 kHz: 12 per octave,
    like the keys of a piano.

    Helpers here:
      - centre frequency of band k, and the fractional band of any frequency
      - Gaussian smoothing along the log-frequency axis (width in octaves)
      - which of the four user bands (Low, Low-Mid, High-Mid, High) a
        frequency belongs to, with soft 1/3-octave crossfades at the crossovers
        so turning one band down never leaves a step in the curve
*/
namespace LogBands
{
    inline constexpr float minHz = 20.0f;
    inline constexpr float maxHz = 20000.0f;
    inline constexpr int numBands = 120;

    using Curve = std::array<float, numBands>;

    /** log2(maxHz / minHz): how many octaves the grid spans (~9.97). */
    inline float spanOctaves() { return std::log2 (maxHz / minHz); }

    /** Band spacing in octaves (~1/12). */
    inline float bandWidthOctaves() { return spanOctaves() / (float) (numBands - 1); }

    inline float centreHz (int k)
    {
        return minHz * std::exp2 (spanOctaves() * (float) k / (float) (numBands - 1));
    }

    /** Fractional band index of a frequency (0 at 20 Hz, numBands-1 at 20 kHz). */
    inline float positionOf (float hz)
    {
        return std::log2 (juce::jmax (1.0f, hz) / minHz) / bandWidthOctaves();
    }

    /** Linear interpolation of a curve at any frequency (clamped at the ends). */
    inline float valueAt (const Curve& curve, float hz)
    {
        const float pos = juce::jlimit (0.0f, (float) (numBands - 1), positionOf (hz));
        const int i = juce::jmin (numBands - 2, (int) pos);
        const float frac = pos - (float) i;
        return curve[(size_t) i] + frac * (curve[(size_t) i + 1] - curve[(size_t) i]);
    }

    /** Gaussian smoothing along log frequency. `widthOctaves` is the full
        width at half maximum of the smoothing kernel. The result keeps the
        same overall level (a flat curve stays flat). */
    inline Curve smooth (const Curve& in, float widthOctaves)
    {
        const float sigmaBands = juce::jmax (0.01f, widthOctaves / bandWidthOctaves() / 2.3548f);
        if (sigmaBands < 0.3f)
            return in;

        const int reach = juce::jmin (numBands - 1, (int) std::ceil (sigmaBands * 3.0f));
        Curve out {};
        for (int k = 0; k < numBands; ++k)
        {
            float sum = 0.0f, weightSum = 0.0f;
            for (int j = juce::jmax (0, k - reach); j <= juce::jmin (numBands - 1, k + reach); ++j)
            {
                const float d = (float) (j - k) / sigmaBands;
                const float w = std::exp (-0.5f * d * d);
                sum += w * in[(size_t) j];
                weightSum += w;
            }
            out[(size_t) k] = sum / weightSum;
        }
        return out;
    }

    /** Smoothing for levels in dB: done on power, so a single loud band
        spreads out at its own level instead of being dragged down by quiet
        neighbours. */
    inline Curve smoothDb (const Curve& db, float widthOctaves)
    {
        Curve power;
        for (size_t k = 0; k < power.size(); ++k)
            power[k] = std::pow (10.0f, db[k] * 0.1f);
        power = smooth (power, widthOctaves);
        for (size_t k = 0; k < power.size(); ++k)
            power[k] = 10.0f * std::log10 (power[k] + 1.0e-12f);
        return power;
    }

    //==========================================================================
    inline constexpr int numUserBands = 4;
    inline constexpr float crossfadeOctaves = 1.0f / 3.0f;

    /** How much frequency `hz` belongs to user band `band` (0..3). The four
        weights always add up to 1. `crossovers` must be ascending. */
    inline float userBandWeight (int band, float hz, const std::array<float, 3>& crossovers)
    {
        // Smooth step from 0 to 1 across each crossover (1/3 octave wide)
        auto above = [hz] (float xover)
        {
            const float t = juce::jlimit (0.0f, 1.0f, 0.5f + std::log2 (hz / xover) / crossfadeOctaves);
            return t * t * (3.0f - 2.0f * t);
        };
        const float lowEdge  = band == 0 ? 1.0f : above (crossovers[(size_t) band - 1]);
        const float highEdge = band == numUserBands - 1 ? 0.0f : above (crossovers[(size_t) band]);
        return juce::jmax (0.0f, lowEdge - highEdge);
    }

    /** The four band amounts blended into one curve across the spectrum. */
    inline Curve userBandCurve (const std::array<float, numUserBands>& amounts, const std::array<float, 3>& crossovers)
    {
        Curve c {};
        for (int k = 0; k < numBands; ++k)
        {
            const float hz = centreHz (k);
            float v = 0.0f;
            for (int b = 0; b < numUserBands; ++b)
                v += amounts[(size_t) b] * userBandWeight (b, hz, crossovers);
            c[(size_t) k] = v;
        }
        return c;
    }

    //==========================================================================
    /**
        Connects FFT bins to analysis bands, both ways:
          - bandPower(): sums the power of the bins that fall in each band
            (bands narrower than a bin borrow the nearest bin)
          - binCurve(): spreads a band curve back onto every FFT bin
    */
    class BinMap
    {
    public:
        void prepare (double sampleRate, int fftSize)
        {
            numBins = fftSize / 2 + 1;
            binHz = (float) sampleRate / (float) fftSize;

            for (int k = 0; k < numBands; ++k)
            {
                const float lo = centreHz (k) * std::exp2 (-0.5f * bandWidthOctaves());
                const float hi = centreHz (k) * std::exp2 (0.5f * bandWidthOctaves());
                int first = (int) std::ceil (lo / binHz);
                int last  = (int) std::floor (hi / binHz);
                if (last < first)   // band narrower than one bin: use the nearest bin
                    first = last = juce::roundToInt (centreHz (k) / binHz);
                ranges[(size_t) k] = { juce::jlimit (1, numBins - 1, first), juce::jlimit (1, numBins - 1, last) };
                widthInBins[(size_t) k] = (hi - lo) / binHz;
            }

            binPosition.resize ((size_t) numBins);
            for (int i = 0; i < numBins; ++i)
                binPosition[(size_t) i] = juce::jlimit (0.0f, (float) (numBands - 1), positionOf ((float) i * binHz));
        }

        int getNumBins() const noexcept { return numBins; }
        float getBinHz() const noexcept { return binHz; }

        /** Mean power per bin within each band, from per-bin power. */
        void bandPower (const float* binPower, Curve& out) const noexcept
        {
            for (int k = 0; k < numBands; ++k)
            {
                const auto [first, last] = ranges[(size_t) k];
                float sum = 0.0f;
                for (int i = first; i <= last; ++i)
                    sum += binPower[i];
                out[(size_t) k] = sum / (float) (last - first + 1);
            }
        }

        /** Energy in each band, from per-bin power: the mean power per bin
            times the band's width in bins. Pink noise (equal energy per
            octave) reads flat, like on a typical analyser. */
        void bandEnergy (const float* binPower, Curve& out) const noexcept
        {
            bandPower (binPower, out);
            for (int k = 0; k < numBands; ++k)
                out[(size_t) k] *= widthInBins[(size_t) k];
        }

        /** Value of a band curve at every FFT bin (linear interpolation). */
        void binCurve (const Curve& curve, float* out) const noexcept
        {
            for (int i = 0; i < numBins; ++i)
            {
                const float pos = binPosition[(size_t) i];
                const int k = juce::jmin (numBands - 2, (int) pos);
                const float frac = pos - (float) k;
                out[i] = curve[(size_t) k] + frac * (curve[(size_t) k + 1] - curve[(size_t) k]);
            }
        }

    private:
        int numBins = 0;
        float binHz = 1.0f;
        std::array<std::pair<int, int>, numBands> ranges {};
        Curve widthInBins {};
        std::vector<float> binPosition;
    };
}

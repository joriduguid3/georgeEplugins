#pragma once

#include "SpectralTools.h"
#include <array>

/**
    The editable depth curve: up to 8 EQ-style bands that say how hard Smooth
    should work at each frequency.

    Think of it as an inverse EQ on the *amount of suppression*:
        +6 dB on the curve  -> twice as much reduction there
        -6 dB               -> half as much
        Low/High Cut        -> no reduction at all below/above the cut

    Every band works in octaves (Width), so shapes look the same anywhere on
    the log-frequency graph. All functions are pure and allocation-free, so
    the audio thread and the UI share them: what you see is what you hear.
*/
namespace DepthCurve
{
    enum class BandType { lowCut, lowShelf, highShelf, highCut, bell, bandPass, bandReject, tilt };
    inline constexpr int numBandTypes = 8;
    inline constexpr int maxBands = 8;

    struct Band
    {
        bool active = false;     // exists on the graph
        bool enabled = true;     // its bypass switch
        BandType type = BandType::bell;
        float freq = 1000.0f;    // Hz
        float sens = 0.0f;       // dB
        float width = 2.0f;      // octaves
        float focus = 0.0f;      // -1 = channel 0 (L/M) only .. +1 = channel 1 (R/S) only

        bool isAudible() const noexcept { return active && enabled; }
        bool operator== (const Band& o) const
        {
            return active == o.active && enabled == o.enabled && type == o.type
                && juce::exactlyEqual (freq, o.freq) && juce::exactlyEqual (sens, o.sens)
                && juce::exactlyEqual (width, o.width) && juce::exactlyEqual (focus, o.focus);
        }
    };

    using Bands = std::array<Band, maxBands>;

    inline constexpr float minCurveDb = -60.0f;   // "no suppression"
    inline constexpr float maxCurveDb = 24.0f;

    /** A steep, smooth roll-off: 0 dB on the pass side, falling at
        6 * order dB/octave on the other. `x` is in octaves from the corner;
        negative x is the side that gets cut. */
    inline float rollOff (float x, float order)
    {
        const float e = juce::jlimit (-60.0f, 60.0f, -2.0f * order * x);
        return -10.0f * std::log10 (1.0f + std::exp2 (e));
    }

    /** One band's contribution (dB) at frequency hz. */
    inline float bandDb (const Band& b, float hz)
    {
        const float x = std::log2 (juce::jmax (hz, 1.0f) / juce::jmax (b.freq, 1.0f));   // octaves from the band
        const float w = juce::jmax (0.05f, b.width);

        switch (b.type)
        {
            case BandType::lowCut:     return rollOff (x, juce::jlimit (0.5f, 12.0f, 4.0f / w));
            case BandType::highCut:    return rollOff (-x, juce::jlimit (0.5f, 12.0f, 4.0f / w));
            case BandType::lowShelf:   return b.sens * 0.5f * (1.0f - std::tanh (2.0f * x / w));
            case BandType::highShelf:  return b.sens * 0.5f * (1.0f + std::tanh (2.0f * x / w));
            case BandType::bell:       return b.sens * std::exp (-0.5f * juce::square (x * 2.355f / w));   // Width = full width at half height
            case BandType::bandPass:   return b.sens + rollOff (x + w * 0.5f, 2.0f) + rollOff (-(x - w * 0.5f), 2.0f);
            case BandType::bandReject: return minCurveDb * std::exp (-0.6931f * std::pow (2.0f * x / w, 4.0f));
            case BandType::tilt:       return b.sens * std::tanh (x / w);
        }
        return 0.0f;
    }

    /** How much a band applies to a channel: 0 = channel 0, 1 = channel 1,
        -1 = the linked (combined) analysis. */
    inline float focusWeight (float focus, int channel)
    {
        if (channel < 0)
            return 1.0f;
        return juce::jlimit (0.0f, 1.0f, channel == 0 ? 1.0f - focus : 1.0f + focus);
    }

    /** The whole curve (dB) at hz, for one channel (-1 = linked / display). */
    inline float totalDb (const Bands& bands, float hz, int channel = -1)
    {
        float db = 0.0f;
        for (const auto& b : bands)
            if (b.isAudible())
                db += bandDb (b, hz) * focusWeight (b.focus, channel);
        return juce::jlimit (minCurveDb, maxCurveDb, db);
    }

    inline bool anyAudible (const Bands& bands)
    {
        for (const auto& b : bands)
            if (b.isAudible())
                return true;
        return false;
    }

    /** Fills `scale` (one value per FFT bin) with the suppression multiplier. */
    inline void computeScale (const Bands& bands, int channel, float binHz, float* scale, int numBins)
    {
        for (int k = 0; k < numBins; ++k)
        {
            const float db = totalDb (bands, juce::jmax (1.0f, (float) k * binHz), channel);
            scale[k] = db <= minCurveDb ? 0.0f : Spectral::dbToGain (db);
        }
    }

    /** Edges (Hz) of a band's main region, for the range markers on the graph. */
    inline std::pair<float, float> bandEdges (const Band& b)
    {
        const float half = std::exp2 (juce::jmax (0.05f, b.width) * 0.5f);
        return { b.freq / half, b.freq * half };
    }
}

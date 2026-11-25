#pragma once

#include "DepthCurve.h"

/**
    Band Listen: lets you hear only the frequency range one band covers,
    either the input there ("Solo") or what Smooth removes there ("Delta").

    The range is a 4th-order high-pass at the band's lower edge followed by a
    4th-order low-pass at its upper edge (cut/shelf bands only need one side).
    Biquads use the standard "Audio EQ Cookbook" formulas; coefficients are
    computed only when the band changes. No allocation.
*/
class BandListenFilter
{
public:
    void prepare (double sampleRateToUse)
    {
        sampleRate = sampleRateToUse;
        reset();
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s = {};
    }

    void setBand (const DepthCurve::Band& band) noexcept
    {
        if (valid && band == current)
            return;
        valid = true;
        current = band;

        using T = DepthCurve::BandType;
        auto [lo, hi] = DepthCurve::bandEdges (band);
        switch (band.type)
        {
            case T::lowCut:    case T::highShelf: lo = band.freq; hi = 0.0f; break;   // everything above
            case T::highCut:   case T::lowShelf:  lo = 0.0f; hi = band.freq; break;   // everything below
            case T::bell: case T::bandPass: case T::bandReject: case T::tilt: break;
        }

        const float nyquistSafe = (float) sampleRate * 0.45f;
        useHighPass = lo > 10.0f;
        useLowPass = hi > 0.0f && hi < nyquistSafe;
        if (useHighPass) highPass = design (juce::jmin (lo, nyquistSafe), true);
        if (useLowPass)  lowPass  = design (hi, false);
    }

    float processSample (int channel, float x) noexcept
    {
        auto& s = state[(size_t) channel];
        if (useHighPass) { x = s[0].process (highPass, x); x = s[1].process (highPass, x); }
        if (useLowPass)  { x = s[2].process (lowPass, x);  x = s[3].process (lowPass, x); }
        return x;
    }

private:
    struct Coeffs { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

    struct State
    {
        float z1 = 0, z2 = 0;
        float process (const Coeffs& c, float x) noexcept   // transposed direct form II
        {
            const float y = c.b0 * x + z1;
            z1 = c.b1 * x - c.a1 * y + z2;
            z2 = c.b2 * x - c.a2 * y;
            return y;
        }
    };

    Coeffs design (float freq, bool high) const
    {
        const double w0 = juce::MathConstants<double>::twoPi * freq / sampleRate;
        const double alpha = std::sin (w0) / (2.0 * 0.7071);
        const double cosw = std::cos (w0);
        const double a0 = 1.0 + alpha;
        Coeffs c;
        if (high)
        {
            c.b0 = (float) ((1.0 + cosw) * 0.5 / a0);
            c.b1 = (float) (-(1.0 + cosw) / a0);
        }
        else
        {
            c.b0 = (float) ((1.0 - cosw) * 0.5 / a0);
            c.b1 = (float) ((1.0 - cosw) / a0);
        }
        c.b2 = c.b0;
        c.a1 = (float) (-2.0 * cosw / a0);
        c.a2 = (float) ((1.0 - alpha) / a0);
        return c;
    }

    double sampleRate = 48000.0;
    DepthCurve::Band current;
    bool valid = false, useHighPass = false, useLowPass = false;
    Coeffs highPass, lowPass;
    std::array<std::array<State, 4>, 2> state {};
};

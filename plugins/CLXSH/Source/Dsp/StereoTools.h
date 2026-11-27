#pragma once

#include <juce_core/juce_core.h>
#include <array>

/**
    Stereo helpers for the Balance control.

    L/R mode:  the engine works on Left and Right.
    M/S mode:  the audio is turned into Mid (L+R)/2 and Side (L-R)/2 first,
               the engine works on those, and they're turned back after.
               That's how you take a vocal's bleed out of the CENTRE of a
               room mic while leaving its stereo ambience (the sides) alone.

    Balance (-100 % .. +100 %) then says how the reduction is shared:
         0 %   both channels get the full reduction
      -100 %   only the first channel  (Left in L/R, Mid in M/S)
      +100 %   only the second channel (Right in L/R, Side in M/S)
    In between, the other channel gets proportionally less.
*/
namespace StereoTools
{
    inline std::array<float, 2> channelAmounts (float balance) noexcept
    {
        balance = juce::jlimit (-1.0f, 1.0f, balance);
        return { juce::jmin (1.0f, 1.0f - balance), juce::jmin (1.0f, 1.0f + balance) };
    }

    inline void encodeMidSide (float* left, float* right, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float l = left[i], r = right[i];
            left[i]  = 0.5f * (l + r);
            right[i] = 0.5f * (l - r);
        }
    }

    inline void decodeMidSide (float* mid, float* side, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float m = mid[i], s = side[i];
            mid[i]  = m + s;
            side[i] = m - s;
        }
    }
}

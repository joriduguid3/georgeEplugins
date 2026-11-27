#pragma once

#include "LogBands.h"
#include <utility>
#include <vector>

/**
    Content types: what kind of source is on the sidechain.

    Each type is a weighting curve over frequency (0..1) that tells the
    analysis where that source's important energy lives, i.e. the regions
    worth clearing space in. A kick matters at its 50-80 Hz thump and its
    3-5 kHz beater click, a vocal mostly between 200 Hz and 5 kHz, and so on.

    The curve is used in two places:
      - before Learn has run, it IS the reduction profile (a sensible start)
      - when Learn runs, it weights what was measured, so e.g. low rumble in a
        vocal mic doesn't make CLXSH cut the bass of your instruments

    Each curve is a handful of (Hz, weight) points, joined smoothly on a log
    frequency axis. Edit them freely: they're starting points, not science.
*/
namespace ContentProfiles
{
    enum Type { vocals, rap, dialogue, choir, bass, brass, guitar, kick, piano, snare, fullRange, numTypes };

    using Points = std::vector<std::pair<float, float>>;

    inline Points pointsFor (int type)
    {
        switch (type)
        {
            case vocals:    return { { 90, 0.0f }, { 150, 0.45f }, { 250, 0.65f }, { 500, 0.6f }, { 1000, 0.8f },
                                     { 2000, 1.0f }, { 3500, 1.0f }, { 5000, 0.7f }, { 8000, 0.35f }, { 12000, 0.15f }, { 16000, 0.0f } };
            case rap:       return { { 80, 0.0f }, { 130, 0.6f }, { 300, 0.85f }, { 700, 0.6f }, { 1500, 0.8f },
                                     { 3000, 1.0f }, { 5000, 0.8f }, { 8000, 0.3f }, { 12000, 0.1f }, { 16000, 0.0f } };
            case dialogue:  return { { 80, 0.0f }, { 120, 0.3f }, { 250, 0.6f }, { 500, 0.7f }, { 1000, 0.9f },
                                     { 2000, 1.0f }, { 4000, 0.9f }, { 6000, 0.4f }, { 10000, 0.1f }, { 14000, 0.0f } };
            case choir:     return { { 100, 0.0f }, { 150, 0.3f }, { 250, 0.7f }, { 500, 0.9f }, { 1000, 1.0f },
                                     { 2000, 0.8f }, { 4000, 0.5f }, { 8000, 0.2f }, { 14000, 0.0f } };
            case bass:      return { { 25, 0.4f }, { 40, 0.9f }, { 60, 1.0f }, { 110, 1.0f }, { 200, 0.6f },
                                     { 400, 0.3f }, { 800, 0.25f }, { 1500, 0.15f }, { 3000, 0.0f } };
            case brass:     return { { 100, 0.0f }, { 150, 0.3f }, { 300, 0.6f }, { 600, 0.9f }, { 1200, 1.0f },
                                     { 2500, 0.9f }, { 5000, 0.5f }, { 10000, 0.15f }, { 15000, 0.0f } };
            case guitar:    return { { 70, 0.0f }, { 120, 0.35f }, { 300, 0.7f }, { 800, 0.8f }, { 1500, 0.9f },
                                     { 3000, 1.0f }, { 5000, 0.6f }, { 8000, 0.2f }, { 12000, 0.0f } };
            case kick:      return { { 25, 0.5f }, { 45, 1.0f }, { 85, 1.0f }, { 130, 0.6f }, { 250, 0.25f },
                                     { 500, 0.1f }, { 1500, 0.1f }, { 3000, 0.45f }, { 5000, 0.35f }, { 8000, 0.05f }, { 12000, 0.0f } };
            case piano:     return { { 30, 0.0f }, { 60, 0.3f }, { 120, 0.6f }, { 250, 0.85f }, { 500, 0.95f },
                                     { 1000, 1.0f }, { 2000, 0.8f }, { 4000, 0.5f }, { 8000, 0.2f }, { 14000, 0.0f } };
            case snare:     return { { 80, 0.0f }, { 150, 0.6f }, { 220, 1.0f }, { 400, 0.5f }, { 1000, 0.3f },
                                     { 2500, 0.5f }, { 5000, 0.8f }, { 8000, 0.6f }, { 12000, 0.2f }, { 16000, 0.0f } };
            case fullRange:
            default:        return { { 20, 0.6f }, { 40, 1.0f }, { 16000, 1.0f }, { 20000, 0.6f } };
        }
    }

    /** The weighting curve of a content type on the analysis grid. */
    inline LogBands::Curve weighting (int type)
    {
        const auto points = pointsFor (juce::jlimit (0, numTypes - 1, type));
        LogBands::Curve curve {};
        for (int k = 0; k < LogBands::numBands; ++k)
        {
            const float hz = LogBands::centreHz (k);
            const auto first = points.front();
            const auto last = points.back();
            float w;
            if (hz <= first.first)
                w = first.second;
            else if (hz >= last.first)
                w = last.second;
            else
            {
                w = 0.0f;
                for (auto it = points.begin(); it + 1 != points.end(); ++it)
                {
                    const auto a = *it, b = *(it + 1);
                    if (hz >= a.first && hz <= b.first)
                    {
                        // Smooth (cosine) interpolation on a log frequency axis
                        const float t = std::log (hz / a.first) / std::log (b.first / a.first);
                        const float s = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
                        w = a.second + s * (b.second - a.second);
                        break;
                    }
                }
            }
            curve[(size_t) k] = juce::jlimit (0.0f, 1.0f, w);
        }
        return curve;
    }
}

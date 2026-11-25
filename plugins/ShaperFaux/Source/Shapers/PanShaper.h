#pragma once

#include "Shaper.h"

/**
    PanShaper — moves the sound between the speakers.

    Modulation 0 = hard left, 0.5 = centre, 1 = hard right.

    We use "true panning" rather than a simple balance knob: when panning
    right, the left channel is faded down AND folded into the right channel
    with an equal-power curve, so nothing disappears at the extremes.

    Extra parameter:
      - Width : scales how far the pan can travel (100% = all the way).
*/
class PanShaper : public Shaper
{
public:
    explicit PanShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::pan, apvts)
    {
        rangeParam = getParam ("range");
        setShape (ModShape::sine());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (ShaperType::pan, "range"), "Width",
                                                               NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    }

protected:
    void prepareEffect (double, int, int) override {}

    float neutralModValue() const noexcept override { return 0.5f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        if (buffer.getNumChannels() < 2)
            return;   // panning a mono track does nothing

        const float range = rangeParam->load();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            // -1 = left, 0 = centre, +1 = right
            const float pan = (mod[i] * 2.0f - 1.0f) * range;
            const float angle = std::abs (pan) * juce::MathConstants<float>::halfPi;
            const float keep = std::cos (angle);   // how much of the far side stays
            const float move = std::sin (angle);   // how much moves across

            const float l = left[i], r = right[i];
            if (pan >= 0.0f)
            {
                left[i] = l * keep;
                right[i] = r + l * move;
            }
            else
            {
                right[i] = r * keep;
                left[i] = l + r * move;
            }
        }
    }

private:
    std::atomic<float>* rangeParam = nullptr;
};

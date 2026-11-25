#pragma once

#include "Shaper.h"

/**
    WidthShaper — stereo width and mid/side movement.

    Stereo audio can be split into Mid (what's the same in both speakers,
    M = (L+R)/2) and Side (the difference, S = (L-R)/2). Turning the Side up
    makes things wider; turning it down narrows towards mono.

    Two modes:
      - Width   : modulation 0 = mono, 0.5 = original, 1 = Max Width.
      - Balance : modulation 0 = Mid only, 0.5 = original, 1 = Side only.
                  Great for making a sound "open up" on the off-beats.
*/
class WidthShaper : public Shaper
{
public:
    enum class Mode { width = 0, balance };

    explicit WidthShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::width, apvts)
    {
        modeParam = getParam ("mode");
        maxParam  = getParam ("max");
        setShape (ModShape::triangle());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::width;
        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "mode"), "Mode",
                                                                StringArray { "Width", "Mid/Side Balance" }, 0));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "max"), "Max Width",
                                                               NormalisableRange<float> (1.0f, 3.0f), 2.0f,
                                                               AudioParameterFloatAttributes()
                                                                   .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
    }

protected:
    void prepareEffect (double, int, int) override {}

    float neutralModValue() const noexcept override { return 0.5f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        if (buffer.getNumChannels() < 2)
            return;   // a mono signal has no width to change

        const auto mode = (Mode) (int) modeParam->load();
        const float maxWidth = maxParam->load();
        auto* left = buffer.getWritePointer (0);
        auto* right = buffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            const float m = mod[i];
            float midGain = 1.0f, sideGain = 1.0f;

            if (mode == Mode::width)
            {
                // 0..0.5 -> side 0..1, 0.5..1 -> side 1..maxWidth
                sideGain = m < 0.5f ? m * 2.0f : 1.0f + (m - 0.5f) * 2.0f * (maxWidth - 1.0f);
            }
            else
            {
                // Equal-power crossfade, scaled so 0.5 gives (1, 1).
                const float angle = m * juce::MathConstants<float>::halfPi;
                midGain  = std::cos (angle) * juce::MathConstants<float>::sqrt2;
                sideGain = std::sin (angle) * juce::MathConstants<float>::sqrt2;
            }

            const float mid  = 0.5f * (left[i] + right[i]) * midGain;
            const float side = 0.5f * (left[i] - right[i]) * sideGain;
            left[i]  = mid + side;
            right[i] = mid - side;
        }
    }

private:
    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* maxParam = nullptr;
};

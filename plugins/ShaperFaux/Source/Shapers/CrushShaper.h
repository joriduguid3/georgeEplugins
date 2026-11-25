#pragma once

#include "Shaper.h"

/**
    CrushShaper — bit-depth and sample-rate reduction.

    The modulation is the "crush amount": 0 = clean, 1 = fully crushed to the
    Bits and Rate settings. In between, both glide smoothly, which makes for
    great lo-fi sweeps and glitchy rhythmic textures.

      - Bits : the bit depth at full crush (fewer bits = more grainy noise)
      - Rate : the sample rate at full crush (lower = more aliasing/metallic)
      - Jitter : randomises the hold length a little for a dirtier, "broken
                 converter" character
*/
class CrushShaper : public Shaper
{
public:
    explicit CrushShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::crush, apvts)
    {
        bitsParam   = getParam ("bits");
        rateParam   = getParam ("rate_hz");
        jitterParam = getParam ("jitter");
        setShape (ModShape::flat (1.0f));
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::crush;
        NormalisableRange<float> rateRange (200.0f, 48000.0f);
        rateRange.setSkewForCentre (4000.0f);

        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "bits"), "Bits",
                                                               NormalisableRange<float> (1.0f, 16.0f), 6.0f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "rate_hz"), "Rate", rateRange, 6000.0f,
                                                               AudioParameterFloatAttributes().withLabel ("Hz")));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "jitter"), "Jitter",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    }

protected:
    void prepareEffect (double, int, int numChannels) override
    {
        held.assign ((size_t) numChannels, 0.0f);
    }

    void resetEffect() override
    {
        std::fill (held.begin(), held.end(), 0.0f);
        holdPhase = 1.0f;
    }

    float neutralModValue() const noexcept override { return 0.0f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const float targetBits = bitsParam->load();
        const float targetRate = juce::jmin (rateParam->load(), (float) sampleRate);
        const float jitter = jitterParam->load();
        const float srRatio = targetRate / (float) sampleRate;

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) held.size());

        for (int i = 0; i < numSamples; ++i)
        {
            const float amount = mod[i];

            // Sample-rate reduction: only grab a new input sample when the
            // hold phase passes 1. Step size 1 = original rate.
            const float step = 1.0f + amount * (srRatio - 1.0f);
            holdPhase += step * (1.0f + amount * jitter * (random.nextFloat() - 0.5f));
            const bool grabNew = holdPhase >= 1.0f;
            if (grabNew)
                holdPhase -= std::floor (holdPhase);

            // Bit reduction: quantise to 2^bits levels. 24 bits = transparent.
            const float bits = 24.0f + amount * (targetBits - 24.0f);
            const float levels = std::pow (2.0f, bits - 1.0f);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                if (grabNew)
                    held[(size_t) ch] = data[ch][i];
                data[ch][i] = std::round (held[(size_t) ch] * levels) / levels;
            }
        }
    }

private:
    std::vector<float> held;
    float holdPhase = 1.0f;
    juce::Random random;

    std::atomic<float>* bitsParam = nullptr;
    std::atomic<float>* rateParam = nullptr;
    std::atomic<float>* jitterParam = nullptr;
};

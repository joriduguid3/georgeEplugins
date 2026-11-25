#pragma once

#include "Shaper.h"

/**
    NoiseShaper — adds noise whose level follows the shape.

    Use it for grit, air, vinyl crackle, or noise risers/sweeps that sit in
    time with the track. The modulation is the noise level: 0 = none,
    1 = the Level setting.

      - Type   : White (bright hiss), Pink (softer, more natural), Crackle
                 (random vinyl-style clicks)
      - Level  : noise volume at the top of the shape (dB)
      - Tone   : low-pass to darken the noise
      - Low Cut: high-pass to keep the noise out of the bass
      - Stereo : independent noise per channel (wide) instead of mono
*/
class NoiseShaper : public Shaper
{
public:
    enum class NoiseType { white = 0, pink, crackle };

    explicit NoiseShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::noise, apvts)
    {
        typeParam   = getParam ("type");
        levelParam  = getParam ("level");
        toneParam   = getParam ("tone");
        lowCutParam = getParam ("lowcut");
        stereoParam = getParam ("stereo");
        setShape (ModShape::rampUp());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::noise;
        auto hz = AudioParameterFloatAttributes().withLabel ("Hz");
        NormalisableRange<float> toneRange (200.0f, 20000.0f);
        toneRange.setSkewForCentre (3000.0f);
        NormalisableRange<float> cutRange (20.0f, 5000.0f);
        cutRange.setSkewForCentre (300.0f);

        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "type"), "Type",
                                                                StringArray { "White", "Pink", "Crackle" }, 0));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "level"), "Level",
                                                               NormalisableRange<float> (-60.0f, 0.0f), -18.0f,
                                                               AudioParameterFloatAttributes().withLabel ("dB")));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "tone"), "Tone", toneRange, 12000.0f, hz));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "lowcut"), "Low Cut", cutRange, 100.0f, hz));
        group.addChild (std::make_unique<AudioParameterBool> (makeId (t, "stereo"), "Stereo", true));
    }

protected:
    void prepareEffect (double, int, int numChannels) override
    {
        channels.assign ((size_t) numChannels, {});
    }

    void resetEffect() override
    {
        for (auto& c : channels)
            c = {};
    }

    float neutralModValue() const noexcept override { return 0.0f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const auto type = (NoiseType) (int) typeParam->load();
        const float level = juce::Decibels::decibelsToGain (levelParam->load());
        const bool stereo = stereoParam->load() > 0.5f;

        const float twoPiOverSr = juce::MathConstants<float>::twoPi / (float) sampleRate;
        const float lpCoeff = std::exp (-twoPiOverSr * juce::jmin (toneParam->load(), (float) sampleRate * 0.45f));
        const float hpCoeff = std::exp (-twoPiOverSr * lowCutParam->load());

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) channels.size());

        for (int i = 0; i < numSamples; ++i)
        {
            const float gain = mod[i] * level;
            float shared = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = channels[(size_t) ch];

                // In mono mode every channel reuses channel 0's noise sample.
                float n = (stereo || ch == 0) ? generate (c, type) : shared;
                if (ch == 0)
                    shared = n;

                // Tone (low-pass) then Low Cut (high-pass = input minus its low-pass)
                c.lp = n + lpCoeff * (c.lp - n);
                c.hpLow = c.lp + hpCoeff * (c.hpLow - c.lp);
                n = c.lp - c.hpLow;

                data[ch][i] += n * gain;
            }
        }
    }

private:
    struct ChannelState
    {
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;   // pink filter
        float crackle = 0.0f;                                         // decaying click
        float lp = 0.0f, hpLow = 0.0f;                                // tone filters
    };

    float white() noexcept { return random.nextFloat() * 2.0f - 1.0f; }

    float generate (ChannelState& c, NoiseType type) noexcept
    {
        switch (type)
        {
            case NoiseType::pink:
            {
                // Paul Kellet's "refined" pink noise filter: a sum of
                // one-pole filters approximating a -3 dB/octave slope.
                const float w = white();
                c.b0 = 0.99886f * c.b0 + w * 0.0555179f;
                c.b1 = 0.99332f * c.b1 + w * 0.0750759f;
                c.b2 = 0.96900f * c.b2 + w * 0.1538520f;
                c.b3 = 0.86650f * c.b3 + w * 0.3104856f;
                c.b4 = 0.55000f * c.b4 + w * 0.5329522f;
                c.b5 = -0.7616f * c.b5 - w * 0.0168980f;
                const float pink = c.b0 + c.b1 + c.b2 + c.b3 + c.b4 + c.b5 + c.b6 + w * 0.5362f;
                c.b6 = w * 0.115926f;
                return pink * 0.11f;
            }

            case NoiseType::crackle:
            {
                // Rare random impulses that decay quickly, like dust on vinyl.
                if (random.nextFloat() < 0.0004f)
                    c.crackle = white() * (0.3f + random.nextFloat() * 0.7f);
                c.crackle *= 0.9f;
                return c.crackle + white() * 0.01f;
            }

            case NoiseType::white:
            default:
                return white() * 0.5f;
        }
    }

    std::vector<ChannelState> channels;
    juce::Random random;

    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* levelParam = nullptr;
    std::atomic<float>* toneParam = nullptr;
    std::atomic<float>* lowCutParam = nullptr;
    std::atomic<float>* stereoParam = nullptr;
};

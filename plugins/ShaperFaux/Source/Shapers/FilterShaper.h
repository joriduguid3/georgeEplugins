#pragma once

#include "Shaper.h"

/**
    FilterShaper — a resonant filter whose cutoff follows the shape.

    The modulation sweeps the cutoff between Min and Max on an exponential
    (musical) scale, so the middle of the shape is the geometric middle of
    the range (e.g. 80 Hz .. 18 kHz -> ~1.2 kHz at the halfway point).

    The filter is a "state variable filter" (SVF) in the topology-preserving
    form popularised by Andy Simper. It stays stable and smooth even when the
    cutoff changes every sample, which is exactly what we need here.

    Extra parameters:
      - Type       : low-pass, high-pass, band-pass, notch
      - Slope      : 12 dB/oct (one SVF) or 24 dB/oct (two in series)
      - Min / Max  : cutoff range in Hz
      - Resonance  : emphasis at the cutoff
      - Res Mod    : how much the shape also pushes the resonance up
*/
class FilterShaper : public Shaper
{
public:
    enum class FilterType { lowPass = 0, highPass, bandPass, notch };

    explicit FilterShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::filter, apvts)
    {
        typeParam   = getParam ("type");
        slopeParam  = getParam ("slope");
        minParam    = getParam ("min");
        maxParam    = getParam ("max");
        resParam    = getParam ("res");
        resModParam = getParam ("resmod");
        setShape (ModShape::triangle());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::filter;
        auto hz = AudioParameterFloatAttributes().withLabel ("Hz");
        NormalisableRange<float> freqRange (20.0f, 20000.0f);
        freqRange.setSkewForCentre (1000.0f);

        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "type"), "Type",
                                                                StringArray { "Low-pass", "High-pass", "Band-pass", "Notch" }, 0));
        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "slope"), "Slope",
                                                                StringArray { "12 dB", "24 dB" }, 0));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "min"), "Min", freqRange, 80.0f, hz));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "max"), "Max", freqRange, 18000.0f, hz));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "res"), "Resonance",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.3f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "resmod"), "Res Mod",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    }

protected:
    void prepareEffect (double, int, int numChannels) override
    {
        stages.assign ((size_t) numChannels * 2, {});
    }

    void resetEffect() override
    {
        for (auto& s : stages)
            s = {};
    }

    float neutralModValue() const noexcept override
    {
        switch ((FilterType) (int) typeParam->load())
        {
            case FilterType::lowPass:  return 1.0f;   // fully open
            case FilterType::highPass: return 0.0f;   // fully open
            case FilterType::bandPass:
            case FilterType::notch:
            default:                   return 0.5f;
        }
    }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const auto type = (FilterType) (int) typeParam->load();
        const bool steep = slopeParam->load() > 0.5f;
        const float nyquistSafe = (float) sampleRate * 0.49f;
        const float minHz = juce::jlimit (20.0f, nyquistSafe, minParam->load());
        const float maxHz = juce::jlimit (20.0f, nyquistSafe, maxParam->load());
        const float ratio = maxHz / minHz;
        const float baseRes = resParam->load();
        const float resMod = resModParam->load();

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) stages.size() / 2);

        for (int i = 0; i < numSamples; ++i)
        {
            // Exponential sweep: min * ratio^mod
            const float cutoff = minHz * std::pow (ratio, mod[i]);
            const float res = juce::jlimit (0.0f, 1.0f, baseRes + resMod * mod[i]);

            const auto c = Coefficients::make (cutoff, res, (float) sampleRate);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float x = stages[(size_t) ch * 2].process (data[ch][i], c, type);
                if (steep)
                    x = stages[(size_t) ch * 2 + 1].process (x, c, type);
                data[ch][i] = x;
            }
        }
    }

private:
    struct Coefficients
    {
        float k, a1, a2, a3;

        static Coefficients make (float cutoff, float resonance, float sr) noexcept
        {
            const float g = std::tan (juce::MathConstants<float>::pi * cutoff / sr);
            const float k = 2.0f - 1.98f * resonance;   // damping: 2 = no resonance, ~0 = self-oscillation
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1;
            return { k, a1, a2, g * a2 };
        }
    };

    /** One 12 dB/oct state-variable filter stage for one channel. */
    struct Svf
    {
        float ic1 = 0.0f, ic2 = 0.0f;   // the two integrator states

        float process (float v0, const Coefficients& c, FilterType type) noexcept
        {
            const float v3 = v0 - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;

            const float low = v2, band = v1, high = v0 - c.k * v1 - v2;
            switch (type)
            {
                case FilterType::highPass: return high;
                case FilterType::bandPass: return band;
                case FilterType::notch:    return low + high;
                case FilterType::lowPass:
                default:                   return low;
            }
        }
    };

    std::vector<Svf> stages;   // two per channel (second used for 24 dB)

    std::atomic<float>* typeParam = nullptr;
    std::atomic<float>* slopeParam = nullptr;
    std::atomic<float>* minParam = nullptr;
    std::atomic<float>* maxParam = nullptr;
    std::atomic<float>* resParam = nullptr;
    std::atomic<float>* resModParam = nullptr;
};

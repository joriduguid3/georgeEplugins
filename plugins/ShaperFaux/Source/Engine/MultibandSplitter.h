#pragma once

#include <juce_dsp/juce_dsp.h>

/**
    Splits audio into Low / Mid / High bands that add back up perfectly.

    It uses Linkwitz-Riley crossover filters (24 dB/oct), the standard choice
    for multiband processing: when you add the low-pass and high-pass outputs
    together you get a flat frequency response.

        input --LR low-pass (f1)--> all-pass (f2) ---------------> LOW
              \-LR high-pass (f1)-+-LR low-pass  (f2) ----------> MID
                                  \-LR high-pass (f2) ----------> HIGH

    The all-pass on the low band gives it the same phase shift the other
    two bands get from the f2 crossover, so Low + Mid + High = input.
*/
class MultibandSplitter
{
public:
    static constexpr int numBands = 3;

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, (juce::uint32) numChannels };
        for (auto* f : { &lowPass1, &highPass1, &allPass2, &lowPass2, &highPass2 })
            f->prepare (spec);

        lowPass1.setType (Filter::Type::lowpass);
        highPass1.setType (Filter::Type::highpass);
        allPass2.setType (Filter::Type::allpass);
        lowPass2.setType (Filter::Type::lowpass);
        highPass2.setType (Filter::Type::highpass);
        nyquist = (float) sampleRate * 0.45f;
    }

    void reset()
    {
        for (auto* f : { &lowPass1, &highPass1, &allPass2, &lowPass2, &highPass2 })
            f->reset();
    }

    void setCrossovers (float lowMidHz, float midHighHz)
    {
        lowMidHz = juce::jlimit (20.0f, nyquist, lowMidHz);
        midHighHz = juce::jlimit (lowMidHz * 1.1f, nyquist, midHighHz);   // keep them in order

        lowPass1.setCutoffFrequency (lowMidHz);
        highPass1.setCutoffFrequency (lowMidHz);
        allPass2.setCutoffFrequency (midHighHz);
        lowPass2.setCutoffFrequency (midHighHz);
        highPass2.setCutoffFrequency (midHighHz);
    }

    /** Splits the first n samples of `input` into the three band buffers. */
    void split (const juce::AudioBuffer<float>& input, std::array<juce::AudioBuffer<float>, numBands>& bands, int n)
    {
        const int numChannels = juce::jmin (input.getNumChannels(), bands[0].getNumChannels());
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* in = input.getReadPointer (ch);
            auto* low = bands[0].getWritePointer (ch);
            auto* mid = bands[1].getWritePointer (ch);
            auto* high = bands[2].getWritePointer (ch);

            for (int i = 0; i < n; ++i)
            {
                const float x = in[i];
                low[i] = allPass2.processSample (ch, lowPass1.processSample (ch, x));
                const float rest = highPass1.processSample (ch, x);
                mid[i] = lowPass2.processSample (ch, rest);
                high[i] = highPass2.processSample (ch, rest);
            }
        }
    }

private:
    using Filter = juce::dsp::LinkwitzRileyFilter<float>;
    Filter lowPass1, highPass1, allPass2, lowPass2, highPass2;
    float nyquist = 20000.0f;
};

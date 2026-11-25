#pragma once

#include "Shaper.h"

/**
    VolumeShaper — gain over time.

    The modulation value is used directly as gain: 1 = full volume, 0 = the
    Floor level. With the default "pump" shape and a 1/4 sync this gives the
    classic sidechain-ducking sound; a sine gives tremolo; a square gives a
    rhythmic gate.

    Extra parameters:
      - Floor  : how quiet the lowest point of the shape gets (dB).
      - Smooth : slew time that rounds off very sharp edges to avoid clicks.
*/
class VolumeShaper : public Shaper
{
public:
    explicit VolumeShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::volume, apvts)
    {
        floorParam  = getParam ("floor");
        smoothParam = getParam ("smooth");
        setShape (ModShape::pump());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (ShaperType::volume, "floor"), "Floor",
                                                               NormalisableRange<float> (-60.0f, 0.0f), -60.0f,
                                                               AudioParameterFloatAttributes().withLabel ("dB")));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (ShaperType::volume, "smooth"), "Smooth",
                                                               NormalisableRange<float> (0.0f, 20.0f), 1.0f,
                                                               AudioParameterFloatAttributes().withLabel ("ms")));
    }

protected:
    void prepareEffect (double, int, int) override {}

    void resetEffect() override { smoothedGain = 1.0f; }

    float neutralModValue() const noexcept override { return 1.0f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        // At -60 dB we treat the floor as true silence.
        const float floorDb = floorParam->load();
        const float floorGain = floorDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (floorDb);

        const float smoothMs = smoothParam->load();
        const float coeff = smoothMs > 0.0f ? std::exp (-1.0f / (smoothMs * 0.001f * (float) sampleRate)) : 0.0f;

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = buffer.getNumChannels();

        for (int i = 0; i < numSamples; ++i)
        {
            const float target = floorGain + (1.0f - floorGain) * mod[i];
            smoothedGain = target + coeff * (smoothedGain - target);

            for (int ch = 0; ch < numChannels; ++ch)
                data[ch][i] *= smoothedGain;
        }
    }

private:
    std::atomic<float>* floorParam = nullptr;
    std::atomic<float>* smoothParam = nullptr;
    float smoothedGain = 1.0f;
};

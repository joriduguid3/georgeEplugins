#pragma once

#include "Shaper.h"

/**
    PitchShaper — pitch that follows the shape.

    Modulation 0.5 = original pitch, 1 = +Range semitones, 0 = -Range.
    Draw a ramp for a riser, a quick dip for a "tape wobble", steps (with
    Quantize on) for melodic pitch sequences.

    How it works (delay-line pitch shifting):
      Reading a delay line slower or faster than it is written changes the
      pitch, like a tape running at a different speed. Because the read head
      would eventually run into the write head, we use TWO read heads half a
      window apart and crossfade between them, so one is always fading in
      while the other jumps back. Bigger windows sound smoother on sustained
      sounds; smaller windows suit drums.

      - Range    : maximum shift up/down in semitones
      - Window   : grain length in ms
      - Quantize : snap the shift to whole semitones
*/
class PitchShaper : public Shaper
{
public:
    explicit PitchShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::pitch, apvts)
    {
        rangeParam    = getParam ("range");
        windowParam   = getParam ("window");
        quantizeParam = getParam ("quantize");
        setShape (ModShape ({ { 0.0f, 0.5f }, { 0.5f, 0.5f, ModShape::CurveType::curve, 0.5f }, { 1.0f, 1.0f } }));
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::pitch;
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "range"), "Range",
                                                               NormalisableRange<float> (0.0f, 24.0f, 0.01f), 12.0f,
                                                               AudioParameterFloatAttributes().withLabel ("st")));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "window"), "Window",
                                                               NormalisableRange<float> (10.0f, 120.0f), 50.0f,
                                                               AudioParameterFloatAttributes().withLabel ("ms")));
        group.addChild (std::make_unique<AudioParameterBool> (makeId (t, "quantize"), "Quantize", false));
    }

protected:
    void prepareEffect (double sr, int, int numChannels) override
    {
        const int size = juce::nextPowerOfTwo ((int) (sr * 0.13) + 4);   // > max window
        lines.assign ((size_t) numChannels, std::vector<float> ((size_t) size, 0.0f));
        mask = size - 1;
    }

    void resetEffect() override
    {
        for (auto& l : lines)
            std::fill (l.begin(), l.end(), 0.0f);
        writePos = 0;
        tapPhase = 0.0f;
    }

    float neutralModValue() const noexcept override { return 0.5f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const float range = rangeParam->load();
        const bool quantize = quantizeParam->load() > 0.5f;
        const float window = windowParam->load() * 0.001f * (float) sampleRate;

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) lines.size());

        for (int i = 0; i < numSamples; ++i)
        {
            float semitones = (mod[i] * 2.0f - 1.0f) * range;
            if (quantize)
                semitones = std::round (semitones);
            const float ratio = std::exp2 (semitones / 12.0f);

            // The read heads drift relative to the write head at (1 - ratio)
            // samples per sample. tapPhase tracks that drift within one window.
            tapPhase += (1.0f - ratio) / window;
            tapPhase -= std::floor (tapPhase);

            const float phaseB = tapPhase + 0.5f - std::floor (tapPhase + 0.5f);
            const float delayA = 1.0f + tapPhase * window;
            const float delayB = 1.0f + phaseB * window;

            // Hann-window crossfade: each head is silent when it jumps, and
            // the two gains always add up to exactly 1 (sin^2 + cos^2 = 1).
            const float sinA = std::sin (juce::MathConstants<float>::pi * tapPhase);
            const float gainA = sinA * sinA;
            const float gainB = 1.0f - gainA;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& line = lines[(size_t) ch];
                line[(size_t) writePos] = data[ch][i];
                data[ch][i] = read (line, delayA) * gainA + read (line, delayB) * gainB;
            }

            writePos = (writePos + 1) & mask;
        }
    }

private:
    float read (const std::vector<float>& line, float delay) const noexcept
    {
        const float pos = (float) writePos - delay;
        const int i0 = (int) std::floor (pos);
        const float frac = pos - (float) i0;
        const float a = line[(size_t) (i0 & mask)];
        const float b = line[(size_t) ((i0 + 1) & mask)];
        return a + frac * (b - a);
    }

    std::vector<std::vector<float>> lines;
    int mask = 0, writePos = 0;
    float tapPhase = 0.0f;

    std::atomic<float>* rangeParam = nullptr;
    std::atomic<float>* windowParam = nullptr;
    std::atomic<float>* quantizeParam = nullptr;
};

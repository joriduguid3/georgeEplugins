#pragma once

#include "Shaper.h"

/**
    TimeShaper — draw playback position over time.

    Think of each LFO cycle as a short piece of tape. The x-axis is "now"
    and the y-axis is "which part of this cycle's audio should be playing":

      - A straight diagonal line (0,0)->(1,1) = normal playback (no effect)
      - A flat line                           = freeze / hold
      - A line that flattens out              = tape stop
      - A sawtooth that keeps jumping back    = stutter / repeat
      - Going downwards                       = reverse ("scratch")

    Because we can't play audio that hasn't arrived yet, the line can't go
    above the diagonal; anything above is clamped to "live".

    Under the hood this is a long delay line. The delay at each sample is
        (phase - shape) * cycleLength
    When the delay jumps (e.g. at a stutter repeat) we crossfade from the old
    read position to the new one over the Smooth time to avoid clicks.

    Depth blends between the straight diagonal (no effect) and your shape.
*/
class TimeShaper : public Shaper
{
public:
    explicit TimeShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::time, apvts)
    {
        smoothParam = getParam ("smooth");
        setShape (stutter (4));
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (ShaperType::time, "smooth"), "Smooth",
                                                               NormalisableRange<float> (0.5f, 30.0f), 4.0f,
                                                               AudioParameterFloatAttributes().withLabel ("ms")));
    }

    /** A sawtooth that repeats the first 1/n of each cycle n times. */
    static ModShape stutter (int repeats)
    {
        std::vector<ModShape::Point> pts;
        const float slice = 1.0f / (float) repeats;
        for (int k = 0; k < repeats; ++k)
        {
            pts.push_back ({ (float) k * slice, 0.0f });
            pts.push_back ({ (float) (k + 1) * slice - 0.0001f, slice });
        }
        pts.push_back ({ 1.0f, slice });
        return ModShape (std::move (pts));
    }

protected:
    void prepareEffect (double sr, int, int numChannels) override
    {
        // 12 seconds is enough for one bar at 20 BPM; longer cycles are clamped.
        const int size = juce::nextPowerOfTwo ((int) (sr * 12.0));
        lines.assign ((size_t) numChannels, std::vector<float> ((size_t) size, 0.0f));
        mask = size - 1;
        maxDelay = (float) (size - 4);
    }

    void resetEffect() override
    {
        for (auto& l : lines)
            std::fill (l.begin(), l.end(), 0.0f);
        writePos = 0;
        currentDelay = oldDelay = 0.0f;
        fadeRemaining = 0;
    }

    float neutralModValue() const noexcept override { return 0.0f; }
    bool neutralFollowsPhase() const noexcept override { return true; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const float cycle = (float) getLfo().samplesPerCycle();
        const float* phase = getPhaseBuffer();
        const int fadeLength = juce::jmax (1, (int) (smoothParam->load() * 0.001f * (float) sampleRate));
        // A change bigger than this between two samples counts as a "jump".
        const float jumpThreshold = 16.0f;

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) lines.size());

        for (int i = 0; i < numSamples; ++i)
        {
            const float target = juce::jlimit (0.0f, maxDelay, (phase[i] - mod[i]) * cycle);

            if (std::abs (target - currentDelay) > jumpThreshold)
            {
                // Start a crossfade: the old head keeps playing normally
                // (constant delay) while it fades out.
                oldDelay = currentDelay;
                fadeRemaining = fadeLength;
            }
            currentDelay = target;

            const float fadeOut = fadeRemaining > 0 ? (float) fadeRemaining / (float) fadeLength : 0.0f;
            const float gainNew = std::sin (juce::MathConstants<float>::halfPi * (1.0f - fadeOut));
            const float gainOld = std::sin (juce::MathConstants<float>::halfPi * fadeOut);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& line = lines[(size_t) ch];
                line[(size_t) writePos] = data[ch][i];

                float out = read (line, currentDelay) * gainNew;
                if (fadeRemaining > 0)
                    out += read (line, oldDelay) * gainOld;
                data[ch][i] = out;
            }

            if (fadeRemaining > 0)
                --fadeRemaining;
            writePos = (writePos + 1) & mask;
        }
    }

private:
    /** Cubic (Hermite) interpolation: smoother than linear for slowed-down audio. */
    float read (const std::vector<float>& line, float delay) const noexcept
    {
        const float pos = (float) writePos - delay;
        const int i1 = (int) std::floor (pos);
        const float t = pos - (float) i1;
        const float y0 = line[(size_t) ((i1 - 1) & mask)];
        const float y1 = line[(size_t) (i1 & mask)];
        const float y2 = line[(size_t) ((i1 + 1) & mask)];
        const float y3 = line[(size_t) ((i1 + 2) & mask)];

        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    std::vector<std::vector<float>> lines;
    int mask = 0, writePos = 0;
    float maxDelay = 0.0f;

    float currentDelay = 0.0f, oldDelay = 0.0f;
    int fadeRemaining = 0;

    std::atomic<float>* smoothParam = nullptr;
};

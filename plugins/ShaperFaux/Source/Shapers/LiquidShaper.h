#pragma once

#include "Shaper.h"

/**
    LiquidShaper — phaser, flanger and chorus driven by the shape.

    All three work by mixing the signal with a slightly altered copy of
    itself, which cancels some frequencies and boosts others. Moving that
    copy is what creates the "swooshing / watery" sound. Here the shape
    decides where the sweep is at each moment, instead of a fixed sine LFO.

      - Phaser : 6 all-pass filters whose frequency sweeps 80 Hz .. 10 kHz
      - Flanger: a very short delay (0.2 .. 8 ms) with feedback; jet-plane sweeps
      - Chorus : a longer delay (7 .. 25 ms) for thickening and detune

    Extra parameters:
      - Feedback : feeds the output back in for a stronger, more resonant effect
      - Stereo   : 0 = both sides move together, 1 = right side moves opposite
                   to the left, for a wide swirling sound
*/
class LiquidShaper : public Shaper
{
public:
    enum class Mode { phaser = 0, flanger, chorus };

    explicit LiquidShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::liquid, apvts)
    {
        modeParam     = getParam ("mode");
        feedbackParam = getParam ("feedback");
        stereoParam   = getParam ("stereo");
        setShape (ModShape::triangle());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::liquid;
        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "mode"), "Mode",
                                                                StringArray { "Phaser", "Flanger", "Chorus" }, 0));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "feedback"), "Feedback",
                                                               NormalisableRange<float> (-0.95f, 0.95f), 0.5f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "stereo"), "Stereo",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.5f));
    }

protected:
    void prepareEffect (double sr, int, int numChannels) override
    {
        channels.assign ((size_t) numChannels, {});
        const int delaySize = juce::nextPowerOfTwo ((int) (sr * 0.03) + 4);   // 30 ms is plenty
        for (auto& c : channels)
            c.delay.assign ((size_t) delaySize, 0.0f);
        delayMask = delaySize - 1;
    }

    void resetEffect() override
    {
        for (auto& c : channels)
        {
            std::fill (c.delay.begin(), c.delay.end(), 0.0f);
            c.allpass = {};
            c.lastOut = 0.0f;
        }
    }

    float neutralModValue() const noexcept override { return 0.5f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const auto mode = (Mode) (int) modeParam->load();
        const float feedback = mode == Mode::chorus ? 0.0f : feedbackParam->load();
        const float stereo = stereoParam->load();
        const float sr = (float) sampleRate;

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) channels.size());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& c = channels[(size_t) ch];
            const bool isRight = ch == 1;

            for (int i = 0; i < numSamples; ++i)
            {
                // Right channel can run "upside down" for stereo movement.
                const float m = isRight ? mod[i] + stereo * (1.0f - 2.0f * mod[i]) : mod[i];
                const float in = data[ch][i];
                float wet = 0.0f;

                if (mode == Mode::phaser)
                {
                    const float freq = 80.0f * std::pow (125.0f, m);   // 80 Hz .. 10 kHz
                    const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (freq, sr * 0.45f) / sr);
                    const float a = (t - 1.0f) / (t + 1.0f);

                    float x = in + feedback * c.lastOut;
                    for (auto& stage : c.allpass)
                        x = stage.process (x, a);
                    c.lastOut = x;
                    wet = x;
                }
                else
                {
                    const float minMs = mode == Mode::flanger ? 0.2f : 7.0f;
                    const float maxMs = mode == Mode::flanger ? 8.0f : 25.0f;
                    const float delayMs = minMs * std::pow (maxMs / minMs, m);
                    const float delaySamples = delayMs * 0.001f * sr;

                    wet = readDelay (c, delaySamples);
                    c.delay[(size_t) c.writePos] = in + feedback * wet;
                    c.writePos = (c.writePos + 1) & delayMask;
                }

                data[ch][i] = 0.5f * (in + wet);
            }
        }
    }

private:
    /** First-order all-pass: passes all frequencies but shifts their phase. */
    struct AllPass
    {
        float x1 = 0.0f, y1 = 0.0f;
        float process (float x, float a) noexcept
        {
            const float y = a * x + x1 - a * y1;
            x1 = x;
            y1 = y;
            return y;
        }
    };

    struct Channel
    {
        std::array<AllPass, 6> allpass {};
        float lastOut = 0.0f;
        std::vector<float> delay;
        int writePos = 0;
    };

    /** Reads the delay line `delaySamples` behind the write head, with linear interpolation. */
    float readDelay (const Channel& c, float delaySamples) const noexcept
    {
        const float readPos = (float) c.writePos - delaySamples;
        const int i0 = (int) std::floor (readPos);
        const float frac = readPos - (float) i0;
        const float a = c.delay[(size_t) (i0 & delayMask)];
        const float b = c.delay[(size_t) ((i0 + 1) & delayMask)];
        return a + frac * (b - a);
    }

    std::vector<Channel> channels;
    int delayMask = 0;

    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* stereoParam = nullptr;
};

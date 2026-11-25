#pragma once

#include "Shaper.h"
#include <juce_dsp/juce_dsp.h>

/**
    ReverbShaper — reverb you can play rhythmically.

    The modulation controls one of two points in the reverb path:

      - Send   : how much audio goes INTO the reverb. Rhythmic sends, e.g.
                 only the snare hits on 2 and 4 get reverb.
      - Return : how much reverb comes OUT. Gate or duck the tail in time,
                 e.g. the classic 80s gated reverb, or reverb that swells
                 between the beats.

    Output = dry + reverb * Level. The Shaper's Mix knob then blends that with
    the plain dry signal.

    The reverb itself is JUCE's built-in Freeverb-style algorithm.
*/
class ReverbShaper : public Shaper
{
public:
    enum class Target { send = 0, ret };

    explicit ReverbShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::reverb, apvts)
    {
        targetParam = getParam ("target");
        sizeParam   = getParam ("size");
        dampParam   = getParam ("damp");
        widthParam  = getParam ("width");
        levelParam  = getParam ("level");
        setShape (ModShape::square());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::reverb;
        NormalisableRange<float> unit (0.0f, 1.0f);

        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "target"), "Mod Target",
                                                                StringArray { "Send", "Return" }, 1));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "size"), "Size", unit, 0.7f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "damp"), "Damping", unit, 0.4f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "width"), "Width", unit, 1.0f));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "level"), "Level",
                                                               NormalisableRange<float> (-36.0f, 6.0f), -6.0f,
                                                               AudioParameterFloatAttributes().withLabel ("dB")));
    }

protected:
    void prepareEffect (double sr, int maxBlockSize, int numChannels) override
    {
        reverb.prepare ({ sr, (juce::uint32) maxBlockSize, (juce::uint32) numChannels });
        wetBuffer.setSize (numChannels, maxBlockSize);
    }

    void resetEffect() override { reverb.reset(); }

    float neutralModValue() const noexcept override { return 1.0f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        juce::dsp::Reverb::Parameters p;
        p.roomSize = sizeParam->load();
        p.damping = dampParam->load();
        p.width = widthParam->load();
        p.wetLevel = 1.0f;
        p.dryLevel = 0.0f;
        reverb.setParameters (p);

        const bool modulateSend = (Target) (int) targetParam->load() == Target::send;
        const float level = juce::Decibels::decibelsToGain (levelParam->load());
        const int numChannels = juce::jmin (buffer.getNumChannels(), wetBuffer.getNumChannels());

        // 1. Copy the input into the reverb buffer (scaled per sample for Send)
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* wet = wetBuffer.getWritePointer (ch);
            const auto* in = buffer.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
                wet[i] = modulateSend ? in[i] * mod[i] : in[i];
        }

        // 2. Run the reverb (100% wet)
        juce::dsp::AudioBlock<float> block (wetBuffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (block));

        // 3. Add the reverb back on top of the dry signal (scaled for Return)
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* wet = wetBuffer.getReadPointer (ch);
            auto* out = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                out[i] += wet[i] * level * (modulateSend ? 1.0f : mod[i]);
        }
    }

private:
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> wetBuffer;

    std::atomic<float>* targetParam = nullptr;
    std::atomic<float>* sizeParam = nullptr;
    std::atomic<float>* dampParam = nullptr;
    std::atomic<float>* widthParam = nullptr;
    std::atomic<float>* levelParam = nullptr;
};

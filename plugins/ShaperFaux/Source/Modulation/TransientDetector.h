#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Detects drum hits and other sudden attacks in an audio signal.

    It runs two envelope followers at once: a FAST one that reacts instantly
    and a SLOW one that tracks the average level. When the fast one jumps well
    above the slow one, that's a transient. A short hold-off stops one hit from
    triggering several times.

    Used for "audio trigger" mode: restart a Shaper's LFO on every kick drum.
*/
class TransientDetector
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        fastCoeff = std::exp (-1.0f / (0.0005f * (float) sampleRate));  // 0.5 ms
        slowCoeff = std::exp (-1.0f / (0.050f * (float) sampleRate));   // 50 ms
        setHoldOffMs (holdOffMs);
        reset();
    }

    void reset() noexcept { fast = slow = 0.0f; holdOffCounter = 0; }

    /** How far above the average the attack must jump. 0 = very sensitive, 1 = only big hits. */
    void setThreshold (float amount01) noexcept
    {
        ratio = juce::jmap (juce::jlimit (0.0f, 1.0f, amount01), 1.2f, 6.0f);
    }

    /** Minimum time between two detected transients. */
    void setHoldOffMs (float ms) noexcept
    {
        holdOffMs = ms;
        holdOffSamples = (int) (ms * 0.001f * (float) sampleRate);
    }

    /** Feed one mono sample. Returns true on the sample where a transient starts. */
    bool process (float input) noexcept
    {
        const float level = std::abs (input);
        fast = level + fastCoeff * (fast - level);
        slow = level + slowCoeff * (slow - level);

        if (holdOffCounter > 0)
        {
            --holdOffCounter;
            return false;
        }

        if (fast > minimumLevel && fast > slow * ratio)
        {
            holdOffCounter = holdOffSamples;
            return true;
        }
        return false;
    }

private:
    static constexpr float minimumLevel = 0.01f;   // about -40 dB: ignore noise

    double sampleRate = 44100.0;
    float fastCoeff = 0.0f, slowCoeff = 0.0f;
    float fast = 0.0f, slow = 0.0f;
    float ratio = 2.0f;
    float holdOffMs = 60.0f;
    int holdOffSamples = 0, holdOffCounter = 0;
};

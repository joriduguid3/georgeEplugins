#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Tracks how loud the incoming audio is, as a smooth 0..1 control signal.

    - Attack: how quickly the envelope rises when the audio gets louder.
    - Release: how quickly it falls when the audio gets quieter.
    - Sensitivity: input gain in dB before detection (turn up for quiet sources).

    The level is converted to decibels and mapped so -60 dB -> 0 and 0 dB -> 1,
    which feels much more natural than a raw linear level.
*/
class EnvelopeFollower
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        updateCoefficients();
        reset();
    }

    void reset() noexcept { envelope = 0.0f; }

    void setAttackMs (float ms) noexcept       { attackMs = juce::jmax (0.1f, ms); updateCoefficients(); }
    void setReleaseMs (float ms) noexcept      { releaseMs = juce::jmax (1.0f, ms); updateCoefficients(); }
    void setSensitivityDb (float db) noexcept  { sensitivity = juce::Decibels::decibelsToGain (db); }

    /** Feed one sample (already summed to mono). Returns the new 0..1 value. */
    float process (float input) noexcept
    {
        const float level = std::abs (input) * sensitivity;
        const float coeff = level > envelope ? attackCoeff : releaseCoeff;
        envelope = level + coeff * (envelope - level);
        return getValue();
    }

    /** Current envelope mapped to 0..1. */
    float getValue() const noexcept
    {
        const float db = juce::Decibels::gainToDecibels (envelope, floorDb);
        return juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb);
    }

    /** Current raw linear level (useful for transient detection). */
    float getLinear() const noexcept { return envelope; }

private:
    static constexpr float floorDb = -60.0f;

    void updateCoefficients() noexcept
    {
        // Standard one-pole smoothing: reaches ~63% of the target in `ms`.
        auto coeffFor = [this] (float ms) { return std::exp (-1.0f / (ms * 0.001f * (float) sampleRate)); };
        attackCoeff = coeffFor (attackMs);
        releaseCoeff = coeffFor (releaseMs);
    }

    double sampleRate = 44100.0;
    float attackMs = 5.0f, releaseMs = 120.0f;
    float attackCoeff = 0.0f, releaseCoeff = 0.0f;
    float sensitivity = 1.0f;
    float envelope = 0.0f;
};

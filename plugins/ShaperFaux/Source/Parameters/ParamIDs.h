#pragma once

#include <juce_core/juce_core.h>

/**
    String IDs for every automatable parameter.

    Hosts save automation and presets against these IDs, so once the plugin
    is in use, NEVER rename an ID. You can change the display name freely.
*/
namespace ParamIDs
{
    // Bump this when you add/remove parameters in a way that changes meaning.
    // Hosts use it to keep old automation working.
    inline constexpr int version = 1;

    // Global
    inline const juce::String inputGain  { "in_gain" };
    inline const juce::String outputGain { "out_gain" };
    inline const juce::String mix        { "mix" };

    // Envelope follower (shared by every Shaper that uses "Envelope" as its source)
    inline const juce::String envAttack      { "env_atk" };
    inline const juce::String envRelease     { "env_rel" };
    inline const juce::String envSensitivity { "env_sens" };

    // Triggering: how sensitive audio/sidechain transient detection is
    inline const juce::String triggerSensitivity { "trig_sens" };

    // Multiband crossover frequencies
    inline const juce::String crossoverLow  { "xover_low" };
    inline const juce::String crossoverHigh { "xover_high" };

    /** Per-Shaper parameters are named "<key>_<suffix>", e.g. "vol_depth". */
    namespace ShaperSuffix
    {
        inline constexpr const char* enabled  = "on";
        inline constexpr const char* mix      = "mix";
        inline constexpr const char* depth    = "depth";
        inline constexpr const char* source   = "src";
        inline constexpr const char* sync     = "sync";
        inline constexpr const char* division = "div";
        inline constexpr const char* rate     = "rate";
        inline constexpr const char* phase    = "phase";
        inline constexpr const char* band     = "band";
        inline constexpr const char* trigger  = "trig";
        inline constexpr const char* loop     = "loop";
    }

    inline juce::String forShaper (const char* key, const char* suffix)
    {
        return juce::String (key) + "_" + suffix;
    }

    /** Helper that turns an ID into the versioned form JUCE wants. */
    inline juce::ParameterID make (const juce::String& id) { return { id, version }; }
}

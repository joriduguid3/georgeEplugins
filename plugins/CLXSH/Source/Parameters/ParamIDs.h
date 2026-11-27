#pragma once

#include <juce_core/juce_core.h>

/**
    String IDs for every automatable parameter.

    Hosts save automation and presets against these IDs, so once the plugin
    is in use, NEVER rename an ID. You can change the display name freely.
*/
namespace ParamIDs
{
    inline constexpr int version = 1;

    // Analysis
    inline const juce::String content     { "content" };      // Vocals, Rap, ... Full Range
    inline const juce::String mode        { "mode" };         // Dynamic / Steady

    // Reduction
    inline const juce::String reduction   { "reduction" };    // master reduction, dB
    inline const juce::String precision   { "precision" };
    inline const juce::String attack      { "attack" };
    inline const juce::String release     { "release" };

    // The four bands: one reduction amount each, plus the three crossover
    // frequencies between them. IDs look like "b2_amount", "xover1".
    inline constexpr int numBands = 4;
    inline juce::String bandAmount (int index) { return "b" + juce::String (index + 1) + "_amount"; }
    inline juce::String crossover (int index)  { return "xover" + juce::String (index + 1); }   // 0..2

    // Stereo
    inline const juce::String stereoMode  { "stereo_mode" };  // L/R or M/S
    inline const juce::String balance     { "balance" };

    // Output / monitoring
    inline const juce::String outGain     { "out_gain" };
    inline const juce::String delta       { "delta" };
    inline const juce::String bypass      { "bypass" };

    /** Helper that turns an ID into the versioned form JUCE wants. */
    inline juce::ParameterID make (const juce::String& id) { return { id, version }; }
}

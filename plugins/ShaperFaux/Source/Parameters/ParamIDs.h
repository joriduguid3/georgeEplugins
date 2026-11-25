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

    inline const juce::String inputGain  { "in_gain" };
    inline const juce::String outputGain { "out_gain" };
    inline const juce::String mix        { "mix" };

    /** Helper that turns an ID into the versioned form JUCE wants. */
    inline juce::ParameterID make (const juce::String& id) { return { id, version }; }
}

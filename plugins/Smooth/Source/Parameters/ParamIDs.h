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

    // Core suppression
    inline const juce::String mode        { "mode" };        // Soft / Hard
    inline const juce::String depth       { "depth" };
    inline const juce::String detail      { "detail" };
    inline const juce::String attack      { "attack" };
    inline const juce::String release     { "release" };
    inline const juce::String maxCut      { "max_cut" };

    // Frequency-dependent shaping
    inline const juce::String detailTilt  { "detail_tilt" };
    inline const juce::String attackTilt  { "attack_tilt" };
    inline const juce::String releaseTilt { "release_tilt" };

    // Stereo
    inline const juce::String stereoMode  { "stereo_mode" };  // L/R or M/S
    inline const juce::String stereoLink  { "stereo_link" };
    inline const juce::String stereoFocus { "stereo_focus" };

    // Output / monitoring
    inline const juce::String wetTrim     { "wet_trim" };
    inline const juce::String mix         { "mix" };
    inline const juce::String outGain     { "out_gain" };
    inline const juce::String bypass      { "bypass" };
    inline const juce::String delta       { "delta" };

    // Quality / latency
    inline const juce::String quality     { "quality" };      // Normal / High / Ultra
    inline const juce::String phase       { "phase" };        // Minimum / Linear
    inline const juce::String lowLatency  { "low_latency" };

    // External sidechain
    inline const juce::String scEnable    { "sc_enable" };
    inline const juce::String scListen    { "sc_listen" };

    //==========================================================================
    // Depth-curve bands: 8 slots, each with the same set of parameters.
    // IDs look like "b3_freq". `active` means the band exists on the graph;
    // `enable` is its bypass switch (keeps settings while off).
    inline constexpr int numBands = 8;

    enum class BandParam { active, enable, type, freq, sens, width, focus };

    inline juce::String band (int index, BandParam p)
    {
        static const char* suffix[] = { "active", "enable", "type", "freq", "sens", "width", "focus" };
        return "b" + juce::String (index + 1) + "_" + suffix[(int) p];
    }

    /** Helper that turns an ID into the versioned form JUCE wants. */
    inline juce::ParameterID make (const juce::String& id) { return { id, version }; }
}

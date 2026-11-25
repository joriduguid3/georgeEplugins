#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamIDs.h"
#include "../Engine/ShaperEngine.h"

/**
    Builds the list of every parameter the plugin exposes to the host.

    The AudioProcessorValueTreeState (APVTS) takes this layout and handles
    host automation, undo, and saving/loading values for us.
*/
namespace ParameterLayout
{
    inline juce::NormalisableRange<float> decibelRange (float min, float max)
    {
        return { min, max, 0.01f };
    }

    inline void addGlobalParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using namespace juce;

        auto dbAttrs = AudioParameterFloatAttributes().withLabel ("dB");
        auto pctAttrs = AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })
                            .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; });

        layout.add (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::inputGain), "Input",
                                                           decibelRange (-24.0f, 24.0f), 0.0f, dbAttrs));
        layout.add (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::outputGain), "Output",
                                                           decibelRange (-24.0f, 24.0f), 0.0f, dbAttrs));
        layout.add (std::make_unique<AudioParameterFloat> (ParamIDs::make (ParamIDs::mix), "Mix",
                                                           NormalisableRange<float> (0.0f, 1.0f), 1.0f, pctAttrs));
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout create()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        addGlobalParameters (layout);
        ShaperEngine::addParameters (layout);   // envelope follower + every Shaper
        return layout;
    }
}

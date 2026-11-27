#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamIDs.h"

/**
    Builds the list of every parameter CLXSH exposes to the host.

    The product description leaves the numbers open, so these are our
    choices (all easy to change here before you use the plugin in projects):

      Master Reduction   0 .. 24 dB          (default 6 dB)
      Band 1-4 Amount    0 .. 200 %          (default 100 % = the master amount)
      Crossovers         Low | 120 Hz | Low-Mid | 800 Hz | High-Mid | 5 kHz | High
      Precision          0 .. 100 %          (0 = ~2 octave wide cuts, 100 = ~1/8 octave)
      Attack             1 .. 200 ms         (default 10 ms)
      Release            10 .. 1000 ms       (default 150 ms)
      Balance            -100 .. +100 %      (L/R: left..right, M/S: mid..side)
      Out Gain           -12 .. +12 dB
*/
namespace ParameterLayout
{
    /** Content types, in the order of the choice parameter. */
    inline const juce::StringArray contentNames { "Vocals", "Rap", "Dialogue", "Choir", "Bass", "Brass",
                                                  "Guitar", "Kick", "Piano", "Snare", "Full Range" };

    inline const juce::StringArray modeNames       { "Dynamic", "Steady" };
    inline const juce::StringArray stereoModeNames { "L/R", "M/S" };
    inline const juce::StringArray bandNames       { "Low", "Low-Mid", "High-Mid", "High" };

    /** Crossover ranges and defaults (Hz). */
    struct CrossoverSpec { float min, max, def; };
    inline constexpr CrossoverSpec crossoverSpecs[3] = { { 40.0f, 400.0f, 120.0f },
                                                         { 200.0f, 3000.0f, 800.0f },
                                                         { 1500.0f, 14000.0f, 5000.0f } };

    /** A range from min to max whose middle sits at `centre`. */
    inline juce::NormalisableRange<float> skewed (float min, float max, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (min, max, step);
        r.setSkewForCentre (centre);
        return r;
    }

    /** "1k2" style for kHz, plain numbers below 1 kHz. */
    inline juce::String formatHz (float v)
    {
        if (v >= 1000.0f)
        {
            const auto k = (int) (v / 1000.0f);
            const auto frac = juce::roundToInt ((v - (float) k * 1000.0f) / 100.0f);
            return frac >= 10 ? juce::String (k + 1) + "k0" : juce::String (k) + "k" + juce::String (frac);
        }
        return juce::String (juce::roundToInt (v));
    }

    inline float parseHz (const juce::String& s)
    {
        auto t = s.trim().toLowerCase();
        if (t.containsChar ('k'))
        {
            const auto whole = t.upToFirstOccurrenceOf ("k", false, false).getFloatValue();
            const auto frac = t.fromFirstOccurrenceOf ("k", false, false).retainCharacters ("0123456789");
            return (whole + (frac.isEmpty() ? 0.0f : ("0." + frac).getFloatValue())) * 1000.0f;
        }
        return t.getFloatValue();
    }

    inline void add (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        using namespace juce;
        using P = AudioParameterFloat;

        auto attrs = [] (const String& unit, int decimals)
        {
            return AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([decimals] (float v, int) { return String (v, decimals); });
        };
        auto pctAttrs = AudioParameterFloatAttributes()
                            .withLabel ("%")
                            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)); })
                            .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; });
        auto hzAttrs = AudioParameterFloatAttributes()
                           .withLabel ("Hz")
                           .withStringFromValueFunction ([] (float v, int) { return formatHz (v); })
                           .withValueFromStringFunction ([] (const String& s) { return parseHz (s); });

        // Analysis
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::content), "Content", contentNames, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::mode), "Mode", modeNames, 0));

        // Reduction
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::reduction), "Reduction",
                                         NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, attrs ("dB", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::precision), "Precision",
                                         NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f, pctAttrs));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::attack), "Attack",
                                         skewed (1.0f, 200.0f, 20.0f, 0.1f), 10.0f, attrs ("ms", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::release), "Release",
                                         skewed (10.0f, 1000.0f, 150.0f, 1.0f), 150.0f, attrs ("ms", 0)));

        // Bands
        for (int b = 0; b < ParamIDs::numBands; ++b)
            layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::bandAmount (b)), bandNames[b] + " Amount",
                                             NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f, pctAttrs));
        for (int x = 0; x < 3; ++x)
        {
            const auto& spec = crossoverSpecs[x];
            layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::crossover (x)),
                                             "Crossover " + String (x + 1),
                                             skewed (spec.min, spec.max, std::sqrt (spec.min * spec.max)),
                                             spec.def, hzAttrs));
        }

        // Stereo
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::stereoMode), "Stereo Mode", stereoModeNames, 0));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::balance), "Balance",
                                         NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f, pctAttrs));

        // Output
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::outGain), "Out Gain",
                                         NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, attrs ("dB", 1)));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::delta), "Delta", false));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::bypass), "Bypass", false));
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout create()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        add (layout);
        return layout;
    }
}

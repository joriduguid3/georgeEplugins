#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParamIDs.h"

/**
    Builds the list of every parameter Smooth exposes to the host.

    Ranges are chosen so the knobs feel right: times and frequencies use a
    skewed (logarithmic-feeling) range, everything else is linear.
*/
namespace ParameterLayout
{
    /** Band shape names, in the order of the choice parameter. */
    inline const juce::StringArray bandTypeNames { "Low Cut", "Low Shelf", "High Shelf", "High Cut",
                                                   "Bell", "Band Pass", "Band Reject", "Tilt" };

    inline const juce::StringArray modeNames       { "Soft", "Hard" };
    inline const juce::StringArray stereoModeNames { "L/R", "M/S" };
    inline const juce::StringArray qualityNames    { "Normal", "High", "Ultra" };
    inline const juce::StringArray phaseNames      { "Minimum", "Linear" };

    /** A range from min to max whose middle sits at `centre`. */
    inline juce::NormalisableRange<float> skewed (float min, float max, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (min, max, step);
        r.setSkewForCentre (centre);
        return r;
    }

    /** Default band frequencies, spread across the spectrum. */
    inline float defaultBandFrequency (int index)
    {
        static const float f[ParamIDs::numBands] = { 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 12000.0f };
        return f[index];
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
                           .withStringFromValueFunction ([] (float v, int)
                           {
                               // "2k0" style for kHz, like a studio desk
                               if (v >= 1000.0f)
                               {
                                   const auto k = (int) (v / 1000.0f);
                                   const auto frac = roundToInt ((v - (float) k * 1000.0f) / 100.0f);
                                   return frac >= 10 ? String (k + 1) + "k0" : String (k) + "k" + String (frac);
                               }
                               return String (roundToInt (v));
                           })
                           .withValueFromStringFunction ([] (const String& s)
                           {
                               auto t = s.trim().toLowerCase();
                               if (t.containsChar ('k'))
                               {
                                   const auto whole = t.upToFirstOccurrenceOf ("k", false, false).getFloatValue();
                                   const auto frac = t.fromFirstOccurrenceOf ("k", false, false).retainCharacters ("0123456789");
                                   return (whole + (frac.isEmpty() ? 0.0f : ("0." + frac).getFloatValue())) * 1000.0f;
                               }
                               return t.getFloatValue();
                           });

        // Core
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::mode), "Mode", modeNames, 0));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::depth), "Depth",
                                         NormalisableRange<float> (0.0f, 20.0f, 0.1f), 6.0f, attrs ("", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::detail), "Detail",
                                         NormalisableRange<float> (0.0f, 10.0f, 0.1f), 5.0f, attrs ("", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::attack), "Attack",
                                         skewed (0.5f, 200.0f, 10.0f, 0.1f), 5.0f, attrs ("ms", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::release), "Release",
                                         skewed (5.0f, 1000.0f, 100.0f, 1.0f), 80.0f, attrs ("ms", 0)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::maxCut), "Max Cut",
                                         NormalisableRange<float> (1.0f, 36.0f, 0.5f), 18.0f, attrs ("dB", 1)));

        // Tilts: -100% .. +100%. Positive = more of it in the highs.
        for (const auto& [id, name] : { std::pair { ParamIDs::detailTilt, "Detail Tilt" },
                                        std::pair { ParamIDs::attackTilt, "Attack Tilt" },
                                        std::pair { ParamIDs::releaseTilt, "Release Tilt" } })
            layout.add (std::make_unique<P> (ParamIDs::make (id), name, NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f, pctAttrs));

        // Stereo
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::stereoMode), "Stereo Mode", stereoModeNames, 0));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::stereoLink), "Stereo Link",
                                         NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f, pctAttrs));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::stereoFocus), "Stereo Focus",
                                         NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f, pctAttrs));

        // Output
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::wetTrim), "Trim",
                                         NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, attrs ("dB", 1)));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::mix), "Mix",
                                         NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f, pctAttrs));
        layout.add (std::make_unique<P> (ParamIDs::make (ParamIDs::outGain), "Out Gain",
                                         NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, attrs ("dB", 1)));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::bypass), "Bypass", false));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::delta), "Delta", false));

        // Quality / latency
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::quality), "Quality", qualityNames, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParamIDs::make (ParamIDs::phase), "Phase", phaseNames, 0));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::lowLatency), "Low Latency", false));

        // Sidechain
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::scEnable), "Sidechain", false));
        layout.add (std::make_unique<AudioParameterBool> (ParamIDs::make (ParamIDs::scListen), "SC Listen", false));

        // Depth-curve bands
        for (int b = 0; b < ParamIDs::numBands; ++b)
        {
            using BP = ParamIDs::BandParam;
            const auto prefix = "Band " + String (b + 1) + " ";
            auto id = [b] (BP p) { return ParamIDs::make (ParamIDs::band (b, p)); };

            layout.add (std::make_unique<AudioParameterBool> (id (BP::active), prefix + "Active", false));
            layout.add (std::make_unique<AudioParameterBool> (id (BP::enable), prefix + "Enable", true));
            layout.add (std::make_unique<AudioParameterChoice> (id (BP::type), prefix + "Type", bandTypeNames, 4));
            layout.add (std::make_unique<P> (id (BP::freq), prefix + "Freq",
                                             skewed (20.0f, 20000.0f, 1000.0f), defaultBandFrequency (b), hzAttrs));
            layout.add (std::make_unique<P> (id (BP::sens), prefix + "Sens",
                                             NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f, attrs ("dB", 1)));
            layout.add (std::make_unique<P> (id (BP::width), prefix + "Width",
                                             skewed (0.1f, 6.0f, 1.5f, 0.01f), 2.0f, attrs ("oct", 1)));
            layout.add (std::make_unique<P> (id (BP::focus), prefix + "Focus",
                                             NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f, pctAttrs));
        }
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout create()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        add (layout);
        return layout;
    }
}

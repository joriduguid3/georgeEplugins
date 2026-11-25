#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParamIDs.h"
#include "../Dsp/DepthCurve.h"

/**
    The built-in presets, grouped by what they're for.

    Each preset is plain data: a list of (parameter ID, real value) pairs.
    Anything a preset doesn't mention stays at its default, so presets stay
    short and readable, and keep working when new parameters are added.
*/
namespace FactoryPresets
{
    struct Preset
    {
        juce::String name, category;
        std::vector<std::pair<juce::String, float>> values;
    };

    inline const juce::StringArray categories { "General", "Vocals", "Drums", "Instruments", "Bass",
                                                "Mix Bus", "Mastering", "Sound Design" };

    /** Small helper for writing presets: core settings + bands. */
    struct P
    {
        Preset preset;

        P (const juce::String& name, const juce::String& category) { preset.name = name; preset.category = category; }

        P& set (const juce::String& id, float v) { preset.values.emplace_back (id, v); return *this; }

        P& core (float depth, float detail, float attack, float release)
        {
            return set (ParamIDs::depth, depth).set (ParamIDs::detail, detail)
                  .set (ParamIDs::attack, attack).set (ParamIDs::release, release);
        }

        P& band (DepthCurve::BandType type, float freq, float sens, float width, float focus = 0.0f)
        {
            using BP = ParamIDs::BandParam;
            const int i = numBands++;
            jassert (i < ParamIDs::numBands);
            return set (ParamIDs::band (i, BP::active), 1.0f)
                  .set (ParamIDs::band (i, BP::type), (float) type)
                  .set (ParamIDs::band (i, BP::freq), freq)
                  .set (ParamIDs::band (i, BP::sens), sens)
                  .set (ParamIDs::band (i, BP::width), width)
                  .set (ParamIDs::band (i, BP::focus), focus);
        }

        operator Preset() const { return preset; }
        int numBands = 0;
    };

    inline const std::vector<Preset>& all()
    {
        using T = DepthCurve::BandType;
        using namespace ParamIDs;
        static const std::vector<Preset> presets {
            P ("Init", "General"),
            P ("Gentle Smoothing", "General").core (4.0f, 5.0f, 8.0f, 120.0f),

            P ("Vocal De-Harsh", "Vocals").core (7.0f, 6.5f, 3.0f, 60.0f)
                .band (T::lowCut, 250.0f, 0.0f, 1.0f).band (T::bell, 3500.0f, 4.0f, 2.0f),
            P ("Sibilance Tamer", "Vocals").core (9.0f, 7.5f, 1.0f, 40.0f)
                .band (T::lowCut, 4000.0f, 0.0f, 0.7f).band (T::bell, 7000.0f, 6.0f, 1.5f),
            P ("Nasal Fix", "Vocals").core (6.0f, 6.0f, 5.0f, 90.0f)
                .band (T::lowCut, 300.0f, 0.0f, 1.0f).band (T::highCut, 3500.0f, 0.0f, 1.0f).band (T::bell, 1000.0f, 5.0f, 1.2f),

            P ("Overhead Smoother", "Drums").core (8.0f, 8.0f, 8.0f, 80.0f)
                .band (T::lowCut, 2000.0f, 0.0f, 1.5f),
            P ("Snare Ring", "Drums").core (9.0f, 9.0f, 15.0f, 120.0f).set (attackTilt, 0.4f)
                .band (T::highCut, 2000.0f, 0.0f, 1.0f).band (T::bell, 250.0f, 6.0f, 1.5f),
            P ("Tom Resonance", "Drums").core (8.0f, 8.5f, 20.0f, 200.0f)
                .band (T::highCut, 1500.0f, 0.0f, 1.0f).band (T::bell, 120.0f, 6.0f, 2.0f),

            P ("Harsh Guitar", "Instruments").core (7.0f, 6.0f, 4.0f, 70.0f)
                .band (T::lowCut, 800.0f, 0.0f, 1.0f).band (T::bell, 3000.0f, 5.0f, 2.0f),
            P ("Acoustic Gentle", "Instruments").core (5.0f, 5.0f, 6.0f, 100.0f)
                .band (T::tilt, 1000.0f, 4.0f, 3.0f),
            P ("Synth Resonance", "Instruments").core (10.0f, 9.0f, 2.0f, 50.0f).set (detailTilt, 0.3f),

            P ("Low-Mid Mud", "Bass").core (7.0f, 4.0f, 20.0f, 150.0f).set (attackTilt, 0.5f)
                .band (T::lowCut, 80.0f, 0.0f, 1.0f).band (T::highCut, 1000.0f, 0.0f, 1.0f).band (T::bell, 300.0f, 6.0f, 1.5f),
            P ("Boom Control", "Bass").core (6.0f, 3.0f, 25.0f, 200.0f).set (attackTilt, 0.6f)
                .band (T::highCut, 400.0f, 0.0f, 1.0f).band (T::lowShelf, 150.0f, 4.0f, 1.0f),

            P ("Bus Smooth", "Mix Bus").core (4.0f, 4.0f, 10.0f, 120.0f),
            P ("Vocal Space (Sidechain)", "Mix Bus").core (8.0f, 3.0f, 5.0f, 100.0f)
                .set (mode, 1.0f).set (scEnable, 1.0f).band (T::bell, 2000.0f, 4.0f, 3.0f),
            P ("Side Harshness", "Mix Bus").core (6.0f, 6.0f, 5.0f, 100.0f)
                .set (stereoMode, 1.0f).set (stereoLink, 0.0f).set (stereoFocus, 0.6f),

            P ("Master Polish", "Mastering").core (3.0f, 6.0f, 15.0f, 200.0f).set (phase, 1.0f).set (quality, 1.0f)
                .band (T::lowCut, 40.0f, 0.0f, 1.0f),
            P ("Master Harshness", "Mastering").core (4.0f, 6.0f, 10.0f, 150.0f).set (phase, 1.0f)
                .band (T::bell, 4000.0f, 3.0f, 2.5f),

            P ("Spectral Flatten", "Sound Design").core (18.0f, 9.0f, 0.5f, 20.0f)
                .set (mode, 1.0f).set (maxCut, 36.0f).set (quality, 2.0f),
            P ("Resonant Carve", "Sound Design").core (14.0f, 2.0f, 1.0f, 300.0f).set (mode, 1.0f).set (maxCut, 30.0f)
                .band (T::tilt, 1000.0f, 8.0f, 2.0f).band (T::bandReject, 600.0f, 0.0f, 0.8f),
        };
        return presets;
    }

    /** Sets every parameter to its default, then applies the preset's values. */
    inline void apply (const Preset& preset, juce::AudioProcessorValueTreeState& apvts,
                       const juce::StringArray& keepUnchanged = {})
    {
        for (auto* p : apvts.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (! keepUnchanged.contains (ranged->paramID))
                    ranged->setValueNotifyingHost (ranged->getDefaultValue());

        for (const auto& [id, value] : preset.values)
            if (auto* p = apvts.getParameter (id))
                if (! keepUnchanged.contains (id))
                    p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
}

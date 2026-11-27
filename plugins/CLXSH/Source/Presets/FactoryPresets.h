#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterLayout.h"
#include "../Dsp/ContentProfiles.h"

/**
    The built-in presets: one per mixing situation from the CLXSH description
    (vocal clarity, kick vs bass, room mic bleed, ...).

    Each preset is plain data: a list of (parameter ID, real value) pairs.
    Anything a preset doesn't mention stays at its default, so presets stay
    short and readable, and keep working when new parameters are added.

    Factory presets never contain a learned profile: load one, then press
    Learn with your own material playing.
*/
namespace FactoryPresets
{
    struct Preset
    {
        juce::String name, category;
        std::vector<std::pair<juce::String, float>> values;
    };

    inline const juce::StringArray categories { "General", "Vocals & Speech", "Drums", "Instruments", "Recording" };

    /** Small helper for writing presets. */
    struct P
    {
        Preset preset;

        P (const juce::String& name, const juce::String& category) { preset.name = name; preset.category = category; }

        P& set (const juce::String& id, float v) { preset.values.emplace_back (id, v); return *this; }

        P& source (ContentProfiles::Type content, bool steady = false)
        {
            return set (ParamIDs::content, (float) content).set (ParamIDs::mode, steady ? 1.0f : 0.0f);
        }

        P& core (float reductionDb, float precision, float attackMs, float releaseMs)
        {
            return set (ParamIDs::reduction, reductionDb).set (ParamIDs::precision, precision)
                  .set (ParamIDs::attack, attackMs).set (ParamIDs::release, releaseMs);
        }

        /** Low, Low-Mid, High-Mid, High amounts (1 = 100 %). */
        P& bands (float low, float lowMid, float highMid, float high)
        {
            return set (ParamIDs::bandAmount (0), low).set (ParamIDs::bandAmount (1), lowMid)
                  .set (ParamIDs::bandAmount (2), highMid).set (ParamIDs::bandAmount (3), high);
        }

        operator Preset() const { return preset; }
    };

    inline const std::vector<Preset>& all()
    {
        using C = ContentProfiles::Type;
        static const std::vector<Preset> presets {
            P ("Init", "General"),
            P ("Gentle Full Range", "General").source (C::fullRange, true).core (3.0f, 0.2f, 30.0f, 400.0f).bands (1.0f, 1.0f, 1.0f, 1.0f),

            P ("Vocal Clarity", "Vocals & Speech").source (C::vocals).core (6.0f, 0.4f, 15.0f, 200.0f).bands (0.0f, 0.7f, 1.0f, 0.6f),
            P ("Vocal vs Guitars", "Vocals & Speech").source (C::vocals).core (5.0f, 0.7f, 10.0f, 180.0f).bands (0.0f, 0.3f, 1.0f, 0.4f),
            P ("Rap Over Beat", "Vocals & Speech").source (C::rap).core (7.0f, 0.45f, 10.0f, 150.0f).bands (0.2f, 1.0f, 1.0f, 0.5f),
            P ("Dialogue Over Music", "Vocals & Speech").source (C::dialogue).core (8.0f, 0.3f, 20.0f, 300.0f).bands (0.0f, 0.8f, 1.0f, 0.6f),
            P ("Choir Space", "Vocals & Speech").source (C::choir, true).core (4.0f, 0.25f, 40.0f, 500.0f).bands (0.0f, 1.0f, 0.8f, 0.4f),

            P ("Kick vs Bass", "Drums").source (C::kick).core (9.0f, 0.6f, 1.0f, 80.0f).bands (1.0f, 0.3f, 0.0f, 0.0f),
            P ("Kick vs Synths", "Drums").source (C::kick).core (6.0f, 0.5f, 2.0f, 100.0f).bands (1.0f, 0.5f, 0.4f, 0.0f),
            P ("Snare Pocket", "Drums").source (C::snare).core (6.0f, 0.6f, 1.0f, 120.0f).bands (0.0f, 1.0f, 0.6f, 0.8f),

            P ("Bass Room", "Instruments").source (C::bass, true).core (4.0f, 0.4f, 30.0f, 300.0f).bands (1.0f, 0.8f, 0.0f, 0.0f),
            P ("Lead Guitar Space", "Instruments").source (C::guitar).core (5.0f, 0.5f, 15.0f, 200.0f).bands (0.0f, 0.6f, 1.0f, 0.5f),
            P ("Brass Space", "Instruments").source (C::brass).core (5.0f, 0.4f, 15.0f, 200.0f).bands (0.0f, 0.8f, 1.0f, 0.4f),
            P ("Piano Space", "Instruments").source (C::piano).core (5.0f, 0.4f, 20.0f, 250.0f).bands (0.3f, 1.0f, 0.8f, 0.3f),

            P ("Room Mic Vocal Bleed", "Recording").source (C::vocals).core (8.0f, 0.5f, 10.0f, 250.0f).bands (0.0f, 0.8f, 1.0f, 0.6f)
                .set (ParamIDs::stereoMode, 1.0f).set (ParamIDs::balance, -1.0f),
            P ("Live Vocal Intelligibility", "Recording").source (C::vocals).core (6.0f, 0.35f, 8.0f, 150.0f).bands (0.0f, 0.6f, 1.0f, 0.5f),
        };
        return presets;
    }

    /** Sets every parameter: the preset's value, or the default if it has none. */
    inline void apply (const Preset& preset, juce::AudioProcessorValueTreeState& apvts)
    {
        for (auto* p : apvts.processor.getParameters())
        {
            auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
            if (ranged == nullptr || ranged->paramID == ParamIDs::bypass)
                continue;

            float normalised = ranged->getDefaultValue();
            for (const auto& [id, value] : preset.values)
                if (id == ranged->paramID)
                    normalised = ranged->convertTo0to1 (value);
            ranged->setValueNotifyingHost (normalised);
        }
    }
}

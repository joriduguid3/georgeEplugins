#pragma once

#include "../Engine/ShaperEngine.h"
#include "../Shapers/TimeShaper.h"

/**
    Built-in presets, defined in code so they ship inside the plugin.

    Each preset starts from "Init" (every parameter at its default, default
    shapes) and then changes only what it needs. To add one, append to the
    list in all() — that's it.
*/
namespace FactoryPresets
{
    /** Small helper so presets read like a list of settings. */
    struct Builder
    {
        juce::AudioProcessorValueTreeState& apvts;
        ShaperEngine& engine;

        /** Sets a parameter using its real value (Hz, dB, index...), not 0..1. */
        Builder& set (const juce::String& id, float value)
        {
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
            else
                jassertfalse;   // typo in a parameter ID?
            return *this;
        }

        Builder& set (ShaperType t, const char* suffix, float value)
        {
            return set (ParamIDs::forShaper (getInfo (t).key, suffix), value);
        }

        Builder& on (ShaperType t, bool enabled = true) { return set (t, ParamIDs::ShaperSuffix::enabled, enabled ? 1.0f : 0.0f); }

        Builder& division (ShaperType t, const char* name)
        {
            const int index = TempoDivisions::names().indexOf (name);
            jassert (index >= 0);
            return set (t, ParamIDs::ShaperSuffix::division, (float) index);
        }

        Builder& shape (ShaperType t, const ModShape& s)
        {
            if (auto* shaper = engine.getShaper (t))
                shaper->setShape (s);
            return *this;
        }
    };

    struct Preset
    {
        const char* name;
        std::function<void (Builder&)> apply;
    };

    using T = ShaperType;
    using C = ModShape::CurveType;

    inline const std::vector<Preset>& all()
    {
        static const std::vector<Preset> presets {
            { "Init", [] (Builder&) {} },

            { "Sidechain Pump 1/4", [] (Builder& b) {
                b.on (T::volume).division (T::volume, "1/4").shape (T::volume, ModShape::pump());
            } },

            { "Tremolo 1/8", [] (Builder& b) {
                b.on (T::volume).division (T::volume, "1/8").shape (T::volume, ModShape::sine())
                 .set (T::volume, "floor", -18.0f);
            } },

            { "Trance Gate 1/16", [] (Builder& b) {
                b.on (T::volume).division (T::volume, "1/16").shape (T::volume, ModShape::square())
                 .set (T::volume, "smooth", 2.0f);
            } },

            { "Filter Wobble 1/8T", [] (Builder& b) {
                b.on (T::volume, false).on (T::filter).division (T::filter, "1/8T")
                 .shape (T::filter, ModShape::sine()).set (T::filter, "res", 0.65f).set (T::filter, "min", 150.0f);
            } },

            { "Tape Stop 1 Bar", [] (Builder& b) {
                // Playback position flattens out = the "tape" slows to a stop.
                b.on (T::volume, false).on (T::time).division (T::time, "1 Bar")
                 .shape (T::time, ModShape ({ { 0.0f, 0.0f }, { 0.5f, 0.5f, C::curve, 0.6f }, { 1.0f, 0.75f } }));
            } },

            { "Stutter 1/2", [] (Builder& b) {
                b.on (T::volume, false).on (T::time).division (T::time, "1/2").shape (T::time, TimeShaper::stutter (4));
            } },

            { "Lo-Fi Breathing", [] (Builder& b) {
                b.on (T::volume, false)
                 .on (T::crush).division (T::crush, "2 Bars").shape (T::crush, ModShape::sine()).set (T::crush, "bits", 5.0f)
                 .on (T::filter).division (T::filter, "4 Bars").shape (T::filter, ModShape::sine()).set (T::filter, "min", 400.0f);
            } },

            { "Gated Reverb", [] (Builder& b) {
                b.on (T::volume, false).on (T::reverb).division (T::reverb, "1/4")
                 .set (T::reverb, "target", 1.0f).set (T::reverb, "size", 0.85f)
                 .shape (T::reverb, ModShape ({ { 0.0f, 1.0f, C::step }, { 0.35f, 0.0f, C::step }, { 1.0f, 0.0f } }));
            } },

            { "Wide Auto-Pan", [] (Builder& b) {
                b.on (T::volume, false)
                 .on (T::pan).division (T::pan, "1/2").shape (T::pan, ModShape::sine()).set (T::pan, "range", 0.8f)
                 .on (T::width).division (T::width, "1/4").shape (T::width, ModShape::triangle());
            } },

            { "4 Bar Riser", [] (Builder& b) {
                const auto riseUp = ModShape ({ { 0.0f, 0.0f, C::curve, 0.4f }, { 1.0f, 1.0f } });
                b.on (T::volume, false)
                 .on (T::filter).division (T::filter, "4 Bars").set (T::filter, "type", 1.0f).shape (T::filter, riseUp)
                 .set (T::filter, "max", 4000.0f)
                 .on (T::noise).division (T::noise, "4 Bars").shape (T::noise, riseUp).set (T::noise, "type", 1.0f)
                 .on (T::pitch).division (T::pitch, "4 Bars").set (T::pitch, "range", 12.0f)
                 .shape (T::pitch, ModShape ({ { 0.0f, 0.5f, C::curve, 0.5f }, { 1.0f, 1.0f } }));
            } },

            { "MIDI Duck (one-shot)", [] (Builder& b) {
                // Play a MIDI note into the plugin to duck the audio once.
                b.on (T::volume).set (T::volume, ParamIDs::ShaperSuffix::trigger, 2.0f)
                 .set (T::volume, ParamIDs::ShaperSuffix::loop, 0.0f)
                 .division (T::volume, "1/4").shape (T::volume, ModShape::pump());
            } },

            { "Multiband: Pump the Lows", [] (Builder& b) {
                b.on (T::volume).set (T::volume, ParamIDs::ShaperSuffix::band, 1.0f)
                 .division (T::volume, "1/4").shape (T::volume, ModShape::pump());
            } },
        };
        return presets;
    }
}

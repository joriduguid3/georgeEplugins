#pragma once

#include "Shaper.h"
#include "VolumeShaper.h"
#include "FilterShaper.h"
#include "DriveShaper.h"
#include "CrushShaper.h"
#include "PanShaper.h"
#include "WidthShaper.h"
#include "NoiseShaper.h"
#include "ReverbShaper.h"
#include "LiquidShaper.h"
#include "PitchShaper.h"
#include "TimeShaper.h"

/**
    The one place that knows about every concrete Shaper class.

    When you add an effect, include its header and add ONE line to the list
    in entries(). Shapers that aren't in the list are simply skipped.
*/
namespace ShaperRegistry
{
    using ApvtsRef = juce::AudioProcessorValueTreeState&;

    struct Entry
    {
        ShaperType type;
        std::unique_ptr<Shaper> (*create) (ApvtsRef);
        void (*addParameters) (juce::AudioProcessorParameterGroup&);
    };

    /** Builds an Entry for Shaper class T. T must have a constructor taking
        the APVTS and a static addParameters (AudioProcessorParameterGroup&). */
    template <typename T>
    Entry makeEntry (ShaperType type)
    {
        return { type,
                 [] (ApvtsRef apvts) -> std::unique_ptr<Shaper> { return std::make_unique<T> (apvts); },
                 [] (juce::AudioProcessorParameterGroup& group) { T::addParameters (group); } };
    }

    /** Every implemented Shaper. */
    inline const std::vector<Entry>& entries()
    {
        static const std::vector<Entry> list {
            makeEntry<VolumeShaper> (ShaperType::volume),
            makeEntry<FilterShaper> (ShaperType::filter),
            makeEntry<DriveShaper> (ShaperType::drive),
            makeEntry<CrushShaper> (ShaperType::crush),
            makeEntry<PanShaper> (ShaperType::pan),
            makeEntry<WidthShaper> (ShaperType::width),
            makeEntry<NoiseShaper> (ShaperType::noise),
            makeEntry<ReverbShaper> (ShaperType::reverb),
            makeEntry<LiquidShaper> (ShaperType::liquid),
            makeEntry<PitchShaper> (ShaperType::pitch),
            makeEntry<TimeShaper> (ShaperType::time),
        };
        return list;
    }

    inline const Entry* find (ShaperType type)
    {
        for (const auto& e : entries())
            if (e.type == type)
                return &e;
        return nullptr;
    }

    /** Creates the Shaper for a type, or nullptr if not implemented yet. */
    inline std::unique_ptr<Shaper> create (ShaperType type, ApvtsRef apvts)
    {
        if (const auto* e = find (type))
            return e->create (apvts);
        return nullptr;
    }

    inline bool isImplemented (ShaperType type) { return find (type) != nullptr; }

    /** Adds one parameter group per implemented Shaper to the plugin. */
    inline void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
    {
        for (const auto& info : shaperInfos)
        {
            const auto* entry = find (info.type);
            if (entry == nullptr)
                continue;

            auto group = std::make_unique<juce::AudioProcessorParameterGroup> (info.key, info.name, " | ");
            Shaper::addCommonParameters (*group, info.type, info.type == ShaperType::volume);
            entry->addParameters (*group);
            layout.add (std::move (group));
        }
    }
}

#pragma once

#include <juce_core/juce_core.h>

/**
    Everything about musical time that the modulation code needs.

    The host tells us its tempo and play position every block ("PPQ" =
    position in quarter notes since the start of the song). We copy what we
    need into this small struct so the DSP code doesn't depend on the host API.
*/
struct TransportInfo
{
    double bpm = 120.0;
    double ppqPosition = 0.0;     // song position, in quarter notes
    double quarterNotesPerBar = 4.0;
    bool isPlaying = false;
};

/**
    The list of note lengths an LFO can be synced to.

    Lengths are stored in quarter notes ("beats"): 1/4 = 1 beat, 1/8 = 0.5,
    a triplet is 2/3 of the straight value and dotted is 1.5x.
*/
namespace TempoDivisions
{
    struct Division
    {
        const char* name;
        double quarterNotes;   // length in quarter notes; negative = whole bars
    };

    // Negative values mean "this many bars", resolved using the time signature.
    inline constexpr Division all[] = {
        { "8 Bars", -8.0 }, { "4 Bars", -4.0 }, { "2 Bars", -2.0 }, { "1 Bar", -1.0 },
        { "1/2D", 3.0 },   { "1/2", 2.0 },   { "1/2T", 4.0 / 3.0 },
        { "1/4D", 1.5 },   { "1/4", 1.0 },   { "1/4T", 2.0 / 3.0 },
        { "1/8D", 0.75 },  { "1/8", 0.5 },   { "1/8T", 1.0 / 3.0 },
        { "1/16D", 0.375 },{ "1/16", 0.25 }, { "1/16T", 1.0 / 6.0 },
        { "1/32", 0.125 }, { "1/32T", 1.0 / 12.0 },
        { "1/64", 0.0625 },
    };

    inline constexpr int count = (int) std::size (all);
    inline constexpr int defaultIndex = 8;   // 1/4

    inline juce::StringArray names()
    {
        juce::StringArray result;
        for (const auto& d : all)
            result.add (d.name);
        return result;
    }

    /** Length of one LFO cycle, in quarter notes. */
    inline double lengthInQuarterNotes (int index, double quarterNotesPerBar)
    {
        const auto& d = all[juce::jlimit (0, count - 1, index)];
        return d.quarterNotes < 0.0 ? -d.quarterNotes * quarterNotesPerBar : d.quarterNotes;
    }
}

#pragma once

#include <juce_core/juce_core.h>
#include <array>

/**
    The 11 ShaperFaux effects.

    The order here is the default processing order, and the `key` is the
    prefix of every parameter ID belonging to that Shaper (e.g. "vol_depth").
    Never change a key once the plugin is in use (it would break saved
    projects and automation).
*/
enum class ShaperType
{
    volume = 0,
    time,
    pitch,
    filter,
    drive,
    crush,
    liquid,
    reverb,
    noise,
    pan,
    width,
};

inline constexpr int numShaperTypes = 11;

struct ShaperInfo
{
    ShaperType type;
    const char* key;
    const char* name;
    const char* description;
};

inline constexpr std::array<ShaperInfo, numShaperTypes> shaperInfos { {
    { ShaperType::volume, "vol",    "VolumeShaper", "Sidechain ducking, pumping, tremolo and gating" },
    { ShaperType::time,   "time",   "TimeShaper",   "Stutters, tape stops, scratches and glitches" },
    { ShaperType::pitch,  "pitch",  "PitchShaper",  "Pitch bends, risers, drops and vibrato" },
    { ShaperType::filter, "filter", "FilterShaper", "Rhythmic filter sweeps and tonal movement" },
    { ShaperType::drive,  "drive",  "DriveShaper",  "Saturation, clipping and wavefolding" },
    { ShaperType::crush,  "crush",  "CrushShaper",  "Bit depth and sample-rate reduction" },
    { ShaperType::liquid, "liquid", "LiquidShaper", "Phasing and flanging" },
    { ShaperType::reverb, "reverb", "ReverbShaper", "Rhythmic reverb sends, gating and ducking" },
    { ShaperType::noise,  "noise",  "NoiseShaper",  "Modulated noise for grit, air and risers" },
    { ShaperType::pan,    "pan",    "PanShaper",    "Auto-panning across the stereo field" },
    { ShaperType::width,  "width",  "WidthShaper",  "Stereo width and mid/side movement" },
} };

inline const ShaperInfo& getInfo (ShaperType t) { return shaperInfos[(size_t) t]; }

inline int toIndex (ShaperType t) { return (int) t; }

inline ShaperType shaperTypeFromIndex (int i)
{
    return (ShaperType) juce::jlimit (0, numShaperTypes - 1, i);
}

/** Finds a type by its key ("vol", "filter", ...). Returns false if unknown. */
inline bool shaperTypeFromKey (const juce::String& key, ShaperType& result)
{
    for (const auto& info : shaperInfos)
        if (key == info.key)
        {
            result = info.type;
            return true;
        }
    return false;
}

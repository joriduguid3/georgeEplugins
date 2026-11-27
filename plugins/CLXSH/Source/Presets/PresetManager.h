#pragma once

#include "FactoryPresets.h"

class ClxshProcessor;

/**
    Factory and user presets.

    User presets are XML files of the full plugin state, INCLUDING the
    learned profile, so a preset can carry a Learn result to another song:

        ~/Music/CLXSH/Presets/<name>.clxshpreset

    Saving with an existing name overwrites it. Factory presets can't be
    changed, but you can load one and save it under a new name.
    Loading a factory preset clears the learned profile (press Learn again).

    All methods must be called on the message (UI) thread.
*/
class PresetManager
{
public:
    static inline const juce::String presetExtension { ".clxshpreset" };
    static inline const juce::Identifier presetNameId { "presetName" };

    struct PresetInfo
    {
        juce::String name, category;
        bool isFactory = true;
        int factoryIndex = -1;
        juce::File file;
    };

    PresetManager (ClxshProcessor& p, juce::AudioProcessorValueTreeState& s) : processor (p), apvts (s) {}

    static juce::File getPresetFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("CLXSH").getChildFile ("Presets");
    }

    /** Factory presets first, then user presets (alphabetical). */
    juce::Array<PresetInfo> getAllPresets() const;

    juce::String getCurrentPresetName() const { return apvts.state.getProperty (presetNameId, "Init").toString(); }

    bool loadPreset (const PresetInfo& info);
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (const PresetInfo& info);

    /** Steps through all presets in order (for the < > buttons). */
    void loadNext (int direction);

private:
    ClxshProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
};

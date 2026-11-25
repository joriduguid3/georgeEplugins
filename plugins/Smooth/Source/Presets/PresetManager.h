#pragma once

#include "FactoryPresets.h"
#include "GlobalSettings.h"

class SmoothProcessor;

/**
    Everything to do with presets:

      - factory presets (FactoryPresets.h) and user presets, each with a category
      - favourites and the user default preset (GlobalSettings)
      - Quality Lock / Low Latency Lock: those settings survive preset changes
      - previews: read a preset's values without loading it (for the browser)

    User presets are XML files of the full plugin state:

        ~/Music/Smooth/Presets/<name>.smoothpreset

    Saving with an existing name overwrites it (that's how you edit or
    re-categorise a user preset). Factory presets can't be changed, but you can
    load one and save it under a new name.

    All methods must be called on the message (UI) thread.
*/
class PresetManager
{
public:
    static inline const juce::String presetExtension { ".smoothpreset" };
    static inline const juce::Identifier presetNameId { "presetName" };
    static inline const juce::Identifier presetCategoryId { "presetCategory" };

    struct PresetInfo
    {
        juce::String name, category;
        bool isFactory = true;
        int factoryIndex = -1;
        juce::File file;

        /** Unique key, used for favourites and the default preset. */
        juce::String key() const { return (isFactory ? "factory:" : "user:") + name; }
    };

    /** A preset's parameter values (plain, un-normalised), for previews. */
    using Snapshot = std::map<juce::String, float>;

    PresetManager (SmoothProcessor& p, juce::AudioProcessorValueTreeState& s);

    static juce::File getPresetFolder() { return GlobalSettings::getRootFolder().getChildFile ("Presets"); }

    //==========================================================================
    /** Factory presets first, then user presets (alphabetical). */
    juce::Array<PresetInfo> getAllPresets() const;

    juce::String getCurrentPresetName() const { return apvts.state.getProperty (presetNameId, "Init").toString(); }
    juce::String getCurrentCategory() const   { return apvts.state.getProperty (presetCategoryId, "General").toString(); }

    bool loadPreset (const PresetInfo& info);
    bool saveUserPreset (const juce::String& name, const juce::String& category);
    bool deleteUserPreset (const PresetInfo& info);

    /** Steps through all presets in order (for the < > buttons). */
    void loadNext (int direction);

    /** Reads a preset's values without loading it. */
    Snapshot getSnapshot (const PresetInfo& info) const;

    //==========================================================================
    bool isFavourite (const PresetInfo& info) const { return settings->getFavourites().contains (info.key()); }
    void setFavourite (const PresetInfo& info, bool shouldBe);

    juce::String getDefaultPresetKey() const { return settings->getDefaultPresetKey(); }
    void setDefaultPreset (const PresetInfo* info) { settings->setDefaultPresetKey (info != nullptr ? info->key() : juce::String()); }

    /** Loads the user default preset, if one is set (new instances call this). */
    void loadDefaultPreset();

    juce::SharedResourcePointer<GlobalSettings> settings;

private:
    /** Parameter IDs that the locks currently protect from preset changes. */
    juce::StringArray lockedParameters() const;

    void setCurrent (const juce::String& name, const juce::String& category)
    {
        apvts.state.setProperty (presetNameId, name, nullptr);
        apvts.state.setProperty (presetCategoryId, category, nullptr);
    }

    SmoothProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
};

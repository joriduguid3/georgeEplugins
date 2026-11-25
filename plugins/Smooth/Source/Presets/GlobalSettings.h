#pragma once

#include <juce_data_structures/juce_data_structures.h>

/**
    Preferences shared by every Smooth instance on this computer (not saved
    with projects): favourites, the user default preset, the preset locks and
    UI options.

    Stored in ~/Music/Smooth/Settings.xml next to the presets folder.
    Use through juce::SharedResourcePointer<GlobalSettings>, so all open
    instances share one copy. Message thread only.
*/
class GlobalSettings
{
public:
    GlobalSettings()
    {
        juce::PropertiesFile::Options options;
        options.storageFormat = juce::PropertiesFile::storeAsXML;
        options.millisecondsBeforeSaving = 500;
        getRootFolder().createDirectory();
        file = std::make_unique<juce::PropertiesFile> (getRootFolder().getChildFile ("Settings.xml"), options);
    }

    static juce::File getRootFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Smooth");
    }

    // Favourite presets, stored by preset key ("factory:Name" / "user:Name")
    juce::StringArray getFavourites() const
    {
        juce::StringArray a;
        a.addTokens (file->getValue ("favourites"), "\n", {});
        a.removeEmptyStrings();
        return a;
    }
    void setFavourites (const juce::StringArray& keys) { file->setValue ("favourites", keys.joinIntoString ("\n")); }

    juce::String getDefaultPresetKey() const          { return file->getValue ("defaultPreset"); }
    void setDefaultPresetKey (const juce::String& k)  { file->setValue ("defaultPreset", k); }

    bool getBool (const juce::String& key, bool fallback) const { return file->getBoolValue (key, fallback); }
    void setBool (const juce::String& key, bool v)              { file->setValue (key, v); }
    int getInt (const juce::String& key, int fallback) const    { return file->getIntValue (key, fallback); }
    void setInt (const juce::String& key, int v)                { file->setValue (key, v); }

    // Keys for the simple on/off options
    static inline const juce::String qualityLock    { "qualityLock" };
    static inline const juce::String lowLatencyLock { "lowLatencyLock" };
    static inline const juce::String showTooltips   { "showTooltips" };
    static inline const juce::String showReadout    { "showFrequencyReadout" };
    static inline const juce::String autoListen     { "autoBandListen" };
    static inline const juce::String windowSize     { "windowSize" };   // 0..3 = S, M, L, XL
    static inline const juce::String windowWidth    { "windowWidth" };  // last manual size

private:
    std::unique_ptr<juce::PropertiesFile> file;
};

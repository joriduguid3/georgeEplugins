#pragma once

#include "FactoryPresets.h"

class ShaperFauxProcessor;

/**
    Saves and loads presets (whole plugin setups) and shapes (one drawn curve).

    Files live in your Music folder so they're easy to find, back up and share:

        ~/Music/ShaperFaux/Presets/<name>.sfpreset   (XML: everything)
        ~/Music/ShaperFaux/Shapes/<name>.sfshape     (XML: one ModShape)

    Shapes can also be copied/pasted via the system clipboard as XML text, so
    you can move a shape from one Shaper (or plugin instance) to another.

    All methods must be called on the message (UI) thread.
*/
class PresetManager
{
public:
    static inline const juce::String presetExtension { ".sfpreset" };
    static inline const juce::String shapeExtension  { ".sfshape" };
    static inline const juce::Identifier presetNameId { "presetName" };

    PresetManager (ShaperFauxProcessor& p, juce::AudioProcessorValueTreeState& s, ShaperEngine& e)
        : processor (p), apvts (s), engine (e)
    {
        getPresetFolder().createDirectory();
        getShapeFolder().createDirectory();
    }

    static juce::File getRootFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("ShaperFaux");
    }
    static juce::File getPresetFolder() { return getRootFolder().getChildFile ("Presets"); }
    static juce::File getShapeFolder()  { return getRootFolder().getChildFile ("Shapes"); }

    //==========================================================================
    // Presets

    /** Name of the last preset loaded or saved ("Init" at startup). */
    juce::String getCurrentPresetName() const
    {
        return apvts.state.getProperty (presetNameId, "Init").toString();
    }

    juce::StringArray getFactoryPresetNames() const
    {
        juce::StringArray names;
        for (const auto& p : FactoryPresets::all())
            names.add (p.name);
        return names;
    }

    juce::Array<juce::File> getUserPresetFiles() const
    {
        auto files = getPresetFolder().findChildFiles (juce::File::findFiles, false, "*" + presetExtension);
        files.sort();
        return files;
    }

    /** Resets to Init and applies the factory preset with this index. */
    void loadFactoryPreset (int index);

    /** Saves the current state as a user preset. Returns false on failure. */
    bool saveUserPreset (const juce::String& name);

    bool loadUserPreset (const juce::File& file);

    /** Steps through factory + user presets in order (for < > buttons). */
    void loadNext (int direction);

    //==========================================================================
    // Shapes

    juce::Array<juce::File> getShapeFiles() const
    {
        auto files = getShapeFolder().findChildFiles (juce::File::findFiles, false, "*" + shapeExtension);
        files.sort();
        return files;
    }

    static bool saveShape (const ModShape& shape, const juce::String& name)
    {
        auto file = getShapeFolder().getChildFile (juce::File::createLegalFileName (name) + shapeExtension);
        if (auto xml = shape.toValueTree().createXml())
            return xml->writeTo (file);
        return false;
    }

    static std::optional<ModShape> loadShape (const juce::File& file)
    {
        if (auto xml = juce::parseXML (file))
            return shapeFromXml (*xml);
        return std::nullopt;
    }

    static void copyShapeToClipboard (const ModShape& shape)
    {
        if (auto xml = shape.toValueTree().createXml())
            juce::SystemClipboard::copyTextToClipboard (xml->toString());
    }

    static std::optional<ModShape> pasteShapeFromClipboard()
    {
        if (auto xml = juce::parseXML (juce::SystemClipboard::getTextFromClipboard()))
            return shapeFromXml (*xml);
        return std::nullopt;
    }

private:
    static std::optional<ModShape> shapeFromXml (const juce::XmlElement& xml)
    {
        auto tree = juce::ValueTree::fromXml (xml);
        if (! tree.hasType (ModShape::shapeTag))
            return std::nullopt;
        return ModShape::fromValueTree (tree);
    }

    void resetToInit();

    void setCurrentName (const juce::String& name)
    {
        apvts.state.setProperty (presetNameId, name, nullptr);
    }

    ShaperFauxProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    ShaperEngine& engine;
};

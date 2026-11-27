#include "PresetManager.h"
#include "../PluginProcessor.h"

juce::Array<PresetManager::PresetInfo> PresetManager::getAllPresets() const
{
    juce::Array<PresetInfo> list;

    const auto& factory = FactoryPresets::all();
    for (int i = 0; i < (int) factory.size(); ++i)
        list.add ({ factory[(size_t) i].name, factory[(size_t) i].category, true, i, {} });

    auto files = getPresetFolder().findChildFiles (juce::File::findFiles, false, "*" + presetExtension);
    files.sort();
    for (const auto& f : files)
        list.add ({ f.getFileNameWithoutExtension(), "User", false, -1, f });
    return list;
}

bool PresetManager::loadPreset (const PresetInfo& info)
{
    if (info.isFactory)
    {
        const auto& factory = FactoryPresets::all();
        if (! juce::isPositiveAndBelow (info.factoryIndex, (int) factory.size()))
            return false;
        processor.undoManager.beginNewTransaction ("Load preset");
        FactoryPresets::apply (factory[(size_t) info.factoryIndex], apvts);
        processor.clearLearnedProfile();
    }
    else
    {
        auto xml = juce::parseXML (info.file);
        if (xml == nullptr)
            return false;
        processor.setFullState (juce::ValueTree::fromXml (*xml));
    }

    apvts.state.setProperty (presetNameId, info.name, nullptr);
    return true;
}

bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty())
        return false;

    getPresetFolder().createDirectory();
    apvts.state.setProperty (presetNameId, cleanName, nullptr);
    auto file = getPresetFolder().getChildFile (cleanName + presetExtension);

    if (auto xml = processor.getFullState().createXml())
        return xml->writeTo (file);
    return false;
}

bool PresetManager::deleteUserPreset (const PresetInfo& info)
{
    return ! info.isFactory && info.file.deleteFile();
}

void PresetManager::loadNext (int direction)
{
    const auto all = getAllPresets();
    if (all.isEmpty())
        return;

    int current = -1;
    for (int i = 0; i < all.size(); ++i)
        if (all[i].name == getCurrentPresetName())
            current = i;

    const int next = ((current < 0 ? 0 : current + direction) + all.size()) % all.size();
    loadPreset (all[next]);
}

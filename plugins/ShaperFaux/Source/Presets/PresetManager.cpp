#include "PresetManager.h"
#include "../PluginProcessor.h"

void PresetManager::resetToInit()
{
    for (auto* p : processor.getParameters())
        p->setValueNotifyingHost (p->getDefaultValue());
    engine.resetToDefaults();
}

void PresetManager::loadFactoryPreset (int index)
{
    const auto& presets = FactoryPresets::all();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    resetToInit();
    FactoryPresets::Builder builder { apvts, engine };
    presets[(size_t) index].apply (builder);
    setCurrentName (presets[(size_t) index].name);
}

bool PresetManager::saveUserPreset (const juce::String& name)
{
    const auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty())
        return false;

    setCurrentName (cleanName);
    auto file = getPresetFolder().getChildFile (cleanName + presetExtension);

    if (auto xml = processor.getFullState().createXml())
        return xml->writeTo (file);
    return false;
}

bool PresetManager::loadUserPreset (const juce::File& file)
{
    auto xml = juce::parseXML (file);
    if (xml == nullptr)
        return false;

    auto state = juce::ValueTree::fromXml (*xml);
    state.setProperty (presetNameId, file.getFileNameWithoutExtension(), nullptr);
    processor.setFullState (state);
    return true;
}

void PresetManager::loadNext (int direction)
{
    // One combined list: factory presets first, then user presets.
    const auto factoryNames = getFactoryPresetNames();
    const auto userFiles = getUserPresetFiles();
    const int total = factoryNames.size() + userFiles.size();
    if (total == 0)
        return;

    int current = factoryNames.indexOf (getCurrentPresetName());
    if (current < 0)
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i].getFileNameWithoutExtension() == getCurrentPresetName())
                current = factoryNames.size() + i;

    const int next = ((current < 0 ? 0 : current + direction) + total) % total;
    if (next < factoryNames.size())
        loadFactoryPreset (next);
    else
        loadUserPreset (userFiles[next - factoryNames.size()]);
}

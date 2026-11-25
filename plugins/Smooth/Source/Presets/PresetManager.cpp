#include "PresetManager.h"
#include "../PluginProcessor.h"

PresetManager::PresetManager (SmoothProcessor& p, juce::AudioProcessorValueTreeState& s)
    : processor (p), apvts (s)
{
    getPresetFolder().createDirectory();
}

juce::Array<PresetManager::PresetInfo> PresetManager::getAllPresets() const
{
    juce::Array<PresetInfo> list;

    const auto& factory = FactoryPresets::all();
    for (int i = 0; i < (int) factory.size(); ++i)
        list.add ({ factory[(size_t) i].name, factory[(size_t) i].category, true, i, {} });

    auto files = getPresetFolder().findChildFiles (juce::File::findFiles, false, "*" + presetExtension);
    files.sort();
    for (const auto& f : files)
    {
        PresetInfo info { f.getFileNameWithoutExtension(), "User", false, -1, f };
        if (auto xml = juce::parseXML (f))
            info.category = xml->getStringAttribute (presetCategoryId.toString(), "User");
        list.add (info);
    }
    return list;
}

juce::StringArray PresetManager::lockedParameters() const
{
    juce::StringArray ids;
    if (settings->getBool (GlobalSettings::qualityLock, false))
        ids.addArray ({ ParamIDs::quality, ParamIDs::phase });
    if (settings->getBool (GlobalSettings::lowLatencyLock, false))
        ids.add (ParamIDs::lowLatency);
    return ids;
}

bool PresetManager::loadPreset (const PresetInfo& info)
{
    const auto locked = lockedParameters();

    if (info.isFactory)
    {
        const auto& factory = FactoryPresets::all();
        if (! juce::isPositiveAndBelow (info.factoryIndex, (int) factory.size()))
            return false;
        processor.undoManager.beginNewTransaction ("Load preset");
        FactoryPresets::apply (factory[(size_t) info.factoryIndex], apvts, locked);
    }
    else
    {
        auto xml = juce::parseXML (info.file);
        if (xml == nullptr)
            return false;

        // Remember the locked values, load everything, then put them back.
        std::vector<std::pair<juce::String, float>> keep;
        for (const auto& id : locked)
            if (auto* p = apvts.getParameter (id))
                keep.emplace_back (id, p->getValue());

        processor.setFullState (juce::ValueTree::fromXml (*xml));

        for (const auto& [id, value] : keep)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (value);
    }

    setCurrent (info.name, info.category);
    return true;
}

bool PresetManager::saveUserPreset (const juce::String& name, const juce::String& category)
{
    const auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty())
        return false;

    setCurrent (cleanName, category.isEmpty() ? juce::String ("User") : category);
    auto file = getPresetFolder().getChildFile (cleanName + presetExtension);

    if (auto xml = processor.getFullState().createXml())
        return xml->writeTo (file);
    return false;
}

bool PresetManager::deleteUserPreset (const PresetInfo& info)
{
    if (info.isFactory)
        return false;
    setFavourite (info, false);
    if (getDefaultPresetKey() == info.key())
        setDefaultPreset (nullptr);
    return info.file.deleteFile();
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

PresetManager::Snapshot PresetManager::getSnapshot (const PresetInfo& info) const
{
    Snapshot snap;

    // Start from defaults, so missing values look like they would after loading.
    for (auto* p : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            snap[ranged->paramID] = ranged->convertFrom0to1 (ranged->getDefaultValue());

    if (info.isFactory)
    {
        const auto& factory = FactoryPresets::all();
        if (juce::isPositiveAndBelow (info.factoryIndex, (int) factory.size()))
            for (const auto& [id, value] : factory[(size_t) info.factoryIndex].values)
                snap[id] = value;
    }
    else if (auto xml = juce::parseXML (info.file))
    {
        for (auto* param : xml->getChildWithTagNameIterator ("PARAM"))
            snap[param->getStringAttribute ("id")] = (float) param->getDoubleAttribute ("value");
    }
    return snap;
}

void PresetManager::setFavourite (const PresetInfo& info, bool shouldBe)
{
    auto favourites = settings->getFavourites();
    if (shouldBe)
        favourites.addIfNotAlreadyThere (info.key());
    else
        favourites.removeString (info.key());
    settings->setFavourites (favourites);
}

void PresetManager::loadDefaultPreset()
{
    const auto key = getDefaultPresetKey();
    if (key.isEmpty())
        return;

    for (const auto& info : getAllPresets())
        if (info.key() == key)
        {
            loadPreset (info);
            processor.undoManager.clearUndoHistory();
            return;
        }
}

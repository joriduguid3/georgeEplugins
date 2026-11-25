#pragma once

#include "../Presets/PresetManager.h"
#include <juce_gui_basics/juce_gui_basics.h>

/**
    The strip at the top of the window: [<] [preset menu] [>] [Save]

    The menu lists factory presets, then your own presets from
    ~/Music/ShaperFaux/Presets, plus an item to open that folder in Finder.
*/
class PresetBar : public juce::Component,
                  private juce::Timer
{
public:
    explicit PresetBar (PresetManager& pm) : presets (pm)
    {
        for (auto* b : { &prevButton, &nextButton, &saveButton })
            addAndMakeVisible (b);
        addAndMakeVisible (nameButton);

        prevButton.onClick = [this] { presets.loadNext (-1); refresh(); };
        nextButton.onClick = [this] { presets.loadNext (+1); refresh(); };
        nameButton.onClick = [this] { showMenu(); };
        saveButton.onClick = [this] { askForNameAndSave(); };

        refresh();
        startTimerHz (4);   // catches preset changes made by the host
    }

    void resized() override
    {
        auto r = getLocalBounds();
        prevButton.setBounds (r.removeFromLeft (28));
        saveButton.setBounds (r.removeFromRight (60));
        r.removeFromRight (4);
        nextButton.setBounds (r.removeFromRight (28));
        nameButton.setBounds (r.reduced (4, 0));
    }

private:
    void timerCallback() override { refresh(); }

    void refresh()
    {
        nameButton.setButtonText (presets.getCurrentPresetName());
    }

    void showMenu()
    {
        juce::PopupMenu menu, factory, user;

        const auto factoryNames = presets.getFactoryPresetNames();
        for (int i = 0; i < factoryNames.size(); ++i)
            factory.addItem (factoryNames[i], [this, i] { presets.loadFactoryPreset (i); refresh(); });

        const auto userFiles = presets.getUserPresetFiles();
        for (const auto& f : userFiles)
            user.addItem (f.getFileNameWithoutExtension(), [this, f] { presets.loadUserPreset (f); refresh(); });
        if (userFiles.isEmpty())
            user.addItem ("(no saved presets yet)", false, false, nullptr);

        menu.addSubMenu ("Factory", factory);
        menu.addSubMenu ("User", user);
        menu.addSeparator();
        menu.addItem ("Show preset folder", [] { PresetManager::getPresetFolder().revealToUser(); });

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&nameButton));
    }

    void askForNameAndSave()
    {
        auto* window = new juce::AlertWindow ("Save Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor ("name", presets.getCurrentPresetName());
        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        juce::Component::SafePointer<PresetBar> safeThis (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
        {
            if (result == 1 && safeThis != nullptr)
            {
                safeThis->presets.saveUserPreset (window->getTextEditorContents ("name"));
                safeThis->refresh();
            }
        }), true);   // true = delete the window when it closes
    }

    PresetManager& presets;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, nameButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};

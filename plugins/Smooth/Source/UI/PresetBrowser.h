#pragma once

#include "Controls.h"
#include "BandSelection.h"
#include "../Presets/PresetManager.h"

/**
    Full-size preset browser that opens over the graph.

      left    show: all / factory / user / favourites, and a category filter
      middle  search box + list (star = favourite, "default" = user default)
      right   preview of the selected preset (its depth curve and main
              settings) before loading it, plus load / favourite / default /
              delete / save-as buttons

    Single click previews, double click (or Load) loads.
*/
class PresetBrowser : public juce::Component,
                      private juce::ListBoxModel
{
public:
    explicit PresetBrowser (PresetManager& pm) : presets (pm)
    {
        const char* filterNames[] = { "all", "factory", "user", "favourites" };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = filterButtons[(size_t) i];
            b.setButtonText (filterNames[i]);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (1);
            b.onClick = [this, i] { filter = i; refresh(); };
            addAndMakeVisible (b);
        }
        filterButtons[0].setToggleState (true, juce::dontSendNotification);

        category.addItem ("all categories", 1);
        category.addItemList (FactoryPresets::categories, 2);
        category.addItem ("User", FactoryPresets::categories.size() + 2);
        category.setSelectedId (1, juce::dontSendNotification);
        category.onChange = [this] { refresh(); };
        addAndMakeVisible (category);

        search.setTextToShowWhenEmpty ("search...", Theme::textDim);
        search.onTextChange = [this] { refresh(); };
        addAndMakeVisible (search);

        list.setModel (this);
        list.setRowHeight (26);
        list.setColour (juce::ListBox::backgroundColourId, Theme::valueBox.withAlpha (0.5f));
        addAndMakeVisible (list);

        for (auto* b : { &loadButton, &favouriteButton, &defaultButton, &deleteButton, &saveButton, &closeButton })
            addAndMakeVisible (b);
        loadButton.onClick = [this] { loadSelected(); };
        favouriteButton.onClick = [this] { if (auto* p = selected()) { presets.setFavourite (*p, ! presets.isFavourite (*p)); refresh(); } };
        defaultButton.onClick = [this]
        {
            if (auto* p = selected())
                presets.setDefaultPreset (presets.getDefaultPresetKey() == p->key() ? nullptr : p);
            refresh();
        };
        deleteButton.onClick = [this] { confirmDelete(); };
        saveButton.onClick = [this] { askToSave(); };
        closeButton.onClick = [this] { if (onClose) onClose(); };
    }

    std::function<void()> onClose, onLoaded;

    /** Re-reads the preset folder and selects the current preset. */
    void refresh()
    {
        const auto previous = selected() != nullptr ? selected()->key() : juce::String();
        all = presets.getAllPresets();
        shown.clearQuick();
        const auto favourites = presets.settings->getFavourites();
        const auto text = search.getText().trim();
        const auto cat = category.getSelectedId() > 1 ? category.getText() : juce::String();

        for (const auto& p : all)
        {
            if (filter == 1 && ! p.isFactory) continue;
            if (filter == 2 && p.isFactory) continue;
            if (filter == 3 && ! favourites.contains (p.key())) continue;
            if (cat.isNotEmpty() && p.category != cat) continue;
            if (text.isNotEmpty() && ! p.name.containsIgnoreCase (text) && ! p.category.containsIgnoreCase (text)) continue;
            shown.add (p);
        }

        list.updateContent();
        int row = -1;
        for (int i = 0; i < shown.size(); ++i)
            if (shown[i].key() == previous || (previous.isEmpty() && shown[i].name == presets.getCurrentPresetName()))
                row = i;
        list.selectRow (row);
        updatePreview();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

        g.setColour (Theme::text);
        g.setFont (Theme::font (20.0f, true));
        g.drawText ("presets", getLocalBounds().reduced (16, 10).removeFromTop (26), juce::Justification::centredLeft);

        // Preview
        auto r = previewArea;
        g.setColour (Theme::valueBox.withAlpha (0.5f));
        g.fillRoundedRectangle (r.toFloat(), 4.0f);
        auto* p = selected();
        if (p == nullptr)
        {
            g.setColour (Theme::textDim);
            g.setFont (Theme::font (14.0f));
            g.drawText ("select a preset to preview it", r, juce::Justification::centred);
            return;
        }

        r = r.reduced (10);
        g.setColour (Theme::text);
        g.setFont (Theme::font (18.0f, true));
        g.drawText (p->name, r.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (p->category + (p->isFactory ? "  -  factory" : "  -  user"), r.removeFromTop (18), juce::Justification::centredLeft);
        r.removeFromTop (8);

        // Mini depth curve
        auto curveArea = r.removeFromTop (110).toFloat();
        g.setGradientFill (juce::ColourGradient (Theme::graphTop, 0.0f, curveArea.getY(), Theme::graphMiddle, 0.0f, curveArea.getBottom(), false));
        g.fillRoundedRectangle (curveArea, 3.0f);
        juce::Path path;
        const float zero = curveArea.getCentreY();
        for (float x = 0.0f; x <= curveArea.getWidth(); x += 2.0f)
        {
            const float hz = Spectral::minHz * std::pow (Spectral::maxHz / Spectral::minHz, x / curveArea.getWidth());
            const float db = DepthCurve::totalDb (previewBands, hz);
            const float y = juce::jlimit (curveArea.getY(), curveArea.getBottom(), zero - db * (curveArea.getHeight() * 0.45f / 18.0f));
            if (x <= 0.0f) path.startNewSubPath (curveArea.getX() + x, y);
            else           path.lineTo (curveArea.getX() + x, y);
        }
        g.setColour (Theme::curve);
        g.strokePath (path, juce::PathStrokeType (2.0f));
        r.removeFromTop (8);

        // Main settings
        g.setFont (Theme::font (14.0f));
        for (const auto& line : summary)
        {
            g.setColour (Theme::text.withAlpha (0.9f));
            g.drawText (line, r.removeFromTop (19), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        auto title = r.removeFromTop (30);
        closeButton.setBounds (title.removeFromRight (70).reduced (0, 2));
        r.removeFromTop (6);

        auto left = r.removeFromLeft (150);
        for (auto& b : filterButtons)
        {
            b.setBounds (left.removeFromTop (28));
            left.removeFromTop (4);
        }
        left.removeFromTop (8);
        category.setBounds (left.removeFromTop (28));
        r.removeFromLeft (12);

        previewArea = r.removeFromRight (juce::jmin (300, r.getWidth() / 2));
        auto buttons = previewArea.removeFromBottom (66);
        previewArea.removeFromBottom (6);
        auto row1 = buttons.removeFromTop (30), row2 = buttons.withTrimmedTop (6);
        const int bw = row1.getWidth() / 3;
        loadButton.setBounds (row1.removeFromLeft (bw).reduced (2, 0));
        favouriteButton.setBounds (row1.removeFromLeft (bw).reduced (2, 0));
        defaultButton.setBounds (row1.reduced (2, 0));
        saveButton.setBounds (row2.removeFromLeft (bw * 2).reduced (2, 0));
        deleteButton.setBounds (row2.reduced (2, 0));
        r.removeFromRight (12);

        search.setBounds (r.removeFromTop (28));
        r.removeFromTop (6);
        list.setBounds (r);
    }

private:
    //==========================================================================
    int getNumRows() override { return shown.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected) override
    {
        if (! juce::isPositiveAndBelow (row, shown.size()))
            return;
        const auto& p = shown[row];
        if (isSelected)
        {
            g.setColour (Theme::pink.withAlpha (0.25f));
            g.fillRect (0, 0, width, height);
        }
        const bool fav = presets.isFavourite (p);
        g.setColour (fav ? Theme::pink : Theme::textDim.withAlpha (0.4f));
        g.setFont (Theme::font (15.0f));
        g.drawText (fav ? juce::String::fromUTF8 ("\xe2\x98\x85") : juce::String::fromUTF8 ("\xe2\x98\x86"), 6, 0, 18, height, juce::Justification::centred);

        g.setColour (Theme::text);
        g.drawText (p.name + (presets.getDefaultPresetKey() == p.key() ? "  (default)" : ""), 30, 0, width - 150, height, juce::Justification::centredLeft);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f));
        g.drawText (p.category, width - 120, 0, 114, height, juce::Justification::centredRight);
    }

    void selectedRowsChanged (int) override { updatePreview(); }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { loadSelected(); }

    const PresetManager::PresetInfo* selected() const
    {
        const int row = list.getSelectedRow();
        return juce::isPositiveAndBelow (row, shown.size()) ? &shown.getReference (row) : nullptr;
    }

    void updatePreview()
    {
        summary.clear();
        previewBands = {};
        auto* p = selected();
        deleteButton.setEnabled (p != nullptr && ! p->isFactory);
        loadButton.setEnabled (p != nullptr);
        favouriteButton.setEnabled (p != nullptr);
        defaultButton.setEnabled (p != nullptr);
        if (p == nullptr)
        {
            repaint();
            return;
        }

        favouriteButton.setButtonText (presets.isFavourite (*p) ? "unfavourite" : "favourite");
        defaultButton.setButtonText (presets.getDefaultPresetKey() == p->key() ? "undefault" : "default");

        auto snap = presets.getSnapshot (*p);
        auto value = [&snap] (const juce::String& id) { return snap.count (id) ? snap[id] : 0.0f; };
        using BP = ParamIDs::BandParam;
        for (int i = 0; i < ParamIDs::numBands; ++i)
        {
            auto& b = previewBands[(size_t) i];
            b.active = value (ParamIDs::band (i, BP::active)) > 0.5f;
            b.enabled = value (ParamIDs::band (i, BP::enable)) > 0.5f;
            b.type = (DepthCurve::BandType) juce::roundToInt (value (ParamIDs::band (i, BP::type)));
            b.freq = value (ParamIDs::band (i, BP::freq));
            b.sens = value (ParamIDs::band (i, BP::sens));
            b.width = value (ParamIDs::band (i, BP::width));
        }

        summary.add ("mode: " + ParameterLayout::modeNames[juce::roundToInt (value (ParamIDs::mode))]
                     + "    depth: " + juce::String (value (ParamIDs::depth), 1)
                     + "    detail: " + juce::String (value (ParamIDs::detail), 1));
        summary.add ("attack: " + juce::String (value (ParamIDs::attack), 1) + " ms    release: "
                     + juce::String (juce::roundToInt (value (ParamIDs::release))) + " ms");
        summary.add ("max cut: " + juce::String (value (ParamIDs::maxCut), 1) + " dB    stereo: "
                     + ParameterLayout::stereoModeNames[juce::roundToInt (value (ParamIDs::stereoMode))]);
        summary.add ("quality: " + ParameterLayout::qualityNames[juce::roundToInt (value (ParamIDs::quality))]
                     + "    phase: " + ParameterLayout::phaseNames[juce::roundToInt (value (ParamIDs::phase))]);
        if (value (ParamIDs::scEnable) > 0.5f)
            summary.add ("uses the external sidechain");
        repaint();
    }

    void loadSelected()
    {
        if (auto* p = selected())
        {
            presets.loadPreset (*p);
            if (onLoaded) onLoaded();
        }
    }

    void confirmDelete()
    {
        auto* p = selected();
        if (p == nullptr || p->isFactory)
            return;
        const auto info = *p;
        juce::Component::SafePointer<PresetBrowser> safeThis (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Delete preset",
                                            "Delete \"" + info.name + "\"? This can't be undone.", "Delete", "Cancel", this,
                                            juce::ModalCallbackFunction::create ([safeThis, info] (int result)
                                            {
                                                if (result == 1 && safeThis != nullptr)
                                                {
                                                    safeThis->presets.deleteUserPreset (info);
                                                    safeThis->refresh();
                                                }
                                            }));
    }

    void askToSave()
    {
        auto* window = new juce::AlertWindow ("Save preset", "Name and category (an existing name is overwritten):",
                                              juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor ("name", presets.getCurrentPresetName());
        juce::StringArray cats (FactoryPresets::categories);
        cats.add ("User");
        window->addComboBox ("category", cats);
        if (auto* combo = window->getComboBoxComponent ("category"))
            combo->setText (presets.getCurrentCategory(), juce::dontSendNotification);
        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        juce::Component::SafePointer<PresetBrowser> safeThis (this);
        window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
        {
            if (result == 1 && safeThis != nullptr)
            {
                auto* combo = window->getComboBoxComponent ("category");
                safeThis->presets.saveUserPreset (window->getTextEditorContents ("name"),
                                                  combo != nullptr ? combo->getText() : juce::String ("User"));
                safeThis->refresh();
            }
        }), true);   // true = delete the window when it closes
    }

    PresetManager& presets;
    juce::Array<PresetManager::PresetInfo> all, shown;
    int filter = 0;

    std::array<juce::TextButton, 4> filterButtons;
    juce::ComboBox category;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton loadButton { "load" }, favouriteButton { "favourite" }, defaultButton { "default" },
                     deleteButton { "delete" }, saveButton { "save current as..." }, closeButton { "close" };

    juce::Rectangle<int> previewArea;
    DepthCurve::Bands previewBands {};
    juce::StringArray summary;
};

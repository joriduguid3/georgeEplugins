#pragma once

#include "ShapeEditor.h"
#include "ParamControl.h"
#include "../PluginProcessor.h"

/**
    The main area: everything about the currently selected Shaper.

        [ Name + description ............... Shapes menu | Grid ]
        [                                                      ]
        [                 ShapeEditor (draw here)              ]
        [                                                      ]
        MODULATION  Source Trigger Loop Sync Division Phase Depth Mix Band
        EFFECT      <this Shaper's own parameters>

    The effect controls are built automatically from whatever parameters the
    Shaper registered in its addParameters(), so new effects get a UI for free.
*/
class ShaperPanel : public juce::Component,
                    private juce::Timer
{
public:
    explicit ShaperPanel (ShaperFauxProcessor& p) : processor (p)
    {
        addAndMakeVisible (editor);

        shapesButton.onClick = [this] { showShapesMenu(); };
        addAndMakeVisible (shapesButton);

        gridBox.addItemList ({ "Grid: off", "Grid: 1/4", "Grid: 1/8", "Grid: 1/16", "Grid: 1/32" }, 1);
        gridBox.setSelectedId (4, juce::dontSendNotification);
        gridBox.onChange = [this]
        {
            static const int divisions[] = { 0, 4, 8, 16, 32 };
            editor.setGridDivisions (divisions[juce::jlimit (0, 4, gridBox.getSelectedItemIndex())]);
        };
        addAndMakeVisible (gridBox);

        startTimerHz (10);
    }

    void setShaper (ShaperType t)
    {
        type = t;
        auto* shaper = processor.engine.getShaper (t);
        const auto accent = Theme::accentFor (t);
        editor.setShaper (shaper, accent);

        modControls.clear();
        effectControls.clear();
        rateControl = divisionControl = nullptr;

        const auto* key = getInfo (t).key;
        auto& apvts = processor.apvts;

        // Modulation controls, in a fixed order.
        namespace S = ParamIDs::ShaperSuffix;
        for (const char* suffix : { S::source, S::trigger, S::loop, S::sync, S::division, S::rate,
                                    S::phase, S::depth, S::mix, S::band })
        {
            auto control = std::make_unique<ParamControl> (apvts, ParamIDs::forShaper (key, suffix), accent);
            if (juce::String (suffix) == S::rate)     rateControl = control.get();
            if (juce::String (suffix) == S::division) divisionControl = control.get();
            addAndMakeVisible (*control);
            modControls.push_back (std::move (control));
        }

        // Effect controls: every "<key>_..." parameter that isn't a common one.
        const juce::StringArray common { S::enabled, S::mix, S::depth, S::source, S::sync, S::division,
                                         S::rate, S::phase, S::band, S::trigger, S::loop };
        const auto prefix = juce::String (key) + "_";
        for (auto* param : processor.getParameters())
        {
            auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param);
            if (withId == nullptr || ! withId->paramID.startsWith (prefix))
                continue;
            if (common.contains (withId->paramID.fromFirstOccurrenceOf (prefix, false, false)))
                continue;

            auto control = std::make_unique<ParamControl> (apvts, withId->paramID, accent);
            addAndMakeVisible (*control);
            effectControls.push_back (std::move (control));
        }

        lastSync = -1;   // force the rate/division swap to refresh
        timerCallback();
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& info = getInfo (type);
        auto header = getLocalBounds().removeFromTop (headerHeight);

        g.setColour (Theme::accentFor (type));
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (info.name, header.removeFromLeft (190), juce::Justification::centredLeft);
        g.setColour (Theme::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (info.description, header.withTrimmedRight (250), juce::Justification::centredLeft);

        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("MODULATION", modLabelArea, juce::Justification::centredLeft);
        g.drawText ("EFFECT", effectLabelArea, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto header = r.removeFromTop (headerHeight);
        gridBox.setBounds (header.removeFromRight (110).reduced (0, 6));
        header.removeFromRight (6);
        shapesButton.setBounds (header.removeFromRight (120).reduced (0, 6));

        auto effectRow = r.removeFromBottom (ParamControl::preferredHeight);
        effectLabelArea = r.removeFromBottom (16);
        auto modRow = r.removeFromBottom (ParamControl::preferredHeight);
        modLabelArea = r.removeFromBottom (16);
        r.removeFromBottom (4);
        editor.setBounds (r);

        layoutRow (modRow, modControls);
        layoutRow (effectRow, effectControls);
    }

private:
    static constexpr int headerHeight = 36;

    void layoutRow (juce::Rectangle<int> row, std::vector<std::unique_ptr<ParamControl>>& controls)
    {
        const int visible = (int) std::count_if (controls.begin(), controls.end(), [] (auto& c) { return c->isVisible(); });
        const int width = juce::jmin (ParamControl::preferredWidth, row.getWidth() / juce::jmax (1, visible));
        for (auto& c : controls)
            if (c->isVisible())
                c->setBounds (row.removeFromLeft (width));
    }

    void timerCallback() override
    {
        // Show Division when synced, Rate (Hz) when free.
        const auto syncId = ParamIDs::forShaper (getInfo (type).key, ParamIDs::ShaperSuffix::sync);
        const int sync = processor.apvts.getRawParameterValue (syncId)->load() > 0.5f ? 1 : 0;
        if (sync != lastSync && rateControl != nullptr && divisionControl != nullptr)
        {
            lastSync = sync;
            divisionControl->setVisible (sync == 1);
            rateControl->setVisible (sync == 0);
            resized();
        }
    }

    void showShapesMenu()
    {
        juce::PopupMenu menu, saved;

        auto add = [&] (const char* name, ModShape s) { menu.addItem (name, [this, s] { editor.replaceShape (s); }); };
        menu.addSectionHeader ("Basic shapes");
        add ("Sine", ModShape::sine());
        add ("Triangle", ModShape::triangle());
        add ("Ramp up", ModShape::rampUp());
        add ("Ramp down", ModShape::rampDown());
        add ("Square", ModShape::square());
        add ("Pump (sidechain)", ModShape::pump());
        add ("Flat (top)", ModShape::flat (1.0f));
        add ("Flat (middle)", ModShape::flat (0.5f));

        for (const auto& file : processor.presetManager.getShapeFiles())
            saved.addItem (file.getFileNameWithoutExtension(), [this, file]
            {
                if (auto s = PresetManager::loadShape (file))
                    editor.replaceShape (*s);
            });
        if (saved.getNumItems() == 0)
            saved.addItem ("(none saved yet)", false, false, nullptr);
        menu.addSubMenu ("My shapes", saved);

        menu.addSeparator();
        menu.addItem ("Invert (flip upside down)", [this]
        {
            auto pts = editor.getShape().getPoints();
            for (auto& p : pts)
                p.y = 1.0f - p.y;
            editor.replaceShape (ModShape (pts));
        });
        menu.addItem ("Copy shape", [this] { PresetManager::copyShapeToClipboard (editor.getShape()); });
        menu.addItem ("Paste shape", [this]
        {
            if (auto s = PresetManager::pasteShapeFromClipboard())
                editor.replaceShape (*s);
        });
        menu.addItem ("Save shape...", [this] { askToSaveShape(); });
        menu.addItem ("Show shapes folder", [] { PresetManager::getShapeFolder().revealToUser(); });

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&shapesButton));
    }

    void askToSaveShape()
    {
        auto* window = new juce::AlertWindow ("Save Shape", "Name this shape:", juce::MessageBoxIconType::NoIcon, this);
        window->addTextEditor ("name", "My Shape");
        window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

        const auto shape = editor.getShape();
        window->enterModalState (true, juce::ModalCallbackFunction::create ([window, shape] (int result)
        {
            if (result == 1)
                PresetManager::saveShape (shape, window->getTextEditorContents ("name"));
        }), true);
    }

    ShaperFauxProcessor& processor;
    ShaperType type = ShaperType::volume;

    ShapeEditor editor;
    juce::TextButton shapesButton { "Shapes..." };
    juce::ComboBox gridBox;

    std::vector<std::unique_ptr<ParamControl>> modControls, effectControls;
    ParamControl* rateControl = nullptr;
    ParamControl* divisionControl = nullptr;
    int lastSync = -1;

    juce::Rectangle<int> modLabelArea, effectLabelArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperPanel)
};

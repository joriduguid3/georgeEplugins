#pragma once

#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/PresetBar.h"
#include "UI/ChainList.h"
#include "UI/ShaperPanel.h"
#include "UI/GlobalPanel.h"

/**
    The plugin window.

        +---------------------------------------------------------------+
        | ShaperFaux            [<] [ preset name ] [>] [Save]          |
        +-----------+---------------------------------------------------+
        | Chain     |  Selected Shaper: shape editor + controls         |
        | (order,   |                                                   |
        |  on/off)  |                                                   |
        +-----------+---------------------------------------------------+
        |  global settings                                              |
        +---------------------------------------------------------------+
*/
class ShaperFauxEditor : public juce::AudioProcessorEditor
{
public:
    explicit ShaperFauxEditor (ShaperFauxProcessor&);
    ~ShaperFauxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    ShaperFauxProcessor& processorRef;
    ShaperFauxLookAndFeel lookAndFeel;

    PresetBar presetBar { processorRef.presetManager };
    ShaperPanel shaperPanel { processorRef };
    GlobalPanel globalPanel { processorRef };
    ChainList chainList { processorRef, [this] (ShaperType t) { selectShaper (t); } };

    void selectShaper (ShaperType t);

    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperFauxEditor)
};

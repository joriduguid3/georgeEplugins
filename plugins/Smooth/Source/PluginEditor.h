#pragma once

#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/HintBar.h"
#include "UI/SidePanel.h"
#include "UI/BandPanel.h"
#include "UI/ReductionGraph.h"
#include "UI/AdvancedPanel.h"
#include "UI/PresetBrowser.h"

/**
    The plugin window.

        +--------+-------+-------------------------------------------------+
        | smooth | band  | [hint: name | value | help ]  [< preset >] A B  |
        |        |       |   undo redo  advanced  ?                        |
        | depth  | width +-------------------------------------------------+
        |        | freq  |                                                 |
        | detail | sens  |      reduction graph + depth curve + bands      |
        |        | side- |                                                 |
        | attack | chain |      (advanced drawer / preset browser open     |
        |        | mix   |       on top of the graph)                      |
        |        | trim  |                                                 |
        |        | delta |                                                 |
        |        | bypass|                                                 |
        +--------+-------+-------------------------------------------------+

    Everything is laid out at one design size (1240 x 720) inside `content`,
    which is then scaled to the window. So every size (Small .. Extra Large,
    or any size you drag the corner to) looks identical, just bigger.
*/
class SmoothEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit SmoothEditor (SmoothProcessor&);
    ~SmoothEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Mouse events from every child arrive here too (see constructor):
    // they start undo transactions and drive the hint bar.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int designWidth = 1240, designHeight = 720;

private:
    void timerCallback() override;
    void layoutContent();
    void showSettingsMenu();
    void setScale (float scale);
    void updateTooltips();
    void presetLoaded();

    SmoothProcessor& processorRef;
    SmoothLookAndFeel lookAndFeel;
    juce::SharedResourcePointer<GlobalSettings> settings;

    juce::Component content;
    BandSelection bandSelection { processorRef.apvts };

    SidePanel sidePanel { processorRef.apvts };
    BandPanel bandPanel { processorRef.apvts, bandSelection, processorRef.sidechainActive };
    HintBar hintBar { processorRef.apvts };
    ReductionGraph graph { bandSelection, processorRef.analysisFeed, processorRef.listenBand,
                           processorRef.listenSolo, *settings };
    AdvancedPanel advancedPanel { processorRef.apvts, bandSelection, [this] { return processorRef.getLatencySamples(); } };
    PresetBrowser presetBrowser { processorRef.presetManager };

    juce::TextButton prevButton { "<" }, presetButton, nextButton { ">" },
                     aButton { "A" }, bButton { "B" }, copyButton { "copy" },
                     undoButton { "undo" }, redoButton { "redo" },
                     advancedButton { "advanced" }, helpButton { "?" };

    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    bool sizeRestored = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SmoothEditor)
};

#pragma once

#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/Controls.h"
#include "UI/LearnButton.h"
#include "UI/AnalysisDisplay.h"

/**
    The plugin window.

    +--------------------------------------------------------------------------+
    | CLXSH  dynamic sidechain EQ   [< preset >][save]  undo redo  (sidechain) ≡ |
    +------------------+-------------------------------------------------------+
    | SOURCE           |                                                       |
    |  [Content    v]  |     analysis display: track + sidechain spectra,      |
    | LEARN            |     live reduction, potential cut, 4 band regions     |
    |  [   LEARN    ]  |     with draggable crossovers                         |
    |  profile status  |                                                       |
    | MODE             +-------------------------------------------------------+
    |  [Dynamic|Steady]| BANDS                  | REDUCTION                    |
    | STEREO           |  Low LowMid HiMid High |  Master Precision Atk Rel    |
    |  [L/R | M/S]     |                        |                    OUTPUT    |
    |  (Balance)       |                        |                    Out  Δ  ⏻ |
    +------------------+-------------------------------------------------------+

    Everything is laid out at one design size (1100 x 680) inside `content`,
    which is then scaled to the window, so every size looks the same.
*/
class ClxshEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit ClxshEditor (ClxshProcessor&);
    ~ClxshEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Every child's mouse-down also arrives here: one drag = one undo step.
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int designWidth = 1100, designHeight = 680;

    /** For the preview renderer: the display, to feed it a demo frame. */
    AnalysisDisplay& getDisplay() { return display; }

private:
    /** Draws the panels and section titles behind the controls. */
    struct Background : juce::Component
    {
        void paint (juce::Graphics&) override;
        juce::Rectangle<int> header, side, bottom, tips;
        juce::Array<std::pair<juce::Rectangle<int>, juce::String>> titles;
        bool sidechainConnected = false;
        juce::Rectangle<int> sidechainPill;
    };

    void timerCallback() override;
    void layoutContent();
    void showPresetMenu();
    void showSaveDialog();
    void showSettingsMenu();
    void setScale (float scale);

    ClxshProcessor& processorRef;
    ClxshLookAndFeel lookAndFeel;
    using APVTS = juce::AudioProcessorValueTreeState;
    APVTS& state;

    juce::Component content;
    Background background;

    // Source / Learn / Mode / Stereo
    juce::ComboBox contentBox;
    std::unique_ptr<APVTS::ComboBoxAttachment> contentAttachment;
    LearnButton learnButton;
    juce::Label profileLabel;
    juce::TextButton clearButton { "reset" };
    ChoiceButtons modeButtons { state, ParamIDs::mode,
                                { "Cut only while the sidechain plays, following it note by note",
                                  "Hold the learned cut steadily while the sidechain part plays (no pumping)" } };
    ChoiceButtons stereoButtons { state, ParamIDs::stereoMode,
                                  { "Process left and right", "Process mid (centre) and side (stereo width) separately" } };
    Knob balance { state, ParamIDs::balance, "Balance",
                   "Where the reduction goes. L/R: left (-) or right (+). M/S: mid (-) or side (+). 0 = both." };

    AnalysisDisplay display { state, processorRef.analysisFeed, [this]
                              {
                                  return AnalysisDisplay::LearnStatus { processorRef.isLearning(), processorRef.getLearnProgress() };
                              } };

    // Bands
    Knob bandKnobs[4] {
        { state, ParamIDs::bandAmount (0), "Low", "How much the Low band is reduced (100 % = the master amount)", Theme::bandTint (0) },
        { state, ParamIDs::bandAmount (1), "Low-Mid", "How much the Low-Mid band is reduced", Theme::bandTint (1) },
        { state, ParamIDs::bandAmount (2), "High-Mid", "How much the High-Mid band is reduced", Theme::bandTint (2) },
        { state, ParamIDs::bandAmount (3), "High", "How much the High band is reduced", Theme::bandTint (3) }
    };

    // Reduction + output
    Knob master    { state, ParamIDs::reduction, "Reduction", "Master Reduction: the deepest cut CLXSH makes where the clash is strongest" };
    Knob precision { state, ParamIDs::precision, "Precision", "Width of the cuts, like Q: low = broad and smooth, high = narrow and surgical" };
    Knob attack    { state, ParamIDs::attack, "Attack", "How fast the cut comes in when the sidechain starts" };
    Knob release   { state, ParamIDs::release, "Release", "How fast the cut goes away when the sidechain stops" };
    Knob outGain   { state, ParamIDs::outGain, "Out Gain", "Output level" };
    ToggleBox deltaButton  { state, ParamIDs::delta, "Delta", "Hear only what CLXSH removes", Theme::sidechain };
    ToggleBox bypassButton { state, ParamIDs::bypass, "Bypass", "Hear the track without CLXSH (click-free)", Theme::warning };

    // Header
    juce::TextButton prevButton { "<" }, presetButton, nextButton { ">" }, saveButton { "save" },
                     undoButton { "undo" }, redoButton { "redo" }, menuButton { "..." };

    std::unique_ptr<juce::TooltipWindow> tooltipWindow;
    bool showTooltips = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClxshEditor)
};

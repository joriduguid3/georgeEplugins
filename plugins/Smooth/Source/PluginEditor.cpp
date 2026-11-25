#include "PluginEditor.h"

SmoothEditor::SmoothEditor (SmoothProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);

    for (auto* c : std::initializer_list<juce::Component*> { &sidePanel, &bandPanel, &graph, &hintBar,
                                                              &prevButton, &presetButton, &nextButton, &aButton, &bButton,
                                                              &copyButton, &undoButton, &redoButton, &advancedButton, &helpButton })
        content.addAndMakeVisible (c);
    content.addChildComponent (advancedPanel);
    content.addChildComponent (presetBrowser);

    graph.onHint = [this] (const juce::String& n, const juce::String& v, const juce::String& h) { hintBar.showCustom (n, v, h); };

    // Presets
    auto& pm = processorRef.presetManager;
    prevButton.onClick = [this, &pm] { pm.loadNext (-1); presetLoaded(); };
    nextButton.onClick = [this, &pm] { pm.loadNext (+1); presetLoaded(); };
    presetButton.onClick = [this]
    {
        const bool show = ! presetBrowser.isVisible();
        advancedPanel.setVisible (false);
        presetBrowser.setVisible (show);
        if (show)
            presetBrowser.refresh();
    };
    presetBrowser.onClose = [this] { presetBrowser.setVisible (false); };
    presetBrowser.onLoaded = [this] { presetLoaded(); };
    Hint::set (presetButton, "preset", "click to browse, search, preview, save and favourite presets");

    // A/B
    aButton.setClickingTogglesState (false);
    bButton.setClickingTogglesState (false);
    aButton.onClick = [this] { processorRef.switchToSlot (0); presetLoaded(); };
    bButton.onClick = [this] { processorRef.switchToSlot (1); presetLoaded(); };
    copyButton.onClick = [this] { processorRef.copyToOtherSlot(); };
    Hint::set (aButton, "A / B", "two complete setups to compare; click to switch");
    Hint::set (bButton, "A / B", "two complete setups to compare; click to switch");
    Hint::set (copyButton, "copy", "copy the current setup to the other A/B slot");

    // Undo / redo
    undoButton.onClick = [this] { processorRef.undoManager.undo(); };
    redoButton.onClick = [this] { processorRef.undoManager.redo(); };
    Hint::set (undoButton, "undo", "undo the last change (cmd+Z)");
    Hint::set (redoButton, "redo", "redo (shift+cmd+Z)");

    advancedButton.setClickingTogglesState (false);
    advancedButton.onClick = [this]
    {
        presetBrowser.setVisible (false);
        advancedPanel.setVisible (! advancedPanel.isVisible());
    };
    Hint::set (advancedButton, "advanced", "mode, release, max cut, tilts, stereo, quality, latency, out gain");
    helpButton.onClick = [this] { showSettingsMenu(); };
    Hint::set (helpButton, "settings", "window size, tooltips, readouts, preset locks, default preset");

    // Every mouse event in the window also comes to this editor.
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);

    updateTooltips();
    layoutContent();

    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) designWidth / designHeight);
    setResizeLimits (designWidth * 6 / 10, designHeight * 6 / 10, designWidth * 2, designHeight * 2);
    const int savedWidth = settings->getInt (GlobalSettings::windowWidth, designWidth);
    setSize (savedWidth, savedWidth * designHeight / designWidth);
    sizeRestored = true;

    startTimerHz (5);
    timerCallback();
}

SmoothEditor::~SmoothEditor()
{
    removeMouseListener (this);
    // Children must stop using our LookAndFeel before it is destroyed.
    setLookAndFeel (nullptr);
}

void SmoothEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::sideBottom);
}

void SmoothEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale (scale));
    if (sizeRestored)   // don't save the in-between sizes from construction
        settings->setInt (GlobalSettings::windowWidth, getWidth());
}

void SmoothEditor::layoutContent()
{
    auto r = juce::Rectangle<int> (designWidth, designHeight);
    sidePanel.setBounds (r.removeFromLeft (240));
    bandPanel.setBounds (r.removeFromLeft (150));

    auto strip = r.removeFromTop (38);
    auto tools = strip.removeFromRight (440).reduced (4, 6);
    helpButton.setBounds (tools.removeFromRight (26));
    tools.removeFromRight (4);
    advancedButton.setBounds (tools.removeFromRight (70));
    tools.removeFromRight (6);
    redoButton.setBounds (tools.removeFromRight (40));
    tools.removeFromRight (2);
    undoButton.setBounds (tools.removeFromRight (40));
    tools.removeFromRight (6);
    copyButton.setBounds (tools.removeFromRight (38));
    tools.removeFromRight (2);
    bButton.setBounds (tools.removeFromRight (22));
    tools.removeFromRight (2);
    aButton.setBounds (tools.removeFromRight (22));
    tools.removeFromRight (6);
    prevButton.setBounds (tools.removeFromLeft (20));
    nextButton.setBounds (tools.removeFromRight (20));
    presetButton.setBounds (tools.reduced (2, 0));
    hintBar.setBounds (strip);

    graph.setBounds (r);
    advancedPanel.setBounds (r.withTrimmedTop (r.getHeight() - 290).reduced (10));
    presetBrowser.setBounds (r.reduced (10));
}

void SmoothEditor::timerCallback()
{
    presetButton.setButtonText (processorRef.presetManager.getCurrentPresetName());
    aButton.setToggleState (processorRef.getActiveSlot() == 0, juce::dontSendNotification);
    bButton.setToggleState (processorRef.getActiveSlot() == 1, juce::dontSendNotification);
    undoButton.setEnabled (processorRef.undoManager.canUndo());
    redoButton.setEnabled (processorRef.undoManager.canRedo());
    advancedButton.setToggleState (advancedPanel.isVisible(), juce::dontSendNotification);
}

void SmoothEditor::presetLoaded()
{
    bandSelection.validate();
    if (presetBrowser.isVisible())
        presetBrowser.refresh();
    timerCallback();
}

//==============================================================================
void SmoothEditor::mouseDown (const juce::MouseEvent&)
{
    // Each click starts a new undo step, so one knob drag = one undo.
    processorRef.undoManager.beginNewTransaction();
}

void SmoothEditor::mouseMove (const juce::MouseEvent& e) { hintBar.track (e.eventComponent); }
void SmoothEditor::mouseDrag (const juce::MouseEvent& e) { hintBar.track (e.eventComponent); }

bool SmoothEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
        return processorRef.undoManager.undo();
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0))
        return processorRef.undoManager.redo();
    return false;
}

//==============================================================================
void SmoothEditor::setScale (float scale)
{
    setSize (juce::roundToInt (designWidth * scale), juce::roundToInt (designHeight * scale));
}

void SmoothEditor::updateTooltips()
{
    if (settings->getBool (GlobalSettings::showTooltips, false))
    {
        if (tooltipWindow == nullptr)
            tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 700);
    }
    else
    {
        tooltipWindow.reset();
    }
}

void SmoothEditor::showSettingsMenu()
{
    juce::PopupMenu menu, sizes;
    const float current = (float) getWidth() / (float) designWidth;
    for (auto [scale, name] : { std::pair { 0.8f, "Small" }, { 1.0f, "Medium" }, { 1.2f, "Large" }, { 1.45f, "Extra Large" } })
        sizes.addItem (name, true, std::abs (current - scale) < 0.01f, [this, scale] { setScale (scale); });

    auto toggle = [this] (juce::PopupMenu& m, const juce::String& text, const juce::String& key, bool fallback,
                          std::function<void()> after = {})
    {
        const bool on = settings->getBool (key, fallback);
        m.addItem (text, true, on, [this, key, on, after]
        {
            settings->setBool (key, ! on);
            if (after) after();
            graph.repaint();
        });
    };

    menu.addSectionHeader ("Smooth " + juce::String (JucePlugin_VersionString));
    menu.addSubMenu ("Window size", sizes);
    toggle (menu, "Show tooltips", GlobalSettings::showTooltips, false, [this] { updateTooltips(); });
    toggle (menu, "Frequency readout on the graph", GlobalSettings::showReadout, true);
    toggle (menu, "Listen to a band while dragging it", GlobalSettings::autoListen, false);
    menu.addSeparator();
    toggle (menu, "Quality lock (keep quality + phase when changing presets)", GlobalSettings::qualityLock, false);
    toggle (menu, "Low latency lock (keep low latency when changing presets)", GlobalSettings::lowLatencyLock, false);
    menu.addSeparator();

    auto& pm = processorRef.presetManager;
    const auto currentName = pm.getCurrentPresetName();
    for (const auto& info : pm.getAllPresets())
        if (info.name == currentName)
        {
            menu.addItem ("Use \"" + currentName + "\" as the default for new instances", [&pm, info] { pm.setDefaultPreset (&info); });
            break;
        }
    menu.addItem ("Clear the default preset", pm.getDefaultPresetKey().isNotEmpty(), false, [&pm] { pm.setDefaultPreset (nullptr); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&helpButton));
}

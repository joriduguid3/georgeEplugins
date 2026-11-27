#include "PluginEditor.h"

ClxshEditor::ClxshEditor (ClxshProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), state (p.apvts)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.addAndMakeVisible (background);
    background.setInterceptsMouseClicks (false, false);

    // Source
    contentBox.addItemList (ParameterLayout::contentNames, 1);   // items must exist before attaching
    contentAttachment = std::make_unique<APVTS::ComboBoxAttachment> (state, ParamIDs::content, contentBox);
    contentBox.setTooltip ("What's on the sidechain. Tells the analysis where that source's important frequencies are.");

    learnButton.onClick = [this]
    {
        if (processorRef.isLearning())
            processorRef.finishLearning();
        else
            processorRef.startLearning();
    };

    profileLabel.setFont (Theme::font (12.0f));
    profileLabel.setColour (juce::Label::textColourId, Theme::textDim);
    profileLabel.setJustificationType (juce::Justification::centredLeft);
    clearButton.setTooltip ("Forget the learned profile and go back to the content type's curve");
    clearButton.onClick = [this] { processorRef.clearLearnedProfile(); };

    balance.setBipolar();

    for (auto* c : std::initializer_list<juce::Component*> { &contentBox, &learnButton, &profileLabel, &clearButton,
                                                              &modeButtons, &stereoButtons, &balance, &display,
                                                              &master, &precision, &attack, &release, &outGain,
                                                              &deltaButton, &bypassButton,
                                                              &prevButton, &presetButton, &nextButton, &saveButton,
                                                              &undoButton, &redoButton, &menuButton })
        content.addAndMakeVisible (c);
    for (auto& k : bandKnobs)
        content.addAndMakeVisible (k);

    // Header buttons
    auto& pm = processorRef.presetManager;
    prevButton.onClick = [&pm] { pm.loadNext (-1); };
    nextButton.onClick = [&pm] { pm.loadNext (+1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    presetButton.setTooltip ("Presets: one for each mixing situation. Learn again after loading one.");
    saveButton.onClick = [this] { showSaveDialog(); };
    saveButton.setTooltip ("Save the current settings (and the learned profile) as a user preset");
    undoButton.onClick = [this] { processorRef.undoManager.undo(); };
    redoButton.onClick = [this] { processorRef.undoManager.redo(); };
    undoButton.setTooltip ("Undo (cmd+Z)");
    redoButton.setTooltip ("Redo (shift+cmd+Z)");
    menuButton.onClick = [this] { showSettingsMenu(); };
    menuButton.setTooltip ("Window size and tooltips");

    addMouseListener (this, true);
    setWantsKeyboardFocus (true);
    tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 800);

    layoutContent();
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) designWidth / designHeight);
    setResizeLimits (designWidth * 6 / 10, designHeight * 6 / 10, designWidth * 2, designHeight * 2);
    setSize (designWidth, designHeight);

    startTimerHz (15);
    timerCallback();
}

ClxshEditor::~ClxshEditor()
{
    removeMouseListener (this);
    // Children must stop using our LookAndFeel before it is destroyed.
    setLookAndFeel (nullptr);
}

void ClxshEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);
}

void ClxshEditor::resized()
{
    const float scale = (float) getWidth() / (float) designWidth;
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (juce::AffineTransform::scale (scale));
}

//==============================================================================
void ClxshEditor::layoutContent()
{
    auto r = juce::Rectangle<int> (designWidth, designHeight);
    background.setBounds (r);
    background.titles.clear();
    auto title = [this] (juce::Rectangle<int>& area, const juce::String& text)
    {
        background.titles.add ({ area.removeFromTop (18), text });
    };

    // Header
    auto header = r.removeFromTop (52);
    background.header = header;
    auto h = header.reduced (14, 11);
    h.removeFromLeft (250);   // title (painted)
    menuButton.setBounds (h.removeFromRight (34));
    h.removeFromRight (12);
    background.sidechainPill = h.removeFromRight (150);
    h.removeFromRight (16);
    redoButton.setBounds (h.removeFromRight (52));
    h.removeFromRight (4);
    undoButton.setBounds (h.removeFromRight (52));
    h.removeFromRight (24);
    prevButton.setBounds (h.removeFromLeft (30));
    h.removeFromLeft (4);
    auto presetArea = h;
    saveButton.setBounds (presetArea.removeFromRight (56));
    presetArea.removeFromRight (4);
    nextButton.setBounds (presetArea.removeFromRight (30));
    presetArea.removeFromRight (4);
    presetButton.setBounds (presetArea);

    r.reduce (10, 0);
    r.removeFromBottom (10);

    // Side panel
    auto side = r.removeFromLeft (230);
    background.side = side;
    side.reduce (14, 12);
    title (side, "SOURCE");
    contentBox.setBounds (side.removeFromTop (30));
    side.removeFromTop (16);
    title (side, "LEARN");
    learnButton.setBounds (side.removeFromTop (46));
    side.removeFromTop (6);
    auto status = side.removeFromTop (22);
    clearButton.setBounds (status.removeFromRight (52).reduced (0, 1));
    profileLabel.setBounds (status);
    side.removeFromTop (16);
    title (side, "MODE");
    modeButtons.setBounds (side.removeFromTop (30));
    side.removeFromTop (16);
    title (side, "STEREO");
    stereoButtons.setBounds (side.removeFromTop (30));
    side.removeFromTop (8);
    balance.setBounds (side.removeFromTop (110).withSizeKeepingCentre (110, 110));
    side.removeFromTop (16);
    background.tips = side;

    r.removeFromLeft (10);

    // Bottom controls
    auto bottom = r.removeFromBottom (150);
    background.bottom = bottom;
    bottom.reduce (14, 10);

    auto bands = bottom.removeFromLeft (340);
    title (bands, "BANDS");
    for (auto& k : bandKnobs)
        k.setBounds (bands.removeFromLeft (85).reduced (2, 0));

    bottom.removeFromLeft (14);
    auto output = bottom.removeFromRight (160);
    title (output, "OUTPUT");
    auto toggles = output.removeFromRight (70).withTrimmedTop (16);
    deltaButton.setBounds (toggles.removeFromTop (34).reduced (0, 2));
    toggles.removeFromTop (8);
    bypassButton.setBounds (toggles.removeFromTop (34).reduced (0, 2));
    outGain.setBounds (output.reduced (2, 0));

    bottom.removeFromRight (14);
    auto reduction = bottom;
    title (reduction, "REDUCTION");
    const int w = reduction.getWidth() / 4;
    for (auto* k : { &master, &precision, &attack, &release })
        k->setBounds (reduction.removeFromLeft (w).reduced (2, 0));

    r.removeFromBottom (10);
    display.setBounds (r);
}

void ClxshEditor::Background::paint (juce::Graphics& g)
{
    g.fillAll (Theme::background);

    // Header: name and subtitle
    g.setColour (Theme::panel);
    g.fillRect (header);
    g.setColour (Theme::outline);
    g.drawHorizontalLine (header.getBottom() - 1, 0.0f, (float) getWidth());
    g.setColour (Theme::text);
    g.setFont (Theme::font (24.0f, true));
    g.drawText ("CLXSH", header.withTrimmedLeft (16).withWidth (100), juce::Justification::centredLeft);
    g.setColour (Theme::textDim);
    g.setFont (Theme::font (12.0f));
    g.drawText ("dynamic sidechain EQ", header.withTrimmedLeft (106).withWidth (150), juce::Justification::centredLeft);

    // Sidechain status pill
    const auto pill = sidechainPill.toFloat().reduced (0.0f, 3.0f);
    const auto c = sidechainConnected ? Theme::sidechain : Theme::textDim;
    g.setColour (c.withAlpha (0.12f));
    g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
    g.setColour (c);
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ pill.getX() + 14.0f, pill.getCentreY() }));
    g.setFont (Theme::font (12.0f, true));
    g.drawText (sidechainConnected ? "sidechain in" : "no sidechain", pill.withTrimmedLeft (24.0f), juce::Justification::centredLeft);

    for (auto area : { side, bottom })
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (area.toFloat(), 6.0f);
    }
    for (const auto& [area, text] : titles)
        drawSectionTitle (g, area, text);

    // Quick start
    auto t = tips;
    drawSectionTitle (g, t.removeFromTop (18), "QUICK START");
    g.setFont (Theme::font (12.0f));
    int step = 1;
    for (const auto* line : { "Send the vocal or kick to Side Chain",
                              "Pick what it is under Source",
                              "Play the song and press Learn",
                              "Set Reduction, then shape each band" })
    {
        auto row = t.removeFromTop (30);
        g.setColour (Theme::accent);
        g.drawText (juce::String (step++), row.removeFromLeft (16), juce::Justification::topLeft);
        g.setColour (Theme::textDim);
        g.drawFittedText (line, row, juce::Justification::topLeft, 2);
    }
}

//==============================================================================
void ClxshEditor::timerCallback()
{
    learnButton.setStatus (processorRef.isLearning(), processorRef.getLearnProgress());

    const bool learned = processorRef.hasLearnedProfile();
    profileLabel.setText (learned ? "learned (" + processorRef.getLearnedContentName() + ")"
                                  : contentBox.getText() + " curve (not learned)",
                          juce::dontSendNotification);
    clearButton.setEnabled (learned);

    const bool sc = processorRef.sidechainConnected.load();
    if (sc != background.sidechainConnected)
    {
        background.sidechainConnected = sc;
        background.repaint();
    }

    const bool midSide = state.getRawParameterValue (ParamIDs::stereoMode)->load() > 0.5f;
    balance.label.setText (midSide ? "Balance  mid | side" : "Balance  L | R", juce::dontSendNotification);

    presetButton.setButtonText (processorRef.presetManager.getCurrentPresetName());
    undoButton.setEnabled (processorRef.undoManager.canUndo());
    redoButton.setEnabled (processorRef.undoManager.canRedo());
}

void ClxshEditor::mouseDown (const juce::MouseEvent&)
{
    processorRef.undoManager.beginNewTransaction();
}

bool ClxshEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
        return processorRef.undoManager.undo();
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0))
        return processorRef.undoManager.redo();
    return false;
}

//==============================================================================
void ClxshEditor::showPresetMenu()
{
    auto& pm = processorRef.presetManager;
    const auto all = pm.getAllPresets();
    const auto current = pm.getCurrentPresetName();

    juce::PopupMenu menu;
    juce::StringArray categories (FactoryPresets::categories);
    categories.add ("User");
    for (const auto& category : categories)
    {
        juce::PopupMenu sub;
        for (const auto& info : all)
            if (info.category == category)
                sub.addItem (info.name, true, info.name == current, [&pm, info] { pm.loadPreset (info); });
        if (sub.getNumItems() > 0)
            menu.addSubMenu (category, sub);
    }

    juce::PopupMenu del;
    for (const auto& info : all)
        if (! info.isFactory)
            del.addItem (info.name, [&pm, info] { pm.deleteUserPreset (info); });
    if (del.getNumItems() > 0)
    {
        menu.addSeparator();
        menu.addSubMenu ("Delete user preset", del);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton));
}

void ClxshEditor::showSaveDialog()
{
    auto* window = new juce::AlertWindow ("Save preset", "Name for the new preset (the learned profile is saved too):",
                                          juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", processorRef.presetManager.getCurrentPresetName());
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    window->enterModalState (true, juce::ModalCallbackFunction::create ([this, window] (int result)
    {
        if (result == 1)
            processorRef.presetManager.saveUserPreset (window->getTextEditorContents ("name"));
    }), true);
}

void ClxshEditor::setScale (float scale)
{
    setSize (juce::roundToInt (designWidth * scale), juce::roundToInt (designHeight * scale));
}

void ClxshEditor::showSettingsMenu()
{
    juce::PopupMenu menu, sizes;
    const float current = (float) getWidth() / (float) designWidth;
    for (auto [scale, name] : { std::pair { 0.8f, "Small" }, { 1.0f, "Medium" }, { 1.25f, "Large" } })
        sizes.addItem (name, true, std::abs (current - scale) < 0.01f, [this, scale] { setScale (scale); });

    menu.addSectionHeader ("CLXSH " + juce::String (JucePlugin_VersionString)
                           + "  (latency " + juce::String (processorRef.getLatencySamples()) + " samples)");
    menu.addSubMenu ("Window size", sizes);
    menu.addItem ("Show tooltips", true, showTooltips, [this]
    {
        showTooltips = ! showTooltips;
        if (showTooltips)
            tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 800);
        else
            tooltipWindow.reset();
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
}

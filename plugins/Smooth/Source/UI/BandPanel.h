#pragma once

#include "Controls.h"
#include "BandSelection.h"

/**
    Second column: the selected band (enable, type, width, freq, sens), then
    sidechain, mix, trim, delta and bypass.

    The band controls re-attach to whichever band is selected on the graph.
*/
class BandPanel : public juce::Component,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    using BP = ParamIDs::BandParam;

    BandPanel (juce::AudioProcessorValueTreeState& s, BandSelection& sel, std::atomic<bool>& sidechainActiveRef)
        : apvts (s), bands (sel), sidechainActive (sidechainActiveRef),
          mix (s, ParamIDs::mix, "mix", "blend of processed and original signal"),
          trim (s, ParamIDs::wetTrim, "trim", "level of the processed signal before the mix")
    {
        for (auto* c : std::initializer_list<juce::Component*> { &enable, &typeButton, &width, &freq, &sens, &power,
                                                                  &mix, &trim, &delta, &bypass })
            addAndMakeVisible (c);

        typeButton.onClick = [this] { showTypeMenu(); };
        Hint::set (typeButton, "band type", "low/high cut, low/high shelf, bell, band pass, band reject or tilt");
        typeButton.setColour (juce::TextButton::buttonColourId, Theme::valueBox.withAlpha (0.5f));

        power.bind (apvts, ParamIDs::scEnable);
        Hint::set (power, "sidechain", "use the plugin's side chain input to decide what gets cut", ParamIDs::scEnable);
        delta.bind (apvts, ParamIDs::delta, "hear only what Smooth removes");
        bypass.bind (apvts, ParamIDs::bypass, "click-free bypass for A/B listening");

        bands.addChangeListener (this);
        rebind();
        startTimerHz (5);
    }

    ~BandPanel() override { bands.removeChangeListener (this); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::bandColumn);
        g.setColour (Theme::bandSection);
        g.fillRect (sidechainArea);

        g.setColour (Theme::text);
        g.setFont (Theme::font (19.0f));
        g.drawText ("sidechain", sidechainArea.withHeight (40).translated (0, 8), juce::Justification::centred);

        if (power.getToggleState() && ! sidechainActive.load())
        {
            g.setFont (Theme::font (12.0f));
            g.setColour (Theme::textDim);
            g.drawText ("no input", sidechainArea.removeFromBottom (18), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8, 0);
        auto top = r.removeFromTop (44);
        typeButton.setBounds (top.removeFromRight (44).reduced (0, 11));
        enable.setBounds (top.reduced (0, 8));

        const int knobH = 118;
        width.setBounds (r.removeFromTop (knobH).reduced (14, 0));
        freq.setBounds (r.removeFromTop (knobH).reduced (14, 0));
        sens.setBounds (r.removeFromTop (knobH).reduced (14, 0));
        r.removeFromTop (6);

        sidechainArea = juce::Rectangle<int> (0, r.getY(), getWidth(), 92);
        power.setBounds (sidechainArea.withSizeKeepingCentre (34, 34).translated (0, 16));
        r.removeFromTop (102);

        mix.setBounds (r.removeFromTop (58));
        trim.setBounds (r.removeFromTop (58));
        r.removeFromTop (4);
        delta.setBounds (r.removeFromTop (30).withTrimmedLeft (14));
        bypass.setBounds (r.removeFromTop (30).withTrimmedLeft (14));
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebind(); }

    void timerCallback() override
    {
        // Band type can change from a menu, preset or automation
        const int b = bands.getPrimary();
        typeButton.setButtonText (b >= 0 ? shortTypeName (bands.read (b).type) : juce::String ("-"));
        repaint (sidechainArea);
    }

    void rebind()
    {
        const int b = bands.getPrimary();
        if (b == boundBand)
            return;
        boundBand = b;

        if (b < 0)
        {
            for (auto* k : { &width, &freq, &sens })
                k->unbind();
            enable.unbind();
            enable.setEnabled (false);
            typeButton.setEnabled (false);
        }
        else
        {
            width.bind (apvts, ParamIDs::band (b, BP::width), "band width in octaves (also: mouse wheel on the dot)");
            freq.bind (apvts, ParamIDs::band (b, BP::freq), "centre / corner frequency of the band");
            sens.bind (apvts, ParamIDs::band (b, BP::sens), "more (+) or less (-) suppression in this band's range");
            enable.bind (apvts, ParamIDs::band (b, BP::enable), "switch this band on or off without losing its settings");
            enable.setEnabled (true);
            typeButton.setEnabled (true);
        }
        timerCallback();
    }

    static juce::String shortTypeName (DepthCurve::BandType t)
    {
        static const char* names[] = { "LC", "LS", "HS", "HC", "bell", "BP", "BR", "tilt" };
        return names[(int) t];
    }

    void showTypeMenu()
    {
        const int b = bands.getPrimary();
        if (b < 0)
            return;
        juce::PopupMenu menu;
        const int current = (int) bands.read (b).type;
        for (int t = 0; t < DepthCurve::numBandTypes; ++t)
            menu.addItem (ParameterLayout::bandTypeNames[t], true, t == current, [this, t]
            {
                for (int sel : bands.getSelected())
                    bands.set (sel, BP::type, (float) t);
                timerCallback();
            });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&typeButton));
    }

    juce::AudioProcessorValueTreeState& apvts;
    BandSelection& bands;
    std::atomic<bool>& sidechainActive;
    int boundBand = -2;

    DotToggle enable { "enable", DotToggle::Style::filledDot };
    juce::TextButton typeButton;
    Knob width { "width", Theme::pink }, freq { "freq", Theme::pink }, sens { "sens", Theme::pink };
    PowerButton power;
    NumberBox mix, trim;
    DotToggle delta { "delta" }, bypass { "bypass" };
    juce::Rectangle<int> sidechainArea;
};

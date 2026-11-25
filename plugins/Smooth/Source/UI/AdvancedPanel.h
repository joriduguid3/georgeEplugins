#pragma once

#include "Controls.h"
#include "BandSelection.h"

/**
    The "advanced" drawer that slides over the lower part of the graph:
    everything that isn't on the main screen.

      detection  mode (Soft/Hard), release, max cut
      tilt       detail / attack / release tilt
      stereo     L/R or M/S, link, focus
      quality    quality, phase, low latency (+ the resulting latency)
      output     out gain, sidechain listen, selected band's stereo focus
*/
class AdvancedPanel : public juce::Component,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    using BP = ParamIDs::BandParam;

    AdvancedPanel (juce::AudioProcessorValueTreeState& s, BandSelection& sel, std::function<int()> latencyFn)
        : apvts (s), bands (sel), getLatency (std::move (latencyFn)),
          mode (s, ParamIDs::mode, "mode", "Soft: adaptive, follows the signal. Hard: level-dependent, stronger"),
          stereoMode (s, ParamIDs::stereoMode, "stereo", "process left/right or mid/side"),
          quality (s, ParamIDs::quality, "quality", "time resolution of the cuts (more = more CPU)"),
          phase (s, ParamIDs::phase, "phase", "minimum phase (no extra latency) or linear phase (adds latency)")
    {
        release.bind (s, ParamIDs::release, "how fast cuts let go once a resonance is gone");
        maxCut.bind (s, ParamIDs::maxCut, "the most any frequency can be reduced");
        detailTilt.bind (s, ParamIDs::detailTilt, "+ = more surgical in the highs, broader in the lows (and vice versa)");
        attackTilt.bind (s, ParamIDs::attackTilt, "+ = faster attack in the highs, slower in the lows (keeps bass punch)");
        releaseTilt.bind (s, ParamIDs::releaseTilt, "+ = faster release in the highs, slower in the lows");
        link.bind (s, ParamIDs::stereoLink, "100% = both channels get identical cuts; 0% = independent");
        focus.bind (s, ParamIDs::stereoFocus, "shift processing towards L/Mid (-) or R/Side (+)");
        outGain.bind (s, ParamIDs::outGain, "final output level, after the mix");
        lowLatency.bind (s, ParamIDs::lowLatency, "zero latency for tracking: Normal quality, minimum phase, no lookahead");
        scListen.bind (s, ParamIDs::scListen, "hear the sidechain input");

        for (auto* c : std::initializer_list<juce::Component*> { &mode, &release, &maxCut, &detailTilt, &attackTilt, &releaseTilt,
                                                                  &stereoMode, &link, &focus, &quality, &phase, &lowLatency,
                                                                  &outGain, &scListen, &bandFocus, &closeButton })
            addAndMakeVisible (c);

        for (auto* k : { &release, &maxCut, &detailTilt, &attackTilt, &releaseTilt, &link, &focus, &outGain, &bandFocus })
            k->setCompact();
        lowLatency.setFontSize (14.0f);
        scListen.setFontSize (14.0f);

        closeButton.onClick = [this] { setVisible (false); };
        bands.addChangeListener (this);
        changeListenerCallback (nullptr);
        startTimerHz (4);
    }

    ~AdvancedPanel() override { bands.removeChangeListener (this); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (13.0f, true));
        for (const auto& [area, text] : headings)
            g.drawText (text, area, juce::Justification::centredLeft);

        g.setFont (Theme::font (13.0f));
        g.drawText ("latency: " + juce::String (latencySamples) + " samples", latencyArea, juce::Justification::centredLeft);
    }

    void resized() override
    {
        headings.clear();
        auto r = getLocalBounds().reduced (12, 8);
        auto titleRow = r.removeFromTop (18);
        closeButton.setBounds (titleRow.removeFromRight (60));

        // A section is a heading above a row of controls, each with its own width.
        auto section = [&] (juce::Rectangle<int>& row, const juce::String& name,
                            std::initializer_list<std::pair<juce::Component*, int>> items)
        {
            int total = 0;
            for (auto& item : items)
                total += item.second;
            auto s = row.removeFromLeft (total);
            headings.push_back ({ s.withHeight (16).translated (4, -18), name });
            for (auto& [c, w] : items)
                c->setBounds (s.removeFromLeft (w).reduced (2, 0));
            row.removeFromLeft (12);
        };

        const int colW = 84;
        auto row1 = r.removeFromTop ((r.getHeight() - 8) / 2).withTrimmedTop (2);
        r.removeFromTop (26);
        auto row2 = r;

        section (row1, "DETECTION", { { &mode, colW }, { &release, colW }, { &maxCut, colW } });
        section (row1, "TILT", { { &detailTilt, colW }, { &attackTilt, colW }, { &releaseTilt, colW } });
        section (row1, "OUTPUT", { { &outGain, colW } });

        section (row2, "STEREO", { { &stereoMode, colW }, { &link, colW }, { &focus, colW } });
        section (row2, "QUALITY", { { &quality, colW }, { &phase, colW }, { &lowLatency, 112 } });
        section (row2, "SIDECHAIN / BAND", { { &scListen, 100 }, { &bandFocus, colW } });

        // Choice boxes and toggles don't need the full knob height
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &stereoMode, &quality, &phase })
            c->setBounds (c->getBounds().withHeight (54).translated (0, 16));
        for (auto* c : std::initializer_list<juce::Component*> { &lowLatency, &scListen })
            c->setBounds (c->getBounds().withHeight (28).translated (0, 36));
        latencyArea = quality.getBounds().withY (quality.getBottom() + 6).withHeight (18).withWidth (2 * colW);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const int b = bands.getPrimary();
        if (b == boundBand)
            return;
        boundBand = b;
        if (b >= 0)
            bandFocus.bind (apvts, ParamIDs::band (b, BP::focus), "stereo / mid-side emphasis of the selected band");
        else
            bandFocus.unbind();
    }

    void timerCallback() override
    {
        if (getLatency && getLatency() != latencySamples)
        {
            latencySamples = getLatency();
            repaint();
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    BandSelection& bands;
    std::function<int()> getLatency;
    int boundBand = -2, latencySamples = 0;

    ChoiceBox mode, stereoMode, quality, phase;
    Knob release { "release", Theme::text }, maxCut { "max cut", Theme::text },
         detailTilt { "detail tilt", Theme::text }, attackTilt { "attack tilt", Theme::text },
         releaseTilt { "release tilt", Theme::text }, link { "link", Theme::text }, focus { "focus", Theme::text },
         outGain { "out gain", Theme::text }, bandFocus { "band focus", Theme::pink };
    DotToggle lowLatency { "low latency" }, scListen { "sc listen" };
    juce::TextButton closeButton { "close" };
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> headings;
    juce::Rectangle<int> latencyArea;
};

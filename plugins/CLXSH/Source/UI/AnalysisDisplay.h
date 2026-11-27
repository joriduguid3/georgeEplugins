#pragma once

#include "Theme.h"
#include "../Core/AnalysisFeed.h"
#include "../Parameters/ParameterLayout.h"

/**
    The big display: where the two signals clash, and what CLXSH does about it.

      grey fill      the main signal's spectrum (the track CLXSH is on)
      amber line     the sidechain's spectrum (the source you make space for)
      teal fill      the reduction being applied right now, hanging from the
                     top edge (right-hand scale, dB)
      dashed teal    the most CLXSH would cut with the current profile, band
                     amounts and Master Reduction (where the profile points)
      4 regions      Low / Low-Mid / High-Mid / High with each band's amount.
                     Drag the lines between them to move the crossovers
                     (double-click a line to reset it).

    Spectra are on a -90..0 dB scale, frequency is logarithmic, 20 Hz..20 kHz.
*/
class AnalysisDisplay : public juce::Component,
                        public juce::SettableTooltipClient,
                        private juce::Timer
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;
    using Curve = LogBands::Curve;

    struct LearnStatus { bool learning = false; float progress = 0.0f; };

    AnalysisDisplay (APVTS& s, AnalysisFeed& f, std::function<LearnStatus()> learnStatusFn)
        : state (s), feed (f), learnStatus (std::move (learnStatusFn))
    {
        smoothedSc.fill (-120.0f);
        smoothedMain.fill (-120.0f);
        frame.reductionDb.fill (0.0f);
        setTooltip ("Grey: your track. Amber: the sidechain. Teal: what CLXSH is cutting. "
                    "Drag the lines between the bands to move the crossovers.");
        startTimerHz (30);
    }

    /** For the preview renderer and tests: show a given frame. */
    void showFrame (const AnalysisFeed::Frame& f)
    {
        frame = f;
        smoothedSc = f.sidechainDb;
        smoothedMain = f.mainDb;
        repaint();
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (bounds, 6.0f);

        const auto plot = plotArea();
        const auto xovers = crossovers();

        // Band regions, names and amounts
        float left = plot.getX();
        for (int b = 0; b < 4; ++b)
        {
            const float right = b < 3 ? xFor (xovers[(size_t) b]) : plot.getRight();
            const auto region = juce::Rectangle<float> (left, plot.getY(), right - left, plot.getHeight());
            g.setColour (Theme::bandTint (b).withAlpha (0.045f));
            g.fillRect (region);

            const float amount = state.getRawParameterValue (ParamIDs::bandAmount (b))->load();
            g.setFont (Theme::font (12.0f, true));
            g.setColour (Theme::bandTint (b).withAlpha (0.85f));
            const auto labelArea = region.withHeight (18.0f).translated (0.0f, plot.getHeight() - 20.0f).toNearestInt();
            g.drawText (ParameterLayout::bandNames[b] + "  " + juce::String (juce::roundToInt (amount * 100.0f)) + "%",
                        labelArea, juce::Justification::centred);
            left = right;
        }

        // Grid
        g.setFont (Theme::font (11.0f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xFor (hz);
            g.setColour (Theme::outline.withAlpha (0.6f));
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
            g.setColour (Theme::textDim);
            g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 0) + "k" : juce::String ((int) hz),
                        juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 2.0f, 40.0f, 14.0f), juce::Justification::centred);
        }
        for (float db : { 6.0f, 12.0f, 18.0f, 24.0f })
        {
            const float y = yForReduction (db);
            g.setColour (Theme::outline.withAlpha (0.35f));
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
            g.setColour (Theme::accent.withAlpha (0.7f));
            g.drawText ("-" + juce::String ((int) db), juce::Rectangle<float> (plot.getRight() + 2.0f, y - 7.0f, 26.0f, 14.0f),
                        juce::Justification::centredLeft);
        }

        // Main signal spectrum (filled)
        {
            juce::Path p;
            p.startNewSubPath (plot.getX(), plot.getBottom());
            for (int k = 0; k < LogBands::numBands; ++k)
                p.lineTo (xFor (LogBands::centreHz (k)), yForSpectrum (smoothedMain[(size_t) k]));
            p.lineTo (plot.getRight(), plot.getBottom());
            p.closeSubPath();
            g.setColour (Theme::mainSignal.withAlpha (0.45f));
            g.fillPath (p);
        }

        // Sidechain spectrum (line)
        if (frame.sidechainConnected)
        {
            g.setColour (Theme::sidechain.withAlpha (0.9f));
            g.strokePath (curvePath (smoothedSc, [this] (float v) { return yForSpectrum (v); }),
                          juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        }

        // Potential cut (dashed) and the reduction right now (filled from the top)
        {
            const auto bandCurve = LogBands::userBandCurve (bandAmounts(), xovers);
            const float master = state.getRawParameterValue (ParamIDs::reduction)->load();
            Curve potential;
            for (size_t k = 0; k < potential.size(); ++k)
                potential[k] = juce::jmin (30.0f, master * bandCurve[k] * frame.profile[k]);

            auto dashed = curvePath (potential, [this] (float v) { return yForReduction (v); });
            juce::Path dashedOut;
            const float dashes[] = { 4.0f, 4.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashedOut, dashed, dashes, 2);
            g.setColour (Theme::accent.withAlpha (0.55f));
            g.fillPath (dashedOut);

            auto line = curvePath (frame.reductionDb, [this] (float v) { return yForReduction (v); });
            juce::Path fill (line);
            fill.lineTo (plot.getRight(), plot.getY());
            fill.lineTo (plot.getX(), plot.getY());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (Theme::accent.withAlpha (0.55f), 0.0f, plot.getY(),
                                                     Theme::accent.withAlpha (0.2f), 0.0f, yForReduction (24.0f), false));
            g.fillPath (fill);
            g.setColour (Theme::accent);
            g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
        }

        // Crossover handles
        for (int x = 0; x < 3; ++x)
        {
            const float px = xFor (xovers[(size_t) x]);
            const bool hot = x == hoverCrossover || x == dragCrossover;
            g.setColour (hot ? Theme::text : Theme::textDim.withAlpha (0.6f));
            g.drawLine (px, plot.getY(), px, plot.getBottom(), hot ? 2.0f : 1.0f);
            g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 22.0f).withCentre ({ px, plot.getCentreY() }), 3.0f);
            if (hot)
            {
                g.setFont (Theme::font (12.0f, true));
                g.drawText (ParameterLayout::formatHz (xovers[(size_t) x]) + " Hz",
                            juce::Rectangle<float> (px + 8.0f, plot.getCentreY() - 30.0f, 70.0f, 16.0f), juce::Justification::centredLeft);
            }
        }

        // Status overlays
        const auto status = learnStatus ? learnStatus() : LearnStatus {};
        g.setFont (Theme::font (13.0f, true));
        auto banner = getLocalBounds().toFloat().withTrimmedLeft (12.0f).withHeight (30.0f);
        if (! frame.sidechainConnected)
        {
            g.setColour (Theme::sidechain);
            g.drawText ("No sidechain: pick a source in the plugin's Side Chain menu",
                        banner, juce::Justification::centredLeft);
        }
        else if (status.learning)
        {
            g.setColour (Theme::accent);
            g.drawText ("Learning " + juce::String (juce::roundToInt (status.progress * 100.0f)) + "%: keep the song playing",
                        banner, juce::Justification::centredLeft);
        }

        // Legend
        g.setFont (Theme::font (11.0f));
        auto legend = getLocalBounds().toFloat().withHeight (30.0f).withTrimmedRight (34.0f).removeFromRight (280.0f);
        for (auto [name, colour] : { std::pair { "reduction", Theme::accent }, { "sidechain", Theme::sidechain }, { "track", Theme::mainSignal } })
        {
            auto item = legend.removeFromRight (90.0f);
            g.setColour (colour);
            g.fillRoundedRectangle (item.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 4.0f), 2.0f);
            g.setColour (Theme::textDim);
            g.drawText (name, item.withTrimmedLeft (5.0f), juce::Justification::centredLeft);
        }
    }

    //==========================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int hit = crossoverAt (e.position.x);
        if (hit != hoverCrossover)
        {
            hoverCrossover = hit;
            setMouseCursor (hit >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override { hoverCrossover = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragCrossover = crossoverAt (e.position.x);
        if (dragCrossover >= 0)
            if (auto* p = state.getParameter (ParamIDs::crossover (dragCrossover)))
                p->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragCrossover < 0)
            return;
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (ParamIDs::crossover (dragCrossover)));
        p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().snapToLegalValue (hzForX (e.position.x))));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragCrossover >= 0)
            if (auto* p = state.getParameter (ParamIDs::crossover (dragCrossover)))
                p->endChangeGesture();
        dragCrossover = -1;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int hit = crossoverAt (e.position.x);
        if (hit < 0)
            return;
        auto* p = state.getParameter (ParamIDs::crossover (hit));
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
        repaint();
    }

private:
    void timerCallback() override
    {
        AnalysisFeed::Frame newFrame;
        if (feed.read (newFrame))
        {
            frame = newFrame;
            // Spectra: rise at once, fall smoothly (easier to read)
            for (size_t k = 0; k < smoothedSc.size(); ++k)
            {
                smoothedSc[k] = juce::jmax (frame.sidechainDb[k], smoothedSc[k] - 1.5f);
                smoothedMain[k] = juce::jmax (frame.mainDb[k], smoothedMain[k] - 1.5f);
            }
        }
        repaint();
    }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft (10.0f).withTrimmedRight (32.0f)
                                         .withTrimmedTop (30.0f).withTrimmedBottom (20.0f);
    }

    float xFor (float hz) const
    {
        const auto p = plotArea();
        return p.getX() + p.getWidth() * std::log (hz / LogBands::minHz) / std::log (LogBands::maxHz / LogBands::minHz);
    }

    float hzForX (float x) const
    {
        const auto p = plotArea();
        return LogBands::minHz * std::pow (LogBands::maxHz / LogBands::minHz, juce::jlimit (0.0f, 1.0f, (x - p.getX()) / p.getWidth()));
    }

    float yForSpectrum (float db) const
    {
        const auto p = plotArea();
        return p.getBottom() - p.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f);
    }

    /** Reduction hangs from the top: 0 dB at the top edge, 24 dB at 70 % down. */
    float yForReduction (float db) const
    {
        const auto p = plotArea();
        return p.getY() + p.getHeight() * 0.7f * juce::jlimit (0.0f, 1.0f, db / 24.0f);
    }

    template <typename YFn>
    juce::Path curvePath (const Curve& c, YFn yFor) const
    {
        juce::Path p;
        for (int k = 0; k < LogBands::numBands; ++k)
        {
            const juce::Point<float> pt { xFor (LogBands::centreHz (k)), yFor (c[(size_t) k]) };
            if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        return p;
    }

    std::array<float, 3> crossovers() const
    {
        std::array<float, 3> x {};
        float lowest = 20.0f;
        for (int i = 0; i < 3; ++i)
        {
            x[(size_t) i] = juce::jmax (state.getRawParameterValue (ParamIDs::crossover (i))->load(), lowest * 1.26f);
            lowest = x[(size_t) i];
        }
        return x;
    }

    std::array<float, 4> bandAmounts() const
    {
        std::array<float, 4> a {};
        for (int b = 0; b < 4; ++b)
            a[(size_t) b] = state.getRawParameterValue (ParamIDs::bandAmount (b))->load();
        return a;
    }

    int crossoverAt (float x) const
    {
        const auto xovers = crossovers();
        for (int i = 0; i < 3; ++i)
            if (std::abs (xFor (xovers[(size_t) i]) - x) < 6.0f)
                return i;
        return -1;
    }

    APVTS& state;
    AnalysisFeed& feed;
    std::function<LearnStatus()> learnStatus;
    AnalysisFeed::Frame frame;
    Curve smoothedSc {}, smoothedMain {};
    int hoverCrossover = -1, dragCrossover = -1;
};

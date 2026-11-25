#pragma once

#include "BandSelection.h"
#include "Theme.h"
#include "../Core/AnalysisFeed.h"
#include "../Presets/GlobalSettings.h"

/**
    The big graph: what Smooth is doing right now, and where you tell it to
    work harder or softer.

      - light area / dark area: the dark fill is pushed down wherever
        frequencies are being reduced (scale on the right edge, in dB)
      - white line: the depth curve (sum of all enabled bands)
      - coloured dots: the bands. The selected band shows pink range markers.

    Mouse:
      double-click empty space   add a bell band there
      drag a dot                 move it (frequency / sens); drags every selected dot
      shift/cmd-click            add to / remove from the selection
      drag empty space           rubber-band select
      mouse wheel over a dot     change width
      drag a range marker        change width of the selected band
      double-click a dot         enable / bypass it
      right-click                band type, listen, focus, delete (or add a band)
      Delete / Backspace         delete the selected bands
*/
class ReductionGraph : public juce::Component,
                       private juce::Timer
{
public:
    using BP = ParamIDs::BandParam;
    using HintFn = std::function<void (const juce::String& name, const juce::String& value, const juce::String& help)>;

    ReductionGraph (BandSelection& sel, AnalysisFeed& feed, std::atomic<int>& listenBandRef,
                    std::atomic<bool>& listenSoloRef, GlobalSettings& gs)
        : bands (sel), analysis (feed), listenBand (listenBandRef), listenSolo (listenSoloRef), settings (gs)
    {
        setWantsKeyboardFocus (true);
        shownReduction.fill (0.0f);
        startTimerHz (30);
    }

    /** The graph reports what's under the mouse here (to the hint bar). */
    HintFn onHint;

    //==========================================================================
    // Coordinates

    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat(); }
    float zeroY() const              { return plotArea().getY() + plotArea().getHeight() * 0.47f; }
    float curvePxPerDb() const       { return (zeroY() - plotArea().getY() - 14.0f) / 18.0f; }
    float reductionPxPerDb() const   { return (plotArea().getBottom() - zeroY()) / 16.5f; }

    float freqToX (float hz) const
    {
        const auto a = plotArea();
        return a.getX() + a.getWidth() * std::log (juce::jmax (hz, 1.0f) / Spectral::minHz) / std::log (Spectral::maxHz / Spectral::minHz);
    }

    float xToFreq (float x) const
    {
        const auto a = plotArea();
        return Spectral::minHz * std::pow (Spectral::maxHz / Spectral::minHz, (x - a.getX()) / a.getWidth());
    }

    float curveDbToY (float db) const { return zeroY() - db * curvePxPerDb(); }
    float yToCurveDb (float y) const  { return (zeroY() - y) / curvePxPerDb(); }

    juce::Point<float> nodePosition (const DepthCurve::Band& b) const
    {
        return { freqToX (b.freq), BandSelection::usesSens (b.type) ? curveDbToY (b.sens) : zeroY() };
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const auto area = plotArea();
        const auto all = bands.readAll();
        const float z = zeroY();

        // Light background
        g.setGradientFill (juce::ColourGradient (Theme::graphTop, 0.0f, area.getY(), Theme::graphMiddle, 0.0f, z, false));
        g.fillRect (area);

        // Grid
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        for (float f : { 50.0f, 100.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f })
            g.drawVerticalLine (juce::roundToInt (freqToX (f)), area.getY(), area.getBottom());
        for (int db = -15; db <= 18; db += 3)
        {
            const float y = db <= 0 ? z - (float) db * reductionPxPerDb() : curveDbToY ((float) db);
            g.drawHorizontalLine (juce::roundToInt (y), area.getX(), area.getRight());
        }

        // Selected band range
        const int primary = bands.getPrimary();
        if (primary >= 0 && all[(size_t) primary].active)
            paintRange (g, all[(size_t) primary]);

        // Dark reduction area: top edge = 0 dB line pushed down by the reduction
        {
            juce::Path dark;
            const int n = AnalysisFeed::numPoints;
            dark.startNewSubPath (area.getX(), area.getBottom());
            for (int i = 0; i < n; ++i)
            {
                const float x = freqToX (AnalysisFeed::pointFrequency (i));
                dark.lineTo (x, juce::jmin (area.getBottom(), z + shownReduction[(size_t) i] * reductionPxPerDb()));
            }
            dark.lineTo (area.getRight(), area.getBottom());
            dark.closeSubPath();
            g.setGradientFill (juce::ColourGradient (Theme::graphDark, 0.0f, z, Theme::graphDarkLow, 0.0f, area.getBottom(), false));
            g.fillPath (dark);
        }

        // Depth curve
        {
            juce::Path curve;
            for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
            {
                const float y = juce::jlimit (area.getY() - 4.0f, area.getBottom() + 4.0f,
                                              curveDbToY (DepthCurve::totalDb (all, xToFreq (x))));
                if (x <= area.getX()) curve.startNewSubPath (x, y);
                else                  curve.lineTo (x, y);
            }
            g.setColour (Theme::curve);
            g.strokePath (curve, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Axis labels
        g.setFont (Theme::font (17.0f));
        g.setColour (Theme::text.withAlpha (0.9f));
        for (auto [f, text] : { std::pair { 100.0f, "100" }, { 250.0f, "250" }, { 500.0f, "500" }, { 1000.0f, "1k" },
                                { 2000.0f, "2k" }, { 4000.0f, "4k" }, { 8000.0f, "8k" }, { 16000.0f, "16k" } })
            g.drawText (text, juce::Rectangle<float> (60.0f, 22.0f).withCentre ({ juce::jmin (freqToX (f), area.getRight() - 24.0f), area.getBottom() - 18.0f }),
                        juce::Justification::centred);
        for (int db = -3; db >= -15; db -= 3)
            g.drawText (juce::String (db), juce::Rectangle<float> (area.getRight() - 46.0f, z - (float) db * reductionPxPerDb() - 11.0f, 40.0f, 22.0f),
                        juce::Justification::centredRight);

        // Nodes
        const int listening = listenBand.load();
        for (int i = 0; i < ParamIDs::numBands; ++i)
        {
            const auto& b = all[(size_t) i];
            if (! b.active)
                continue;
            const auto p = nodePosition (b);
            const float r = nodeRadius;
            if (bands.isSelected (i))
            {
                g.setColour (juce::Colours::white.withAlpha (0.35f));
                g.fillEllipse (juce::Rectangle<float> (r * 3.2f, r * 3.2f).withCentre (p));
            }
            if (i == listening)
            {
                g.setColour (Theme::pink);
                g.drawEllipse (juce::Rectangle<float> (r * 4.0f, r * 4.0f).withCentre (p), 2.0f);
            }
            auto colour = bands.getPrimary() == i ? Theme::pink : Theme::bandColour (i);
            if (! b.enabled)
                colour = colour.withAlpha (0.35f);
            g.setColour (colour);
            g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (p));
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (p), 1.2f);
        }

        // Rubber band
        if (! rubberBand.isEmpty())
        {
            g.setColour (Theme::pink.withAlpha (0.15f));
            g.fillRect (rubberBand);
            g.setColour (Theme::pink.withAlpha (0.7f));
            g.drawRect (rubberBand, 1.0f);
        }

        // Frequency readout at the mouse
        if (mouseInside && settings.getBool (GlobalSettings::showReadout, true) && dragMode == DragMode::none)
        {
            const float hz = xToFreq (mousePos.x);
            const auto text = formatHz (hz) + "   " + juce::String (yToCurveDb (mousePos.y), 1) + " dB";
            g.setFont (Theme::font (14.0f));
            auto box = juce::Rectangle<float> (130.0f, 22.0f).withPosition (mousePos.translated (14.0f, 10.0f));
            box = box.constrainedWithin (area.reduced (4.0f));
            g.setColour (Theme::valueBox.withAlpha (0.85f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (Theme::text);
            g.drawText (text, box, juce::Justification::centred);
        }
    }

    static juce::String formatHz (float hz)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (hz)) + " Hz";
    }

    //==========================================================================
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto pos = e.position;
        const int node = nodeAt (pos);
        const int handle = rangeHandleAt (pos);

        if (e.mods.isPopupMenu())
        {
            if (node >= 0)
            {
                if (! bands.isSelected (node))
                    bands.selectOnly (node);
                showNodeMenu (node);
            }
            else
                showAddMenu (pos);
            return;
        }

        if (handle != 0 && bands.getPrimary() >= 0)
        {
            dragMode = DragMode::width;
            bands.begin (bands.getPrimary(), BP::width);
            return;
        }

        if (node >= 0)
        {
            if (e.mods.isShiftDown() || e.mods.isCommandDown())
                bands.toggle (node);
            else if (! bands.isSelected (node))
                bands.selectOnly (node);
            else
                bands.setSelection (withPrimaryLast (bands.getSelected(), node));

            if (! bands.isSelected (node))
                return;

            dragMode = DragMode::nodes;
            dragStart = pos;
            dragged.clearQuick();
            for (int b : bands.getSelected())
            {
                dragged.add ({ b, bands.get (b, BP::freq), bands.get (b, BP::sens) });
                bands.begin (b, BP::freq);
                bands.begin (b, BP::sens);
            }
            if (settings.getBool (GlobalSettings::autoListen, false))
            {
                autoListening = true;
                listenBand.store (node);
            }
            return;
        }

        // Empty space: start a rubber-band selection
        dragMode = DragMode::rubberBand;
        dragStart = pos;
        selectionBeforeRubberBand = (e.mods.isShiftDown() || e.mods.isCommandDown()) ? bands.getSelected() : juce::Array<int>();
        if (selectionBeforeRubberBand.isEmpty())
            bands.selectOnly (-1);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        mousePos = e.position;
        if (dragMode == DragMode::nodes)
        {
            const float pxPerOctave = (float) getWidth() / std::log2 (Spectral::maxHz / Spectral::minHz);
            const float fine = e.mods.isAltDown() ? 0.2f : 1.0f;   // alt/option = fine adjust
            const float octaves = (e.position.x - dragStart.x) / pxPerOctave * fine;
            const float db = (dragStart.y - e.position.y) / curvePxPerDb() * fine;
            for (const auto& d : dragged)
            {
                bands.setDuringGesture (d.band, BP::freq, juce::jlimit (Spectral::minHz, Spectral::maxHz, d.freq * std::exp2 (octaves)));
                if (BandSelection::usesSens (bands.read (d.band).type))
                    bands.setDuringGesture (d.band, BP::sens, juce::jlimit (-18.0f, 18.0f, d.sens + db));
            }
            reportBand (bands.getPrimary(), "freq");
            repaint();
        }
        else if (dragMode == DragMode::width)
        {
            const int b = bands.getPrimary();
            const float centre = bands.get (b, BP::freq);
            const float width = 2.0f * std::abs (std::log2 (xToFreq (e.position.x) / centre));
            bands.setDuringGesture (b, BP::width, juce::jlimit (0.1f, 6.0f, width));
            reportBand (b, "width");
            repaint();
        }
        else if (dragMode == DragMode::rubberBand)
        {
            rubberBand = juce::Rectangle<float> (dragStart, e.position);
            auto selection = selectionBeforeRubberBand;
            const auto all = bands.readAll();
            for (int i = 0; i < ParamIDs::numBands; ++i)
                if (all[(size_t) i].active && rubberBand.contains (nodePosition (all[(size_t) i])))
                    selection.addIfNotAlreadyThere (i);
            bands.setSelection (selection);
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragMode == DragMode::nodes)
            for (const auto& d : dragged)
            {
                bands.end (d.band, BP::freq);
                bands.end (d.band, BP::sens);
            }
        else if (dragMode == DragMode::width && bands.getPrimary() >= 0)
            bands.end (bands.getPrimary(), BP::width);

        if (autoListening)
        {
            autoListening = false;
            listenBand.store (-1);
        }
        dragMode = DragMode::none;
        rubberBand = {};
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int node = nodeAt (e.position);
        if (node >= 0)
        {
            bands.set (node, BP::enable, bands.get (node, BP::enable) > 0.5f ? 0.0f : 1.0f);
            return;
        }
        const int created = bands.create (xToFreq (e.position.x), juce::jlimit (-18.0f, 18.0f, yToCurveDb (e.position.y)));
        if (created >= 0)
            bands.selectOnly (created);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int node = nodeAt (e.position);
        juce::Array<int> targets = node >= 0 && ! bands.isSelected (node) ? juce::Array<int> { node } : bands.getSelected();
        for (int b : targets)
        {
            const float w = bands.get (b, BP::width) * std::exp2 (-wheel.deltaY * 1.5f);
            bands.set (b, BP::width, juce::jlimit (0.1f, 6.0f, w));
        }
        if (! targets.isEmpty())
            reportBand (targets.getLast(), "width");
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        mousePos = e.position;
        mouseInside = true;
        const int node = nodeAt (e.position);
        if (node >= 0)
            reportBand (node, "freq");
        else if (rangeHandleAt (e.position) != 0)
            reportBand (bands.getPrimary(), "width");
        else if (onHint)
            onHint ("graph", formatHz (xToFreq (e.position.x)),
                    "double-click to add a band, drag to select, right-click for options");
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override { mouseInside = false; repaint(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        {
            for (int b : juce::Array<int> (bands.getSelected()))
                bands.remove (b);
            return true;
        }
        if (key == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0))
        {
            juce::Array<int> all;
            for (int i = 0; i < ParamIDs::numBands; ++i)
                if (bands.get (i, BP::active) > 0.5f)
                    all.add (i);
            bands.setSelection (all);
            return true;
        }
        return false;
    }

private:
    enum class DragMode { none, nodes, width, rubberBand };
    struct Dragged { int band; float freq, sens; };
    static constexpr float nodeRadius = 11.0f;

    void timerCallback() override
    {
        AnalysisFeed::Frame frame;
        if (analysis.read (frame))
        {
            latest = frame;
            staleFrames = 0;
        }
        else if (++staleFrames > 15)   // no audio for half a second: let the display fall back
        {
            latest.reductionDb.fill (0.0f);
        }

        // Gentle visual smoothing so the display doesn't flicker
        bool changed = false;
        for (size_t i = 0; i < shownReduction.size(); ++i)
        {
            const float target = latest.reductionDb[i];
            const float next = shownReduction[i] + 0.45f * (target - shownReduction[i]);
            changed = changed || std::abs (next - shownReduction[i]) > 0.01f;
            shownReduction[i] = next;
        }
        bands.validate();
        if (changed || ++idleFrames % 6 == 0)
            repaint();
    }

    void paintRange (juce::Graphics& g, const DepthCurve::Band& b)
    {
        const auto area = plotArea();
        const auto [lo, hi] = DepthCurve::bandEdges (b);
        const float x1 = freqToX (lo), x2 = freqToX (hi);
        g.setColour (Theme::pink.withAlpha (0.08f));
        g.fillRect (juce::Rectangle<float> (x1, area.getY(), x2 - x1, area.getHeight()));
        g.setColour (Theme::pinkLine);
        g.fillRect (juce::Rectangle<float> (x1 - 1.0f, area.getY() + 30.0f, 2.0f, area.getHeight() - 30.0f));
        g.fillRect (juce::Rectangle<float> (x2 - 1.0f, area.getY() + 30.0f, 2.0f, area.getHeight() - 30.0f));
        for (float x : { x1, x2 })
        {
            juce::Path arrows;
            const float y = area.getY() + 22.0f;
            arrows.addTriangle (x - 3.0f, y - 6.0f, x - 3.0f, y + 6.0f, x - 12.0f, y);
            arrows.addTriangle (x + 3.0f, y - 6.0f, x + 3.0f, y + 6.0f, x + 12.0f, y);
            g.fillPath (arrows);
        }
    }

    int nodeAt (juce::Point<float> pos) const
    {
        const auto all = bands.readAll();
        for (int i = ParamIDs::numBands; --i >= 0;)   // top-most first
            if (all[(size_t) i].active && nodePosition (all[(size_t) i]).getDistanceFrom (pos) <= nodeRadius + 4.0f)
                return i;
        return -1;
    }

    /** -1 / +1 if pos is on the selected band's left / right range handle. */
    int rangeHandleAt (juce::Point<float> pos) const
    {
        const int b = bands.getPrimary();
        if (b < 0 || pos.y > plotArea().getY() + 40.0f)
            return 0;
        const auto [lo, hi] = DepthCurve::bandEdges (bands.read (b));
        if (std::abs (pos.x - freqToX (lo)) < 14.0f) return -1;
        if (std::abs (pos.x - freqToX (hi)) < 14.0f) return 1;
        return 0;
    }

    static juce::Array<int> withPrimaryLast (juce::Array<int> selection, int primary)
    {
        selection.removeFirstMatchingValue (primary);
        selection.add (primary);
        return selection;
    }

    void reportBand (int b, const juce::String& what)
    {
        if (b < 0 || ! onHint)
            return;
        const auto band = bands.read (b);
        const auto type = BandSelection::typeName (band.type);
        if (what == "width")
            onHint (type + " width", bands.param (b, BP::width).getCurrentValueAsText() + " oct",
                    "drag the range markers or use the mouse wheel to change the width");
        else
            onHint (type + " freq", bands.param (b, BP::freq).getCurrentValueAsText() + " Hz",
                    "adjust " + type + " band frequency, width and sensitivity");
    }

    void showNodeMenu (int node)
    {
        juce::PopupMenu menu, types, listen, focus;
        const auto band = bands.read (node);
        const auto targets = bands.getSelected();

        for (int t = 0; t < DepthCurve::numBandTypes; ++t)
            types.addItem (ParameterLayout::bandTypeNames[t], true, (int) band.type == t, [this, targets, t]
            {
                for (int b : targets)
                    bands.set (b, BP::type, (float) t);
            });

        const bool isListening = listenBand.load() == node;
        listen.addItem ("Delta (what's removed)", true, isListening && ! listenSolo.load(), [this, node] { listenSolo = false; listenBand = node; });
        listen.addItem ("Solo (this range)", true, isListening && listenSolo.load(), [this, node] { listenSolo = true; listenBand = node; });
        listen.addItem ("Off", true, ! isListening, [this] { listenBand = -1; });

        for (auto [value, text] : { std::pair { -1.0f, "L / Mid only" }, { -0.5f, "Towards L / Mid" }, { 0.0f, "Both (centre)" },
                                    { 0.5f, "Towards R / Side" }, { 1.0f, "R / Side only" } })
            focus.addItem (text, true, std::abs (band.focus - value) < 0.01f, [this, targets, value]
            {
                for (int b : targets)
                    bands.set (b, BP::focus, value);
            });

        menu.addSectionHeader ("Band " + juce::String (node + 1) + (targets.size() > 1 ? " (+" + juce::String (targets.size() - 1) + " selected)" : ""));
        menu.addSubMenu ("Type", types);
        menu.addItem (band.enabled ? "Bypass" : "Enable", [this, targets, on = ! band.enabled]
        {
            for (int b : targets)
                bands.set (b, BP::enable, on ? 1.0f : 0.0f);
        });
        menu.addSubMenu ("Listen", listen);
        menu.addSubMenu ("Stereo focus", focus);
        menu.addSeparator();
        menu.addItem ("Delete", [this, targets]
        {
            for (int b : targets)
                bands.remove (b);
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    void showAddMenu (juce::Point<float> pos)
    {
        juce::PopupMenu menu;
        const float hz = xToFreq (pos.x), db = juce::jlimit (-18.0f, 18.0f, yToCurveDb (pos.y));
        menu.addSectionHeader ("Add band at " + formatHz (hz));
        for (int t = 0; t < DepthCurve::numBandTypes; ++t)
            menu.addItem (ParameterLayout::bandTypeNames[t], [this, hz, db, t]
            {
                const int created = bands.create (hz, BandSelection::usesSens ((DepthCurve::BandType) t) ? db : 0.0f,
                                                  (DepthCurve::BandType) t);
                if (created >= 0)
                    bands.selectOnly (created);
            });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    BandSelection& bands;
    AnalysisFeed& analysis;
    std::atomic<int>& listenBand;
    std::atomic<bool>& listenSolo;
    GlobalSettings& settings;

    AnalysisFeed::Frame latest;
    std::array<float, AnalysisFeed::numPoints> shownReduction {};
    int idleFrames = 0, staleFrames = 0;

    DragMode dragMode = DragMode::none;
    juce::Point<float> dragStart, mousePos;
    juce::Array<Dragged> dragged;
    juce::Array<int> selectionBeforeRubberBand;
    juce::Rectangle<float> rubberBand;
    bool mouseInside = false, autoListening = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReductionGraph)
};

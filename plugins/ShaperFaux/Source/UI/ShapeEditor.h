#pragma once

#include "Theme.h"
#include "../Shapers/Shaper.h"

/**
    The big interactive graph where you draw a Shaper's modulation curve.

    Mouse controls:
      - Click on empty space ........ add a point (and keep dragging it)
      - Drag a point ................ move it (snaps to the grid if enabled;
                                      hold Alt/Option to drag freely)
      - Double-click a point ........ delete it
      - Drag a small hollow handle .. bend that segment into a curve
      - Right-click a point ......... choose the segment type (Linear, Curve,
                                      Step, Smooth) or delete

    The editor works on its own copy of the shape and sends every change to
    the Shaper with setShape(), which hands it safely to the audio thread.
    A timer redraws the playhead and picks up shape changes from presets.
*/
class ShapeEditor : public juce::Component,
                    private juce::Timer
{
public:
    ShapeEditor() { startTimerHz (30); }

    void setShaper (Shaper* newShaper, juce::Colour newAccent)
    {
        shaper = newShaper;
        accent = newAccent;
        if (shaper != nullptr)
            shape = shaper->getShape();
        dragging = Drag::none;
        repaint();
    }

    /** Number of vertical grid lines per cycle (0 = no snapping). */
    void setGridDivisions (int divisions)
    {
        gridDivisions = divisions;
        repaint();
    }

    /** Replace the whole shape (from the shape menu, paste, load...). */
    void replaceShape (const ModShape& newShape)
    {
        shape = newShape;
        commit();
    }

    const ModShape& getShape() const noexcept { return shape; }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const auto area = plotArea();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

        drawGrid (g, area);
        drawCurve (g, area);
        drawPoints (g, area);
        drawPlayhead (g, area);
    }

    //==========================================================================
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (shaper == nullptr)
            return;

        const auto pos = e.position;
        const int pointIndex = findPoint (pos);
        const int handleIndex = pointIndex < 0 ? findHandle (pos) : -1;

        if (e.mods.isPopupMenu())
        {
            if (pointIndex >= 0)
                showPointMenu (pointIndex);
            return;
        }

        if (pointIndex >= 0)
        {
            dragging = Drag::point;
            dragIndex = pointIndex;
        }
        else if (handleIndex >= 0)
        {
            dragging = Drag::tension;
            dragIndex = handleIndex;
            tensionAtStart = shape.getPoints()[(size_t) handleIndex].tension;
            if (shape.getPoints()[(size_t) handleIndex].type != ModShape::CurveType::curve)
            {
                shape.setCurveType (handleIndex, ModShape::CurveType::curve);
                tensionAtStart = 0.0f;
            }
        }
        else
        {
            const auto v = toValue (pos, ! e.mods.isAltDown());
            dragIndex = shape.addPoint ({ v.x, v.y });
            dragging = Drag::point;
            commit();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (shaper == nullptr || dragging == Drag::none)
            return;

        if (dragging == Drag::point)
        {
            const auto v = toValue (e.position, ! e.mods.isAltDown());
            shape.movePoint (dragIndex, v.x, v.y);
        }
        else if (dragging == Drag::tension)
        {
            // Dragging up/down bends the segment. Which way is "up" depends on
            // whether the segment rises or falls, so flip for falling segments.
            const auto& pts = shape.getPoints();
            const bool rising = pts[(size_t) dragIndex + 1].y >= pts[(size_t) dragIndex].y;
            const float delta = (float) e.getDistanceFromDragStartY() / 120.0f;
            shape.setTension (dragIndex, tensionAtStart + (rising ? delta : -delta));
        }
        commit();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = Drag::none; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int index = findPoint (e.position);
        if (index >= 0)
        {
            shape.removePoint (index);
            dragging = Drag::none;
            commit();
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int newHover = findPoint (e.position);
        if (newHover != hoverIndex)
        {
            hoverIndex = newHover;
            repaint();
        }
        setMouseCursor (newHover >= 0 || findHandle (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor
                                                                       : juce::MouseCursor::CrosshairCursor);
    }

private:
    enum class Drag { none, point, tension };

    //==========================================================================
    // Coordinate conversion between shape space (0..1) and pixels.

    juce::Rectangle<float> plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 10.0f); }

    juce::Point<float> toScreen (float x, float y) const
    {
        const auto a = plotArea();
        return { a.getX() + x * a.getWidth(), a.getBottom() - y * a.getHeight() };
    }

    juce::Point<float> toValue (juce::Point<float> screen, bool snap) const
    {
        const auto a = plotArea();
        float x = juce::jlimit (0.0f, 1.0f, (screen.x - a.getX()) / a.getWidth());
        float y = juce::jlimit (0.0f, 1.0f, (a.getBottom() - screen.y) / a.getHeight());

        if (snap && gridDivisions > 0)
        {
            x = std::round (x * (float) gridDivisions) / (float) gridDivisions;
            y = std::round (y * 8.0f) / 8.0f;   // eighths vertically
        }
        return { x, y };
    }

    /** Index of the point under the mouse, or -1. */
    int findPoint (juce::Point<float> screen) const
    {
        const auto& pts = shape.getPoints();
        for (int i = (int) pts.size() - 1; i >= 0; --i)
            if (toScreen (pts[(size_t) i].x, pts[(size_t) i].y).getDistanceFrom (screen) < 8.0f)
                return i;
        return -1;
    }

    /** Tension handles sit halfway along Linear/Curve segments. */
    juce::Point<float> handlePosition (int segment) const
    {
        const auto& a = shape.getPoints()[(size_t) segment];
        const auto& b = shape.getPoints()[(size_t) segment + 1];
        const float midX = (a.x + b.x) * 0.5f;
        return toScreen (midX, shape.evaluate (midX));
    }

    bool hasHandle (int segment) const
    {
        const auto& pts = shape.getPoints();
        const auto& a = pts[(size_t) segment];
        const auto& b = pts[(size_t) segment + 1];
        const bool bendable = a.type == ModShape::CurveType::linear || a.type == ModShape::CurveType::curve;
        return bendable && (b.x - a.x) > 0.02f && std::abs (b.y - a.y) > 0.02f;
    }

    int findHandle (juce::Point<float> screen) const
    {
        for (int i = 0; i < shape.size() - 1; ++i)
            if (hasHandle (i) && handlePosition (i).getDistanceFrom (screen) < 7.0f)
                return i;
        return -1;
    }

    //==========================================================================
    void showPointMenu (int index)
    {
        using CT = ModShape::CurveType;
        const auto current = shape.getPoints()[(size_t) index].type;

        juce::PopupMenu menu;
        menu.addSectionHeader ("Segment after this point");
        auto addType = [&] (const char* name, CT type)
        {
            menu.addItem (name, true, current == type, [this, index, type]
            {
                shape.setCurveType (index, type);
                commit();
            });
        };
        addType ("Linear", CT::linear);
        addType ("Curve", CT::curve);
        addType ("Step (hold)", CT::step);
        addType ("Smooth (S-curve)", CT::smooth);
        menu.addSeparator();
        menu.addItem ("Delete point", index > 0 && index < shape.size() - 1, false, [this, index]
        {
            shape.removePoint (index);
            commit();
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
    }

    /** Sends the edited shape to the Shaper (and so to the audio thread). */
    void commit()
    {
        if (shaper != nullptr)
            shaper->setShape (shape);
        repaint();
    }

    void timerCallback() override
    {
        // Pick up shape changes made elsewhere (preset load, undo, ...)
        if (shaper != nullptr && dragging == Drag::none && shaper->getShape() != shape)
            shape = shaper->getShape();
        repaint();
    }

    //==========================================================================
    void drawGrid (juce::Graphics& g, juce::Rectangle<float> a) const
    {
        const int columns = gridDivisions > 0 ? gridDivisions : 4;
        for (int i = 0; i <= columns; ++i)
        {
            const float x = a.getX() + a.getWidth() * (float) i / (float) columns;
            const bool beat = (i % juce::jmax (1, columns / 4)) == 0;
            g.setColour (Theme::outline.withAlpha (beat ? 0.9f : 0.4f));
            g.drawVerticalLine (juce::roundToInt (x), a.getY(), a.getBottom());
        }
        for (int i = 0; i <= 4; ++i)
        {
            const float y = a.getY() + a.getHeight() * (float) i / 4.0f;
            g.setColour (Theme::outline.withAlpha (i == 2 ? 0.8f : 0.4f));
            g.drawHorizontalLine (juce::roundToInt (y), a.getX(), a.getRight());
        }

        // TimeShaper: the diagonal is "normal playback", so show it as a guide.
        if (shaper != nullptr && shaper->getType() == ShaperType::time)
        {
            const float dashes[] = { 4.0f, 4.0f };
            g.setColour (Theme::textDim.withAlpha (0.6f));
            g.drawDashedLine ({ a.getBottomLeft(), a.getTopRight() }, dashes, 2, 1.0f);
        }
    }

    void drawCurve (juce::Graphics& g, juce::Rectangle<float> a) const
    {
        juce::Path line;
        const int steps = juce::jmax (64, (int) a.getWidth());
        for (int i = 0; i <= steps; ++i)
        {
            const float x = (float) i / (float) steps;
            const auto p = toScreen (x, shape.evaluate (x));
            if (i == 0) line.startNewSubPath (p);
            else        line.lineTo (p);
        }

        juce::Path fill (line);
        fill.lineTo (a.getBottomRight());
        fill.lineTo (a.getBottomLeft());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), a.getX(), a.getY(),
                                                 accent.withAlpha (0.02f), a.getX(), a.getBottom(), false));
        g.fillPath (fill);

        g.setColour (accent);
        g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawPoints (juce::Graphics& g, juce::Rectangle<float>) const
    {
        for (int i = 0; i < shape.size() - 1; ++i)
        {
            if (! hasHandle (i))
                continue;
            const auto h = handlePosition (i);
            g.setColour (accent.withAlpha (0.8f));
            g.drawEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (h), 1.2f);
        }

        const auto& pts = shape.getPoints();
        for (int i = 0; i < (int) pts.size(); ++i)
        {
            const auto p = toScreen (pts[(size_t) i].x, pts[(size_t) i].y);
            const bool hot = i == hoverIndex || (dragging == Drag::point && i == dragIndex);
            const float size = hot ? 12.0f : 9.0f;
            g.setColour (Theme::background);
            g.fillEllipse (juce::Rectangle<float> (size + 3.0f, size + 3.0f).withCentre (p));
            g.setColour (hot ? Theme::text : accent);
            g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (p));
        }
    }

    void drawPlayhead (juce::Graphics& g, juce::Rectangle<float> a) const
    {
        if (shaper == nullptr || ! shaper->isEnabled())
            return;

        const float phase = shaper->getDisplayPhase();
        const float value = shaper->getDisplayValue();
        const float x = a.getX() + phase * a.getWidth();
        g.setColour (Theme::text.withAlpha (0.35f));
        g.drawVerticalLine (juce::roundToInt (x), a.getY(), a.getBottom());
        g.setColour (Theme::text);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (toScreen (phase, value)));
    }

    //==========================================================================
    Shaper* shaper = nullptr;
    ModShape shape;
    juce::Colour accent { 0xff4fc3f7 };
    int gridDivisions = 16;

    Drag dragging = Drag::none;
    int dragIndex = -1, hoverIndex = -1;
    float tensionAtStart = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShapeEditor)
};

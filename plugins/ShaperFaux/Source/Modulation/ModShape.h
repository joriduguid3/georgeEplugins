#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <vector>

/**
    A user-drawable modulation shape: the heart of every Shaper.

    A shape is a list of points across one cycle (x = 0 .. 1, the phase) with
    values y = 0 .. 1. Each point also says how to travel to the NEXT point:

      - Linear : straight line
      - Curve  : bent line. tension < 0 bows one way, > 0 the other
      - Step   : hold this point's value until the next point (square-ish)
      - Smooth : S-shaped cosine ease in/out

    The first point always sits at x = 0 and the last at x = 1.

    Evaluating the exact curve is fine for the UI, but on the audio thread we
    use a pre-computed lookup table (see bake()), so reading the shape costs
    the same no matter how many points it has.
*/
class ModShape
{
public:
    enum class CurveType { linear = 0, curve, step, smooth };

    struct Point
    {
        float x = 0.0f;           // phase, 0..1
        float y = 0.0f;           // value, 0..1
        CurveType type = CurveType::linear;
        float tension = 0.0f;     // -1..1, used by CurveType::curve

        bool operator== (const Point& o) const
        {
            return juce::exactlyEqual (x, o.x) && juce::exactlyEqual (y, o.y)
                && type == o.type && juce::exactlyEqual (tension, o.tension);
        }
    };

    static constexpr int tableSize = 1024;
    using Table = std::array<float, tableSize + 1>;  // +1 guard point for interpolation

    //==========================================================================
    ModShape() { *this = sine(); }
    explicit ModShape (std::vector<Point> pts) : points (std::move (pts)) { sanitise(); }

    const std::vector<Point>& getPoints() const noexcept { return points; }
    int size() const noexcept { return (int) points.size(); }

    bool operator== (const ModShape& other) const { return points == other.points; }
    bool operator!= (const ModShape& other) const { return ! (*this == other); }

    //==========================================================================
    // Editing (used by the shape editor UI)

    /** Inserts a point, keeping points sorted by x. Returns its index. */
    int addPoint (Point p)
    {
        p.x = juce::jlimit (0.0f, 1.0f, p.x);
        p.y = juce::jlimit (0.0f, 1.0f, p.y);

        auto it = std::upper_bound (points.begin(), points.end(), p.x,
                                    [] (float x, const Point& q) { return x < q.x; });
        // Never insert before the fixed first point or after the fixed last point.
        if (it == points.begin()) ++it;
        if (it == points.end())   --it;
        it = points.insert (it, p);
        return (int) std::distance (points.begin(), it);
    }

    /** Removes a point. The first and last points can't be removed. */
    void removePoint (int index)
    {
        if (index > 0 && index < size() - 1)
            points.erase (points.begin() + index);
    }

    /** Moves a point, keeping it between its neighbours. */
    void movePoint (int index, float newX, float newY)
    {
        if (! juce::isPositiveAndBelow (index, size()))
            return;

        auto& p = points[(size_t) index];
        p.y = juce::jlimit (0.0f, 1.0f, newY);

        if (index == 0)                p.x = 0.0f;
        else if (index == size() - 1)  p.x = 1.0f;
        else p.x = juce::jlimit (points[(size_t) index - 1].x, points[(size_t) index + 1].x, newX);
    }

    void setCurveType (int index, CurveType t)
    {
        if (juce::isPositiveAndBelow (index, size()))
            points[(size_t) index].type = t;
    }

    void setTension (int index, float tension)
    {
        if (juce::isPositiveAndBelow (index, size()))
            points[(size_t) index].tension = juce::jlimit (-1.0f, 1.0f, tension);
    }

    //==========================================================================
    /** Exact value of the shape at phase x (0..1). */
    float evaluate (float x) const
    {
        x = juce::jlimit (0.0f, 1.0f, x);

        // Find the segment [a, b] containing x.
        auto it = std::upper_bound (points.begin(), points.end(), x,
                                    [] (float v, const Point& q) { return v < q.x; });
        if (it == points.begin()) return points.front().y;
        if (it == points.end())   return points.back().y;

        const auto& a = *(it - 1);
        const auto& b = *it;
        const float width = b.x - a.x;
        const float t = width > 0.0f ? (x - a.x) / width : 1.0f;
        return interpolate (a, b, t);
    }

    /** Pre-computes the shape into a table for fast audio-thread lookup. */
    void bake (Table& table) const
    {
        for (int i = 0; i <= tableSize; ++i)
            table[(size_t) i] = evaluate ((float) i / (float) tableSize);
    }

    /** Reads a baked table at phase 0..1 with linear interpolation. */
    static float lookup (const Table& table, float phase) noexcept
    {
        const float pos = juce::jlimit (0.0f, 1.0f, phase) * (float) tableSize;
        const int i = juce::jmin ((int) pos, tableSize - 1);
        const float frac = pos - (float) i;
        return table[(size_t) i] + frac * (table[(size_t) i + 1] - table[(size_t) i]);
    }

    //==========================================================================
    // Saving / loading. Shapes are stored inside the plugin state and presets.

    static inline const juce::Identifier shapeTag { "Shape" }, pointTag { "Point" },
                                         xId { "x" }, yId { "y" }, typeId { "type" }, tensionId { "tension" };

    juce::ValueTree toValueTree() const
    {
        juce::ValueTree tree (shapeTag);
        for (const auto& p : points)
        {
            juce::ValueTree pt (pointTag);
            pt.setProperty (xId, p.x, nullptr);
            pt.setProperty (yId, p.y, nullptr);
            pt.setProperty (typeId, (int) p.type, nullptr);
            pt.setProperty (tensionId, p.tension, nullptr);
            tree.appendChild (pt, nullptr);
        }
        return tree;
    }

    static ModShape fromValueTree (const juce::ValueTree& tree)
    {
        std::vector<Point> pts;
        for (const auto& pt : tree)
            if (pt.hasType (pointTag))
                pts.push_back ({ (float) pt[xId], (float) pt[yId],
                                 (CurveType) juce::jlimit (0, 3, (int) pt[typeId]),
                                 (float) pt[tensionId] });
        return ModShape (std::move (pts));
    }

    //==========================================================================
    // Factory shapes

    static ModShape sine()
    {
        // Two smooth segments give a cosine-shaped wave starting at the bottom.
        return ModShape ({ { 0.0f, 0.0f, CurveType::smooth }, { 0.5f, 1.0f, CurveType::smooth }, { 1.0f, 0.0f } });
    }

    static ModShape triangle()  { return ModShape ({ { 0.0f, 0.0f }, { 0.5f, 1.0f }, { 1.0f, 0.0f } }); }
    static ModShape rampUp()    { return ModShape ({ { 0.0f, 0.0f }, { 1.0f, 1.0f } }); }
    static ModShape rampDown()  { return ModShape ({ { 0.0f, 1.0f }, { 1.0f, 0.0f } }); }

    static ModShape square()
    {
        return ModShape ({ { 0.0f, 1.0f, CurveType::step }, { 0.5f, 0.0f, CurveType::step }, { 1.0f, 1.0f } });
    }

    /** Classic sidechain "pump": duck to silence, then curve back up. */
    static ModShape pump()
    {
        return ModShape ({ { 0.0f, 0.0f, CurveType::curve, -0.7f }, { 0.6f, 1.0f }, { 1.0f, 1.0f } });
    }

    /** A flat line. Useful as a starting point for drawing. */
    static ModShape flat (float value = 1.0f) { return ModShape ({ { 0.0f, value }, { 1.0f, value } }); }

private:
    std::vector<Point> points;

    static float interpolate (const Point& a, const Point& b, float t)
    {
        switch (a.type)
        {
            case CurveType::step:
                return t < 1.0f ? a.y : b.y;

            case CurveType::smooth:
            {
                const float s = 0.5f - 0.5f * std::cos (t * juce::MathConstants<float>::pi);
                return a.y + (b.y - a.y) * s;
            }

            case CurveType::curve:
            {
                // Map tension -1..1 to an exponent 1/8..8. tension 0 = linear.
                const float exponent = std::pow (8.0f, a.tension);
                return a.y + (b.y - a.y) * std::pow (t, exponent);
            }

            case CurveType::linear:
            default:
                return a.y + (b.y - a.y) * t;
        }
    }

    /** Makes sure the point list is valid: sorted, clamped, with fixed ends. */
    void sanitise()
    {
        for (auto& p : points)
        {
            p.x = juce::jlimit (0.0f, 1.0f, p.x);
            p.y = juce::jlimit (0.0f, 1.0f, p.y);
            p.tension = juce::jlimit (-1.0f, 1.0f, p.tension);
        }

        std::stable_sort (points.begin(), points.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });

        if (points.empty())
            points = { { 0.0f, 0.5f }, { 1.0f, 0.5f } };
        if (points.size() == 1)
            points.push_back ({ 1.0f, points.front().y });

        points.front().x = 0.0f;
        points.back().x = 1.0f;
    }
};

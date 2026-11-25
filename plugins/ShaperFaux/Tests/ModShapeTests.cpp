#include "Modulation/ModShape.h"

struct ModShapeTests : juce::UnitTest
{
    ModShapeTests() : juce::UnitTest ("ModShape", "ShaperFaux") {}

    void runTest() override
    {
        beginTest ("Linear segments interpolate");
        {
            ModShape s ({ { 0.0f, 0.0f }, { 1.0f, 1.0f } });
            expectWithinAbsoluteError (s.evaluate (0.25f), 0.25f, 1e-5f);
            expectWithinAbsoluteError (s.evaluate (0.75f), 0.75f, 1e-5f);
        }

        beginTest ("Step holds the value until the next point");
        {
            auto s = ModShape::square();
            expectEquals (s.evaluate (0.1f), 1.0f);
            expectEquals (s.evaluate (0.49f), 1.0f);
            expectEquals (s.evaluate (0.6f), 0.0f);
        }

        beginTest ("Smooth is symmetric around the midpoint");
        {
            ModShape s ({ { 0.0f, 0.0f, ModShape::CurveType::smooth }, { 1.0f, 1.0f } });
            expectWithinAbsoluteError (s.evaluate (0.5f), 0.5f, 1e-5f);
            expectLessThan (s.evaluate (0.1f), 0.1f);   // eases in
        }

        beginTest ("Curve tension bends the line");
        {
            ModShape bowed ({ { 0.0f, 0.0f, ModShape::CurveType::curve, 0.5f }, { 1.0f, 1.0f } });
            expectLessThan (bowed.evaluate (0.5f), 0.5f);
        }

        beginTest ("End points are fixed and cannot be removed");
        {
            auto s = ModShape::triangle();
            s.removePoint (0);
            s.removePoint (s.size() - 1);
            expectEquals (s.size(), 3);
            s.movePoint (0, 0.3f, 0.2f);
            expectEquals (s.getPoints().front().x, 0.0f);
        }

        beginTest ("Added points stay sorted");
        {
            auto s = ModShape::rampUp();
            s.addPoint ({ 0.7f, 0.1f });
            s.addPoint ({ 0.2f, 0.9f });
            for (int i = 1; i < s.size(); ++i)
                expect (s.getPoints()[(size_t) i - 1].x <= s.getPoints()[(size_t) i].x);
        }

        beginTest ("Baked table matches exact evaluation");
        {
            auto s = ModShape::pump();
            ModShape::Table table;
            s.bake (table);
            for (float x : { 0.0f, 0.13f, 0.5f, 0.77f, 1.0f })
                expectWithinAbsoluteError (ModShape::lookup (table, x), s.evaluate (x), 0.01f);
        }

        beginTest ("Round-trips through ValueTree");
        {
            auto s = ModShape::pump();
            s.addPoint ({ 0.8f, 0.3f, ModShape::CurveType::smooth });
            expect (ModShape::fromValueTree (s.toValueTree()) == s);
        }
    }
};

static ModShapeTests modShapeTests;

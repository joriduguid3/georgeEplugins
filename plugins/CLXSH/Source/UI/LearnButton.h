#pragma once

#include "Theme.h"

/**
    The Learn button. Idle it reads LEARN; while learning it fills up from
    left to right and reads the progress. Clicking it while learning stops
    early and uses what was heard so far (needs at least 1 s of sidechain).
*/
class LearnButton : public juce::Button
{
public:
    LearnButton() : juce::Button ("Learn")
    {
        setTooltip ("Play your song, then click: CLXSH listens to the sidechain and this track for 6 s of "
                    "sidechain playing and works out where they clash. Click again to stop early.");
    }

    void setStatus (bool isLearning, float newProgress)
    {
        if (isLearning != learning || std::abs (newProgress - progress) > 0.005f)
        {
            learning = isLearning;
            progress = newProgress;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Theme::panelLight.brighter (down ? 0.15f : (over ? 0.06f : 0.0f)));
        g.fillRoundedRectangle (r, 5.0f);

        if (learning)
        {
            g.saveState();
            g.reduceClipRegion (r.withWidth (r.getWidth() * progress).toNearestInt());
            g.setColour (Theme::accent.withAlpha (0.85f));
            g.fillRoundedRectangle (r, 5.0f);
            g.restoreState();
        }

        g.setColour (learning ? Theme::accent : Theme::accent.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 5.0f, 1.5f);

        // A small "listening" dot
        const auto dot = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ r.getX() + 18.0f, r.getCentreY() });
        g.setColour (learning ? Theme::text : Theme::accent);
        g.fillEllipse (dot);

        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f, true));
        g.drawText (learning ? "LEARNING  " + juce::String (juce::roundToInt (progress * 100.0f)) + "%" : juce::String ("LEARN"),
                    r.withTrimmedLeft (28.0f).toNearestInt(), juce::Justification::centred);
    }

private:
    bool learning = false;
    float progress = 0.0f;
};

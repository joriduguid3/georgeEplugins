#pragma once

#include "Theme.h"
#include "../PluginProcessor.h"

/**
    Scrolling display of what the plugin is doing:

      - grey    : input level
      - colour  : output level (after all Shapers)
      - line    : the selected Shaper's modulation value over time

    So you can literally see a VolumeShaper carving the pump into the audio,
    or a FilterShaper's sweep lining up with the beat.
*/
class Scope : public juce::Component,
              private juce::Timer
{
public:
    explicit Scope (ShaperFauxProcessor& p) : processor (p)
    {
        history.resize (historyLength);
        startTimerHz (30);
    }

    void setAccent (juce::Colour c) { accent = c; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (r, 6.0f);
        r = r.reduced (6.0f);

        const float mid = r.getCentreY();
        const float halfH = r.getHeight() * 0.5f;
        const float colW = r.getWidth() / (float) historyLength;

        juce::Path modLine;
        for (int i = 0; i < historyLength; ++i)
        {
            const auto& f = history[(size_t) ((writeIndex + i) % historyLength)];
            const float x = r.getX() + (float) i * colW;

            const float inH = juce::jmin (1.0f, f.input) * halfH;
            const float outH = juce::jmin (1.0f, f.output) * halfH;
            g.setColour (Theme::outline);
            g.fillRect (x, mid - inH, colW + 0.5f, inH * 2.0f);
            g.setColour (accent.withAlpha (0.75f));
            g.fillRect (x, mid - outH, colW + 0.5f, outH * 2.0f);

            const float y = r.getBottom() - f.modulation * r.getHeight();
            if (i == 0) modLine.startNewSubPath (x, y);
            else        modLine.lineTo (x, y);
        }

        g.setColour (Theme::text.withAlpha (0.8f));
        g.strokePath (modLine, juce::PathStrokeType (1.5f));
    }

private:
    void timerCallback() override
    {
        std::array<ScopeCollector::Frame, 512> incoming;
        int n;
        while ((n = processor.scope.pull (incoming.data(), (int) incoming.size())) > 0)
        {
            for (int i = 0; i < n; ++i)
            {
                history[(size_t) writeIndex] = incoming[(size_t) i];
                writeIndex = (writeIndex + 1) % historyLength;
            }
        }
        repaint();
    }

    static constexpr int historyLength = 400;   // ~2.1 s at 48 kHz

    ShaperFauxProcessor& processor;
    std::vector<ScopeCollector::Frame> history;
    int writeIndex = 0;
    juce::Colour accent { 0xff4fc3f7 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Scope)
};

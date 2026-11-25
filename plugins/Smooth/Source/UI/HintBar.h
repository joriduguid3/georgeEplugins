#pragma once

#include "Controls.h"

/**
    The strip along the top of the graph: [ name ][ value ][ help text ]

    It listens to mouse movement over the whole window. When the mouse is over
    a control that carries a hint (see Hint::set), it shows the control's name,
    its live value and what it does. The graph reports its own hints (bands,
    frequencies) through setHint().
*/
class HintBar : public juce::Component,
                private juce::Timer
{
public:
    explicit HintBar (juce::AudioProcessorValueTreeState& s) : apvts (s)
    {
        setInterceptsMouseClicks (false, false);
        setHint ("smooth", {}, "hover over any control to see what it does");
        startTimerHz (10);
    }

    void setHint (const juce::String& name, const juce::String& value, const juce::String& help)
    {
        if (name == hintName && value == hintValue && help == hintHelp)
            return;
        hintName = name;
        hintValue = value;
        hintHelp = help;
        repaint();
    }

    /** For hints that don't belong to a parameter control (the graph). */
    void showCustom (const juce::String& name, const juce::String& value, const juce::String& help)
    {
        trackedName.clear();
        setHint (name, value, help);
    }

    /** Called with every mouse event in the window (added as a mouse listener). */
    void track (juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent())
        {
            const auto& props = c->getProperties();
            if (props.contains (Hint::name))
            {
                trackedParam = props[Hint::param].toString();
                trackedName = props[Hint::name].toString();
                trackedHelp = props[Hint::help].toString();
                refreshTracked();
                return;
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (Theme::hintBar);
        g.fillRect (r);

        r = r.reduced (8.0f, 5.0f);
        auto nameBox = r.removeFromLeft (juce::jmin (160.0f, r.getWidth() * 0.3f));
        r.removeFromLeft (6.0f);
        auto valueBox = r.removeFromLeft (juce::jmin (96.0f, r.getWidth() * 0.25f));
        r.removeFromLeft (14.0f);

        g.setColour (Theme::graphTop.darker (0.15f));
        g.fillRoundedRectangle (nameBox, 3.0f);
        g.fillRoundedRectangle (valueBox, 3.0f);

        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f));
        g.drawFittedText (hintName, nameBox.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1);
        g.drawFittedText (hintValue, valueBox.reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1);
        g.setColour (Theme::text.withAlpha (0.9f));
        g.setFont (Theme::font (13.0f));
        g.drawFittedText (hintHelp, r.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }

private:
    void timerCallback() override { refreshTracked(); }   // keeps the value live while dragging

    void refreshTracked()
    {
        if (trackedName.isEmpty())
            return;
        juce::String value;
        if (auto* p = apvts.getParameter (trackedParam))
        {
            value = p->getCurrentValueAsText();
            if (p->getLabel().isNotEmpty() && ! value.endsWith (p->getLabel()))
                value << " " << p->getLabel();
        }
        setHint (trackedName, value, trackedHelp);
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::String hintName, hintValue, hintHelp;
    juce::String trackedParam, trackedName, trackedHelp;
};

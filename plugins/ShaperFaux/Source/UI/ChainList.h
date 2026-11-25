#pragma once

#include "Theme.h"
#include "../PluginProcessor.h"

/**
    The left-hand column: every Shaper in processing order.

    Each row has an on/off switch, the Shaper's name (click to edit it on the
    right) and up/down arrows to move it earlier or later in the chain. The
    top row processes first.
*/
class ChainList : public juce::Component,
                  private juce::Timer
{
public:
    ChainList (ShaperFauxProcessor& p, std::function<void (ShaperType)> onSelect)
        : processor (p), onShaperSelected (std::move (onSelect))
    {
        rebuild();
        startTimerHz (5);
    }

    void setSelected (ShaperType t)
    {
        selected = t;
        for (auto& row : rows)
            row->setSelected (row->type == t);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Theme::panel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (Theme::textDim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("CHAIN  (top runs first)", getLocalBounds().removeFromTop (24).reduced (10, 0),
                    juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        r.removeFromTop (20);
        const int rowHeight = juce::jmin (40, r.getHeight() / juce::jmax (1, (int) rows.size()));
        for (auto& row : rows)
            row->setBounds (r.removeFromTop (rowHeight).reduced (0, 2));
    }

private:
    struct Row : public juce::Component
    {
        Row (ChainList& o, ShaperType t, int s) : owner (o), type (t), slot (s)
        {
            const auto accent = Theme::accentFor (t);
            const auto onId = ParamIDs::forShaper (getInfo (t).key, ParamIDs::ShaperSuffix::enabled);

            power.setClickingTogglesState (true);
            power.setColour (juce::TextButton::buttonOnColourId, accent);
            power.setTooltip ("Turn this Shaper on/off");
            powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                owner.processor.apvts, onId, power);
            addAndMakeVisible (power);

            up.setTooltip ("Move earlier in the chain");
            down.setTooltip ("Move later in the chain");
            addAndMakeVisible (up);
            addAndMakeVisible (down);
            up.onClick = [this] { owner.move (slot, slot - 1); };
            down.onClick = [this] { owner.move (slot, slot + 1); };
        }

        void setSelected (bool shouldBeSelected)
        {
            isSelected = shouldBeSelected;
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (isSelected ? Theme::panelLight : Theme::panel);
            g.fillRoundedRectangle (r, 4.0f);
            if (isSelected)
            {
                g.setColour (Theme::accentFor (type));
                g.fillRoundedRectangle (r.removeFromLeft (3.0f), 1.5f);
            }

            g.setColour (power.getToggleState() ? Theme::text : Theme::textDim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (getInfo (type).name, nameArea(), juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (6, 6);
            power.setBounds (r.removeFromLeft (r.getHeight()));
            down.setBounds (r.removeFromRight (18).reduced (3, 5));
            r.removeFromRight (2);
            up.setBounds (r.removeFromRight (18).reduced (3, 5));
        }

        juce::Rectangle<int> nameArea() const
        {
            return getLocalBounds().withTrimmedLeft (getHeight() + 6).withTrimmedRight (46);
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (nameArea().contains (e.getPosition()))
                owner.select (type);
        }

        ChainList& owner;
        const ShaperType type;
        const int slot;
        bool isSelected = false;
        juce::TextButton power;
        // ArrowButton direction: 0.75 = pointing up, 0.25 = pointing down
        juce::ArrowButton up { "up", 0.75f, Theme::textDim }, down { "down", 0.25f, Theme::textDim };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;
    };

    void select (ShaperType t)
    {
        setSelected (t);
        if (onShaperSelected)
            onShaperSelected (t);
    }

    void move (int from, int to)
    {
        processor.engine.moveShaper (from, to);
        rebuild();
    }

    void rebuild()
    {
        rows.clear();
        shownOrder = processor.engine.getOrder();
        int slot = 0;
        for (auto t : shownOrder)
        {
            if (processor.engine.getShaper (t) == nullptr)
            {
                ++slot;
                continue;
            }
            auto row = std::make_unique<Row> (*this, t, slot++);
            row->setSelected (t == selected);
            addAndMakeVisible (*row);
            rows.push_back (std::move (row));
        }
        resized();
    }

    void timerCallback() override
    {
        // Order changed elsewhere (preset load)? Rebuild the rows.
        if (processor.engine.getOrder() != shownOrder)
            rebuild();
        for (auto& row : rows)
            row->repaint();
    }

    ShaperFauxProcessor& processor;
    std::function<void (ShaperType)> onShaperSelected;
    std::vector<std::unique_ptr<Row>> rows;
    ShaperEngine::ChainOrder shownOrder {};
    ShaperType selected = ShaperType::volume;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChainList)
};

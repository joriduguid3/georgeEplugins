#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterLayout.h"
#include "../Dsp/DepthCurve.h"

/**
    UI-side helper for the 8 depth-curve bands:

      - which bands are selected on the graph (several can be), and which one
        the band column is showing ("primary")
      - easy access to each band's parameters, with proper begin/end gestures
        so hosts record automation and undo correctly

    Message thread only.
*/
class BandSelection : public juce::ChangeBroadcaster
{
public:
    using BP = ParamIDs::BandParam;

    explicit BandSelection (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

    juce::RangedAudioParameter& param (int band, BP p) const
    {
        auto* param = apvts.getParameter (ParamIDs::band (band, p));
        jassert (param != nullptr);
        return *param;
    }

    float get (int band, BP p) const
    {
        auto& prm = param (band, p);
        return prm.convertFrom0to1 (prm.getValue());
    }

    /** Sets a value as one complete gesture (for clicks and menu items). */
    void set (int band, BP p, float value)
    {
        auto& prm = param (band, p);
        prm.beginChangeGesture();
        prm.setValueNotifyingHost (prm.convertTo0to1 (value));
        prm.endChangeGesture();
    }

    /** For drags: begin() once, setDuringGesture() many times, end() once. */
    void begin (int band, BP p)           { param (band, p).beginChangeGesture(); }
    void setDuringGesture (int band, BP p, float v) { auto& prm = param (band, p); prm.setValueNotifyingHost (prm.convertTo0to1 (v)); }
    void end (int band, BP p)             { param (band, p).endChangeGesture(); }

    DepthCurve::Band read (int band) const
    {
        DepthCurve::Band b;
        b.active  = get (band, BP::active) > 0.5f;
        b.enabled = get (band, BP::enable) > 0.5f;
        b.type    = (DepthCurve::BandType) juce::roundToInt (get (band, BP::type));
        b.freq    = get (band, BP::freq);
        b.sens    = get (band, BP::sens);
        b.width   = get (band, BP::width);
        b.focus   = get (band, BP::focus);
        return b;
    }

    DepthCurve::Bands readAll() const
    {
        DepthCurve::Bands bands;
        for (int i = 0; i < ParamIDs::numBands; ++i)
            bands[(size_t) i] = read (i);
        return bands;
    }

    /** Creates a band in the first free slot. Returns its index or -1 if all 8 are used. */
    int create (float freq, float sens, DepthCurve::BandType type = DepthCurve::BandType::bell)
    {
        for (int i = 0; i < ParamIDs::numBands; ++i)
            if (get (i, BP::active) < 0.5f)
            {
                set (i, BP::type, (float) type);
                set (i, BP::freq, freq);
                set (i, BP::sens, sens);
                set (i, BP::width, 2.0f);
                set (i, BP::focus, 0.0f);
                set (i, BP::enable, 1.0f);
                set (i, BP::active, 1.0f);
                return i;
            }
        return -1;
    }

    void remove (int band)
    {
        set (band, BP::active, 0.0f);
        selected.removeFirstMatchingValue (band);
        if (primary == band)
            primary = selected.isEmpty() ? -1 : selected.getLast();
        sendChangeMessage();
    }

    //==========================================================================
    const juce::Array<int>& getSelected() const { return selected; }
    int getPrimary() const { return primary; }
    bool isSelected (int band) const { return selected.contains (band); }

    void selectOnly (int band)
    {
        selected.clearQuick();
        if (band >= 0)
            selected.add (band);
        primary = band;
        sendChangeMessage();
    }

    void toggle (int band)
    {
        if (selected.contains (band))
        {
            selected.removeFirstMatchingValue (band);
            if (primary == band)
                primary = selected.isEmpty() ? -1 : selected.getLast();
        }
        else
        {
            selected.add (band);
            primary = band;
        }
        sendChangeMessage();
    }

    void setSelection (const juce::Array<int>& bands)
    {
        selected = bands;
        primary = bands.isEmpty() ? -1 : bands.getLast();
        sendChangeMessage();
    }

    /** Drops bands that no longer exist (e.g. after loading a preset). */
    void validate()
    {
        bool changed = false;
        for (int i = selected.size(); --i >= 0;)
            if (get (selected[i], BP::active) < 0.5f)
            {
                selected.remove (i);
                changed = true;
            }
        if (primary >= 0 && ! selected.contains (primary))
        {
            primary = selected.isEmpty() ? -1 : selected.getLast();
            changed = true;
        }
        if (changed)
            sendChangeMessage();
    }

    static juce::String typeName (DepthCurve::BandType t)
    {
        return ParameterLayout::bandTypeNames[(int) t].toLowerCase();
    }

    /** Whether the band's vertical position means anything (cuts don't use Sens). */
    static bool usesSens (DepthCurve::BandType t)
    {
        using T = DepthCurve::BandType;
        return t != T::lowCut && t != T::highCut && t != T::bandReject;
    }

    juce::AudioProcessorValueTreeState& apvts;

private:
    juce::Array<int> selected;
    int primary = -1;
};

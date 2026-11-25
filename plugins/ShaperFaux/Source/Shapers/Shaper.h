#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ShaperTypes.h"
#include "../Parameters/ParamIDs.h"
#include "../Core/RealtimeSync.h"
#include "../Modulation/ModShape.h"
#include "../Modulation/Lfo.h"

/**
    Everything a Shaper's modulation can listen to, for one block.
    Any pointer may be nullptr (e.g. no sidechain connected).
*/
struct ModInputs
{
    const float* envelope = nullptr;            // input loudness, 0..1 per sample
    const float* sidechainEnvelope = nullptr;   // sidechain loudness, 0..1 per sample
    const uint8_t* midiTriggers = nullptr;      // 1 where a MIDI note starts
    const uint8_t* audioTriggers = nullptr;     // 1 where the input has a transient
    const uint8_t* sidechainTriggers = nullptr; // 1 where the sidechain has a transient
};

/**
    Base class for all 11 effects ("Shapers").

    A Shaper = one audio effect + its own modulation. Every block it:

      1. Runs its LFO (or reads the envelope follower) through its drawn
         ModShape to get a modulation value per sample, 0..1.
      2. Scales that by Depth. At depth 0 the value sits at the effect's
         "neutral" point (where the effect does nothing), at depth 1 it follows
         the shape completely.
      3. Lets the subclass process the audio using that per-sample value.
      4. Blends the result with the dry signal using the Shaper's Mix knob.

    Turning a Shaper off fades it out over a few ms (no clicks) and then skips
    it entirely, so disabled Shapers cost no CPU.

    To make a new effect: subclass this, implement prepareEffect(),
    processEffect() and neutralModValue(), add static addParameters(), and
    register it in ShaperRegistry.h.
*/
class Shaper
{
public:
    enum class ModSource { lfo = 0, envelope, sidechain };

    /** What restarts the LFO.
        sync      : locked to the song position (default)
        free      : runs continuously, never restarts
        midi      : restarts on every MIDI note-on
        audio     : restarts on every transient in the input
        sidechain : restarts on every transient in the sidechain input */
    enum class Trigger { sync = 0, free, midi, audio, sidechain };

    /** Which part of the spectrum this Shaper processes. */
    enum class Band { full = 0, low, mid, high };

    Shaper (ShaperType t, juce::AudioProcessorValueTreeState& apvts)
        : type (t), state (apvts)
    {
        enabledParam  = getParam (ParamIDs::ShaperSuffix::enabled);
        mixParam      = getParam (ParamIDs::ShaperSuffix::mix);
        depthParam    = getParam (ParamIDs::ShaperSuffix::depth);
        sourceParam   = getParam (ParamIDs::ShaperSuffix::source);
        syncParam     = getParam (ParamIDs::ShaperSuffix::sync);
        divisionParam = getParam (ParamIDs::ShaperSuffix::division);
        rateParam     = getParam (ParamIDs::ShaperSuffix::rate);
        phaseParam    = getParam (ParamIDs::ShaperSuffix::phase);
        bandParam     = getParam (ParamIDs::ShaperSuffix::band);
        triggerParam  = getParam (ParamIDs::ShaperSuffix::trigger);
        loopParam     = getParam (ParamIDs::ShaperSuffix::loop);

        setShape (ModShape::sine());
        shapeSync.fetch (audioTable);
    }

    virtual ~Shaper() = default;

    ShaperType getType() const noexcept        { return type; }
    const ShaperInfo& getInfo() const noexcept { return ::getInfo (type); }

    //==========================================================================
    // Parameters shared by every Shaper.
    static void addCommonParameters (juce::AudioProcessorParameterGroup& group, ShaperType t, bool enabledByDefault)
    {
        using namespace juce;
        const auto* key = ::getInfo (t).key;
        auto id = [key] (const char* suffix) { return ParamIDs::make (ParamIDs::forShaper (key, suffix)); };

        auto percent = AudioParameterFloatAttributes()
                           .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })
                           .withValueFromStringFunction ([] (const String& s) { return s.getFloatValue() / 100.0f; });

        group.addChild (std::make_unique<AudioParameterBool> (id (ParamIDs::ShaperSuffix::enabled), "On", enabledByDefault));
        group.addChild (std::make_unique<AudioParameterFloat> (id (ParamIDs::ShaperSuffix::mix), "Mix",
                                                               NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent));
        group.addChild (std::make_unique<AudioParameterFloat> (id (ParamIDs::ShaperSuffix::depth), "Depth",
                                                               NormalisableRange<float> (0.0f, 1.0f), 1.0f, percent));
        group.addChild (std::make_unique<AudioParameterChoice> (id (ParamIDs::ShaperSuffix::source), "Source",
                                                                StringArray { "LFO", "Envelope", "Sidechain" }, 0));
        group.addChild (std::make_unique<AudioParameterBool> (id (ParamIDs::ShaperSuffix::sync), "Sync", true));
        group.addChild (std::make_unique<AudioParameterChoice> (id (ParamIDs::ShaperSuffix::division), "Division",
                                                                TempoDivisions::names(), TempoDivisions::defaultIndex));
        group.addChild (std::make_unique<AudioParameterFloat> (id (ParamIDs::ShaperSuffix::rate), "Rate",
                                                               NormalisableRange<float> (0.01f, 40.0f, 0.0f, 0.3f), 1.0f,
                                                               AudioParameterFloatAttributes().withLabel ("Hz")));
        group.addChild (std::make_unique<AudioParameterFloat> (id (ParamIDs::ShaperSuffix::phase), "Phase",
                                                               NormalisableRange<float> (0.0f, 1.0f), 0.0f, percent));
        group.addChild (std::make_unique<AudioParameterChoice> (id (ParamIDs::ShaperSuffix::band), "Band",
                                                                StringArray { "Full", "Low", "Mid", "High" }, 0));
        group.addChild (std::make_unique<AudioParameterChoice> (id (ParamIDs::ShaperSuffix::trigger), "Trigger",
                                                                StringArray { "Sync", "Free", "MIDI", "Audio", "Sidechain" }, 0));
        group.addChild (std::make_unique<AudioParameterBool> (id (ParamIDs::ShaperSuffix::loop), "Loop", true));
    }

    //==========================================================================
    // Shape access (MESSAGE THREAD ONLY)

    const ModShape& getShape() const noexcept { return shape; }

    void setShape (const ModShape& newShape)
    {
        shape = newShape;
        ModShape::Table table;
        shape.bake (table);
        shapeSync.publish (table);
    }

    //==========================================================================
    // Audio thread

    void prepare (double newSampleRate, int maxBlockSize, int numChannels)
    {
        sampleRate = newSampleRate;
        lfo.prepare (sampleRate);
        modBuffer.assign ((size_t) maxBlockSize, 0.0f);
        phaseBuffer.assign ((size_t) maxBlockSize, 0.0f);
        dryBuffer.setSize (numChannels, maxBlockSize);

        mixSmoothed.reset (sampleRate, 0.01);
        mixSmoothed.setCurrentAndTargetValue (isEnabled() ? mixParam->load() : 0.0f);
        depthSmoothed.reset (sampleRate, 0.02);
        depthSmoothed.setCurrentAndTargetValue (depthParam->load());

        prepareEffect (sampleRate, maxBlockSize, numChannels);
        resetEffect();
    }

    void reset()
    {
        lfo.reset();
        resetEffect();
    }

    /** Processes numSamples of buffer in place. */
    void process (juce::AudioBuffer<float>& buffer, int numSamples,
                  const TransportInfo& transport, const ModInputs& inputs)
    {
        mixSmoothed.setTargetValue (isEnabled() ? mixParam->load() : 0.0f);

        // Fully off and finished fading: skip all work.
        if (! mixSmoothed.isSmoothing() && mixSmoothed.getCurrentValue() <= 0.0f)
        {
            if (! idle)
            {
                resetEffect();
                idle = true;
            }
            return;
        }
        idle = false;

        renderModulation (numSamples, transport, inputs);

        const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());
        for (int ch = 0; ch < numChannels; ++ch)
            dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        processEffect (buffer, numSamples, modBuffer.data());

        // Blend wet and dry per sample so Mix moves are smooth.
        auto* const* out = buffer.getArrayOfWritePointers();
        for (int i = 0; i < numSamples; ++i)
        {
            const float m = mixSmoothed.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = dryBuffer.getSample (ch, i);
                out[ch][i] = dry + m * (out[ch][i] - dry);
            }
        }
    }

    bool isEnabled() const noexcept { return enabledParam->load() > 0.5f; }

    /** True while the Shaper is on OR still fading out after being turned off. */
    bool isActive() const noexcept { return isEnabled() || ! idle; }

    Band getBand() const noexcept { return (Band) (int) bandParam->load(); }

    // For the UI: where the modulation currently is.
    float getDisplayPhase() const noexcept { return displayPhase.load (std::memory_order_relaxed); }
    float getDisplayValue() const noexcept { return displayValue.load (std::memory_order_relaxed); }

    Lfo& getLfo() noexcept { return lfo; }

protected:
    //==========================================================================
    // Subclasses implement these.

    /** Allocate delay lines, filters, etc. */
    virtual void prepareEffect (double sampleRate, int maxBlockSize, int numChannels) = 0;

    /** Clear internal state (delay lines, filter memory). */
    virtual void resetEffect() {}

    /** Process audio in place. mod[i] is the depth-scaled modulation, 0..1. */
    virtual void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) = 0;

    /** The modulation value at which this effect does nothing (used for Depth). */
    virtual float neutralModValue() const noexcept = 0;

    /** Return true if this effect's "do nothing" value is the LFO phase itself
        rather than a constant (TimeShaper: a straight ramp = normal playback). */
    virtual bool neutralFollowsPhase() const noexcept { return false; }

    /** The x-position (LFO phase, or envelope level) used for each sample of
        the current block. Valid inside processEffect(). */
    const float* getPhaseBuffer() const noexcept { return phaseBuffer.data(); }

    //==========================================================================
    /** Looks up one of this Shaper's own parameters, e.g. getParam ("cutoff"). */
    std::atomic<float>* getParam (const char* suffix) const
    {
        auto* p = state.getRawParameterValue (ParamIDs::forShaper (getInfo().key, suffix));
        jassert (p != nullptr);   // parameter not added in addParameters()?
        return p;
    }

    /** Helper for subclasses' addParameters(): makes "<key>_<suffix>". */
    static juce::ParameterID makeId (ShaperType t, const char* suffix)
    {
        return ParamIDs::make (ParamIDs::forShaper (::getInfo (t).key, suffix));
    }

    double sampleRate = 44100.0;

private:
    void renderModulation (int numSamples, const TransportInfo& transport, const ModInputs& inputs)
    {
        const auto trigger = (Trigger) (int) triggerParam->load();
        const bool retriggered = trigger == Trigger::midi || trigger == Trigger::audio || trigger == Trigger::sidechain;
        lfo.setLockToSong (trigger == Trigger::sync);
        lfo.setLooping (! retriggered || loopParam->load() > 0.5f);

        const uint8_t* triggers = trigger == Trigger::midi      ? inputs.midiTriggers
                                : trigger == Trigger::audio     ? inputs.audioTriggers
                                : trigger == Trigger::sidechain ? inputs.sidechainTriggers
                                                                : nullptr;

        lfo.setSynced (syncParam->load() > 0.5f);
        lfo.setDivision ((int) divisionParam->load());
        lfo.setRateHz (rateParam->load());
        lfo.setPhaseOffset (phaseParam->load());
        lfo.beginBlock (transport);

        shapeSync.fetch (audioTable);   // pick up a newly drawn shape, if any

        const auto source = (ModSource) (int) sourceParam->load();
        const float* envelope = source == ModSource::envelope  ? inputs.envelope
                              : source == ModSource::sidechain ? inputs.sidechainEnvelope
                                                               : nullptr;
        const bool useEnvelope = envelope != nullptr;
        const float neutral = neutralModValue();
        const bool followPhase = neutralFollowsPhase();
        depthSmoothed.setTargetValue (depthParam->load());

        float x = 0.0f, value = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            if (triggers != nullptr && triggers[i] != 0)
                lfo.retrigger();

            const float phase = lfo.next();
            // In Envelope mode the drawn shape works as a response curve:
            // x-axis = input loudness, y-axis = modulation amount.
            x = useEnvelope ? envelope[i] : phase;
            value = ModShape::lookup (audioTable, x);
            const float depth = depthSmoothed.getNextValue();
            const float centre = followPhase ? x : neutral;
            modBuffer[(size_t) i] = centre + depth * (value - centre);
            phaseBuffer[(size_t) i] = x;
        }

        displayPhase.store (x, std::memory_order_relaxed);
        displayValue.store (value, std::memory_order_relaxed);
    }

    const ShaperType type;
    juce::AudioProcessorValueTreeState& state;

    std::atomic<float>* enabledParam  = nullptr;
    std::atomic<float>* mixParam      = nullptr;
    std::atomic<float>* depthParam    = nullptr;
    std::atomic<float>* sourceParam   = nullptr;
    std::atomic<float>* syncParam     = nullptr;
    std::atomic<float>* divisionParam = nullptr;
    std::atomic<float>* rateParam     = nullptr;
    std::atomic<float>* phaseParam    = nullptr;
    std::atomic<float>* bandParam     = nullptr;
    std::atomic<float>* triggerParam  = nullptr;
    std::atomic<float>* loopParam     = nullptr;

    ModShape shape;                          // message thread copy
    RealtimeSync<ModShape::Table> shapeSync; // hand-over to audio thread
    ModShape::Table audioTable {};           // audio thread copy

    Lfo lfo;
    std::vector<float> modBuffer, phaseBuffer;
    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float> mixSmoothed, depthSmoothed;
    bool idle = true;

    std::atomic<float> displayPhase { 0.0f }, displayValue { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Shaper)
};

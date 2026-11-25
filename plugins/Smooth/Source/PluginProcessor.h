#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters/ParameterLayout.h"
#include "Dsp/SuppressorEngine.h"
#include "Dsp/BandListenFilter.h"
#include "Core/AnalysisFeed.h"
#include "Presets/PresetManager.h"

/**
    The audio side of Smooth.

    Buses:
      - main input/output: mono->mono or stereo->stereo
      - "Sidechain": an optional extra input. Logic shows it as the Side Chain
        menu in the plugin header. Later commits use it to drive detection.
*/
class SmoothProcessor : public juce::AudioProcessor,
                        private juce::Timer
{
public:
    SmoothProcessor();
    ~SmoothProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    /** Our own Bypass parameter doubles as the host's bypass button, so the
        host's bypass gets the same click-free crossfade. */
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return apvts.getParameter (ParamIDs::bypass);
    }

    //==========================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** The complete plugin state as a ValueTree, used for the host's project
        saving AND for preset files. Call from the message thread. */
    juce::ValueTree getFullState();
    void setFullState (const juce::ValueTree& state);

    /** Fills in anything a state saved by an older version is missing, so old
        projects and presets keep loading as the plugin grows. */
    static juce::ValueTree migrateState (const juce::ValueTree& state, juce::AudioProcessorValueTreeState& apvts);

    static inline const juce::Identifier stateVersionId { "stateVersion" };
    static constexpr int currentStateVersion = 1;

    //==========================================================================
    /** Records parameter changes so the UI can offer Undo / Redo. */
    juce::UndoManager undoManager;

    /** All parameters + extra plugin state live in here. */
    juce::AudioProcessorValueTreeState apvts;

    /** True while the external sidechain is enabled AND the host is feeding
        it (for the UI's sidechain indicator). */
    std::atomic<bool> sidechainActive { false };

    /** Reduction + spectrum for the graph (audio thread -> UI). */
    AnalysisFeed analysisFeed;

    /** Band Listen (set by the UI, not saved): which band to hear (-1 = off)
        and whether to hear what is removed there (Delta) or the input (Solo). */
    std::atomic<int> listenBand { -1 };
    std::atomic<bool> listenSolo { false };

    /** Factory/user presets, favourites, default preset (message thread only). */
    PresetManager presetManager { *this, apvts };

    //==========================================================================
    // A/B comparison: two complete setups you can flip between.
    // (Message thread only. Not saved with the project.)

    /** Stores the current setup in the active slot and loads the other one.
        The first time you switch to an empty slot it starts as a copy. */
    void switchToSlot (int slot);
    /** Copies the current setup into the other slot. */
    void copyToOtherSlot();
    int getActiveSlot() const noexcept { return activeSlot; }

    /** Reads the current parameter values into engine settings. */
    SuppressorEngine::Settings readEngineSettings() const;

    /** Reads the 8 depth-curve bands from the parameters. */
    DepthCurve::Bands readBands() const;

private:
    void timerCallback() override;

    std::array<juce::ValueTree, 2> abSlots;
    int activeSlot = 0;

    /** Cached pointers to parameter values: cheap, lock-free reads on the
        audio thread (no string lookups per block). */
    struct Params
    {
        std::atomic<float>* get (juce::AudioProcessorValueTreeState& s, const juce::String& id)
        {
            auto* p = s.getRawParameterValue (id);
            jassert (p != nullptr);
            return p;
        }

        std::atomic<float> *mode, *depth, *detail, *attack, *release, *maxCut,
                           *detailTilt, *attackTilt, *releaseTilt,
                           *stereoMode, *stereoLink, *stereoFocus,
                           *wetTrim, *mix, *outGain, *bypass, *delta,
                           *quality, *phase, *lowLatency, *scEnable, *scListen;

        struct Band { std::atomic<float> *active, *enable, *type, *freq, *sens, *width, *focus; };
        std::array<Band, ParamIDs::numBands> bands;
    } params;

    SuppressorEngine engine;

    /** Holds the latency-aligned dry signal. Sized in prepareToPlay(). */
    juce::AudioBuffer<float> dryBuffer;

    BandListenFilter bandListen;
    bool wasListening = false;
    int lastAnalysisCount = 0;

    /** The sidechain, converted to the engine's channel layout (and M/S). */
    juce::AudioBuffer<float> detectionBuffer;

    juce::SmoothedValue<float> trimGain, mixAmount, outputGain, bypassAmount, deltaAmount;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SmoothProcessor)
};

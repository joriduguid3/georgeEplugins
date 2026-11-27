#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters/ParameterLayout.h"
#include "Dsp/SeparationEngine.h"
#include "Dsp/StereoTools.h"
#include "Core/AnalysisFeed.h"
#include "Presets/PresetManager.h"

/**
    The audio side of CLXSH.

    Buses:
      - main input/output: mono->mono or stereo->stereo (the track or bus
        that gets frequencies taken out of it)
      - "Sidechain": the source you want to make space FOR (vocal, kick...).
        Logic shows it as the Side Chain menu in the plugin header.

    Without a sidechain CLXSH passes audio through (delayed by its latency).
*/
class ClxshProcessor : public juce::AudioProcessor,
                       private juce::Timer
{
public:
    ClxshProcessor();
    ~ClxshProcessor() override = default;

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

    /** True while the host is feeding the sidechain input (for the UI). */
    std::atomic<bool> sidechainConnected { false };

    //==========================================================================
    // Learn (call from the UI / message thread). The audio thread does the
    // listening; these just ask it to start/stop.
    void startLearning()        { learnCommand.store (LearnCommand::start); }
    void finishLearning()       { learnCommand.store (LearnCommand::finish); }
    void cancelLearning()       { learnCommand.store (LearnCommand::cancel); }
    /** Forgets the learned profile: back to the content type's curve. */
    void clearLearnedProfile();

    bool isLearning() const noexcept          { return learning.load(); }
    float getLearnProgress() const noexcept   { return learnProgress.load(); }
    bool hasLearnedProfile() const            { return apvts.state.hasProperty (learnedProfileId); }
    /** Which content type was selected when the profile was learned. */
    juce::String getLearnedContentName() const { return apvts.state.getProperty (learnedContentId).toString(); }

    static inline const juce::Identifier learnedProfileId { "learnedProfile" };
    static inline const juce::Identifier learnedContentId { "learnedContent" };

    /** Spectra, reduction and profile for the display (audio thread -> UI). */
    AnalysisFeed analysisFeed;

    /** Factory and user presets (message thread only). */
    PresetManager presetManager { *this, apvts };

    /** Reads the current parameter values into engine settings. */
    SeparationEngine::Settings readEngineSettings() const;

    /** Our own Bypass parameter doubles as the host's bypass button. */
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return apvts.getParameter (ParamIDs::bypass);
    }

private:
    void timerCallback() override;

    /** The learned profile as text (120 numbers) for saving in the state. */
    static juce::String profileToString (const LogBands::Curve&);
    static bool profileFromString (const juce::String&, LogBands::Curve&);

    enum class LearnCommand { none, start, finish, cancel, clear };
    std::atomic<LearnCommand> learnCommand { LearnCommand::none };
    std::atomic<bool> learning { false };
    std::atomic<float> learnProgress { 0.0f };
    int lastLearnCount = 0;

    /** Profiles passed between threads: audio -> UI after Learn, UI -> audio
        when a project/preset is loaded. The audio thread only ever TRIES the
        lock, so it never waits. */
    struct ProfileMailbox
    {
        juce::SpinLock lock;
        LogBands::Curve curve {};
        bool full = false;
    };
    ProfileMailbox learnedOut, restoredIn;
    int lastFrameCount = 0;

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

        std::atomic<float> *content, *mode, *reduction, *precision, *attack, *release,
                           *stereoMode, *balance, *outGain, *delta, *bypass;
        std::array<std::atomic<float>*, ParamIDs::numBands> bandAmount {};
        std::array<std::atomic<float>*, 3> crossover {};
    } params;

    SeparationEngine engine;

    /** The latency-aligned dry signal, and the mono sidechain. Sized in prepareToPlay(). */
    juce::AudioBuffer<float> dryBuffer, sidechainMono;

    juce::SmoothedValue<float> outputGain, bypassAmount, deltaAmount;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClxshProcessor)
};

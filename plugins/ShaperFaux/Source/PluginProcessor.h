#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine/ShaperEngine.h"
#include "Presets/PresetManager.h"
#include "Core/ScopeCollector.h"

/**
    The audio side of ShaperFaux.

    A host (Logic, Ableton, ...) creates one of these per plugin instance and
    calls processBlock() over and over on its real-time audio thread.
*/
class ShaperFauxProcessor : public juce::AudioProcessor
{
public:
    ShaperFauxProcessor();
    ~ShaperFauxProcessor() override = default;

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
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }   // reverb tails

    //==========================================================================
    // Programs are an old plugin concept; we use our own preset system later.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** The complete plugin state (parameters + shapes + chain order) as a
        ValueTree. Used for the host's project saving AND for preset files.
        Call from the message thread. */
    juce::ValueTree getFullState();
    void setFullState (const juce::ValueTree& state);

    //==========================================================================
    /** All parameters + extra plugin state live in here. */
    juce::AudioProcessorValueTreeState apvts;

    /** The effect chain. Declared after apvts because it reads parameters. */
    ShaperEngine engine { apvts };

    /** Preset + shape file handling (message thread only). */
    PresetManager presetManager { *this, apvts, engine };

    /** Level + modulation history for the on-screen scope. */
    ScopeCollector scope;

    /** Which Shaper's modulation the scope shows (set by the UI). */
    std::atomic<int> scopeShaper { 0 };

private:
    TransportInfo readTransport() const;

    // Cached pointers to parameter values. Reading an atomic<float> is cheap
    // and safe on the audio thread (no string lookups per block).
    std::atomic<float>* inputGainParam  = nullptr;
    std::atomic<float>* outputGainParam = nullptr;
    std::atomic<float>* mixParam        = nullptr;

    juce::dsp::Gain<float> inputGain, outputGain;
    juce::dsp::DryWetMixer<float> dryWet;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShaperFauxProcessor)
};

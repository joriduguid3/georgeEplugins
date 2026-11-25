#pragma once

#include "Parameters/ParameterLayout.h"

/**
    A tiny stand-in AudioProcessor for tests. It owns the parameters exactly
    like the real plugin does, so a ShaperEngine can be built on top of it
    without loading the whole plugin.
*/
struct TestProcessor : juce::AudioProcessor
{
    TestProcessor() : apvts (*this, nullptr, "ShaperFaux", ParameterLayout::create()) {}

    const juce::String getName() const override { return "Test"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState apvts;
};

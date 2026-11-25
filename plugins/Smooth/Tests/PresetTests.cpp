#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets/FactoryPresets.h"
#include "Parameters/ParameterLayout.h"

/** A tiny stand-in processor that owns the parameters like the real plugin. */
struct ParamsOnlyProcessor : juce::AudioProcessor
{
    ParamsOnlyProcessor() : apvts (*this, nullptr, "Smooth", ParameterLayout::create()) {}

    const juce::String getName() const override { return "Test"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    using AudioProcessor::processBlock;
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

struct FactoryPresetTests : juce::UnitTest
{
    FactoryPresetTests() : juce::UnitTest ("Factory presets", "Smooth") {}

    void runTest() override
    {
        beginTest ("Every preset uses real parameter IDs, values in range, known categories");
        ParamsOnlyProcessor proc;
        juce::StringArray names;
        for (const auto& preset : FactoryPresets::all())
        {
            expect (FactoryPresets::categories.contains (preset.category), preset.name);
            expect (! names.contains (preset.name), "duplicate name " + preset.name);
            names.add (preset.name);

            for (const auto& [id, value] : preset.values)
            {
                auto* p = proc.apvts.getParameter (id);
                expect (p != nullptr, preset.name + ": unknown id " + id);
                if (p != nullptr)
                {
                    const auto range = p->getNormalisableRange();
                    expect (value >= range.start && value <= range.end, preset.name + ": " + id + " out of range");
                }
            }
        }

        beginTest ("Applying a preset resets everything else to defaults");
        auto* depth = proc.apvts.getParameter (ParamIDs::depth);
        auto* release = proc.apvts.getParameter (ParamIDs::release);
        release->setValueNotifyingHost (0.9f);
        const auto& harsh = FactoryPresets::all()[2];
        FactoryPresets::apply (harsh, proc.apvts);
        expectWithinAbsoluteError (depth->convertFrom0to1 (depth->getValue()), 7.0f, 0.05f);
        expectWithinAbsoluteError (release->convertFrom0to1 (release->getValue()), 60.0f, 0.6f);

        beginTest ("Locked parameters are left alone");
        auto* quality = proc.apvts.getParameter (ParamIDs::quality);
        quality->setValueNotifyingHost (1.0f);   // Ultra
        FactoryPresets::apply (FactoryPresets::all()[0], proc.apvts, { ParamIDs::quality });
        expectEquals (quality->getValue(), 1.0f);
    }
};

static FactoryPresetTests factoryPresetTests;

#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets/FactoryPresets.h"

/** A tiny stand-in processor that owns the parameters like the real plugin. */
struct ParamsOnlyProcessor : juce::AudioProcessor
{
    ParamsOnlyProcessor() : apvts (*this, nullptr, "CLXSH", ParameterLayout::create()) {}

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
    FactoryPresetTests() : juce::UnitTest ("Factory presets", "CLXSH") {}

    void runTest() override
    {
        beginTest ("Every preset uses real parameter IDs, values in range, known categories");
        ParamsOnlyProcessor proc;
        juce::StringArray names;
        for (const auto& preset : FactoryPresets::all())
        {
            expect (! names.contains (preset.name), "duplicate name " + preset.name);
            names.add (preset.name);
            expect (FactoryPresets::categories.contains (preset.category), preset.name + ": unknown category");
            for (const auto& [id, value] : preset.values)
            {
                auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
                expect (p != nullptr, preset.name + ": unknown parameter " + id);
                if (p != nullptr)
                {
                    const auto range = p->getNormalisableRange();
                    expect (value >= range.start && value <= range.end, preset.name + ": " + id + " out of range");
                }
            }
        }

        beginTest ("Every content type is used by at least one preset");
        for (int c = 0; c < ContentProfiles::numTypes; ++c)
        {
            bool used = false;
            for (const auto& preset : FactoryPresets::all())
                for (const auto& [id, value] : preset.values)
                    used = used || (id == ParamIDs::content && juce::roundToInt (value) == c);
            expect (used, ParameterLayout::contentNames[c]);
        }

        beginTest ("Applying a preset sets its values and resets everything else");
        auto* reduction = proc.apvts.getRawParameterValue (ParamIDs::reduction);
        auto* balance = proc.apvts.getRawParameterValue (ParamIDs::balance);
        auto* content = proc.apvts.getRawParameterValue (ParamIDs::content);
        proc.apvts.getParameter (ParamIDs::balance)->setValueNotifyingHost (0.9f);

        const auto& presets = FactoryPresets::all();
        const auto kick = std::find_if (presets.begin(), presets.end(), [] (auto& p) { return p.name == "Kick vs Bass"; });
        expect (kick != presets.end());
        FactoryPresets::apply (*kick, proc.apvts);
        expectWithinAbsoluteError (reduction->load(), 9.0f, 0.01f);
        expectEquals (juce::roundToInt (content->load()), (int) ContentProfiles::kick);
        expectWithinAbsoluteError (balance->load(), 0.0f, 0.001f);
    }
};

static FactoryPresetTests factoryPresetTests;

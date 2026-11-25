#pragma once

#include "Shaper.h"

/**
    DriveShaper — distortion whose amount follows the shape.

    The modulation sets how hard we drive the signal into a waveshaper:
    0 = clean, 1 = the full Drive amount. Four characters:

      - Soft  : tanh saturation (warm, tape/console-like)
      - Hard  : hard clipping (aggressive, buzzy)
      - Fold  : sine wavefolding (metallic, synth-like harmonics)
      - Tube  : asymmetric saturation (adds even harmonics)

    Extra parameters:
      - Mode, Drive (max gain in dB), Tone (post low-pass), Output (dB)
      - Auto Gain: roughly compensates the level increase from driving

    Note: no oversampling yet, so extreme settings can alias. A future
    improvement is to wrap the waveshaper in juce::dsp::Oversampling.
*/
class DriveShaper : public Shaper
{
public:
    enum class Mode { soft = 0, hard, fold, tube };

    explicit DriveShaper (juce::AudioProcessorValueTreeState& apvts)
        : Shaper (ShaperType::drive, apvts)
    {
        modeParam     = getParam ("mode");
        driveParam    = getParam ("amount");
        toneParam     = getParam ("tone");
        outputParam   = getParam ("output");
        autoGainParam = getParam ("autogain");
        setShape (ModShape::rampDown());
    }

    static void addParameters (juce::AudioProcessorParameterGroup& group)
    {
        using namespace juce;
        const auto t = ShaperType::drive;
        auto db = AudioParameterFloatAttributes().withLabel ("dB");
        NormalisableRange<float> toneRange (500.0f, 20000.0f);
        toneRange.setSkewForCentre (4000.0f);

        group.addChild (std::make_unique<AudioParameterChoice> (makeId (t, "mode"), "Mode",
                                                                StringArray { "Soft", "Hard", "Fold", "Tube" }, 0));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "amount"), "Drive",
                                                               NormalisableRange<float> (0.0f, 48.0f), 18.0f, db));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "tone"), "Tone", toneRange, 20000.0f,
                                                               AudioParameterFloatAttributes().withLabel ("Hz")));
        group.addChild (std::make_unique<AudioParameterFloat> (makeId (t, "output"), "Output",
                                                               NormalisableRange<float> (-24.0f, 12.0f), 0.0f, db));
        group.addChild (std::make_unique<AudioParameterBool> (makeId (t, "autogain"), "Auto Gain", true));
    }

protected:
    void prepareEffect (double, int, int numChannels) override
    {
        toneState.assign ((size_t) numChannels, 0.0f);
        dcBlockers.assign ((size_t) numChannels, {});
    }

    void resetEffect() override
    {
        std::fill (toneState.begin(), toneState.end(), 0.0f);
        for (auto& d : dcBlockers)
            d = {};
    }

    float neutralModValue() const noexcept override { return 0.0f; }

    void processEffect (juce::AudioBuffer<float>& buffer, int numSamples, const float* mod) override
    {
        const auto mode = (Mode) (int) modeParam->load();
        const float maxDriveDb = driveParam->load();
        const float outGain = juce::Decibels::decibelsToGain (outputParam->load());
        const bool autoGain = autoGainParam->load() > 0.5f;

        // One-pole low-pass for the Tone control.
        const float toneHz = juce::jmin (toneParam->load(), (float) sampleRate * 0.45f);
        const float toneCoeff = std::exp (-juce::MathConstants<float>::twoPi * toneHz / (float) sampleRate);

        auto* const* data = buffer.getArrayOfWritePointers();
        const int numChannels = juce::jmin (buffer.getNumChannels(), (int) toneState.size());

        for (int i = 0; i < numSamples; ++i)
        {
            const float driveDb = maxDriveDb * mod[i];
            const float gain = juce::Decibels::decibelsToGain (driveDb);
            // Simple compensation: undo about half the added gain in dB.
            const float makeup = autoGain ? juce::Decibels::decibelsToGain (-driveDb * 0.5f) : 1.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float x = shape (data[ch][i] * gain, mode) * makeup;
                x = dcBlockers[(size_t) ch].process (x);
                auto& z = toneState[(size_t) ch];
                z = x + toneCoeff * (z - x);
                data[ch][i] = z * outGain;
            }
        }
    }

private:
    static float shape (float x, Mode mode) noexcept
    {
        switch (mode)
        {
            case Mode::hard:
                return juce::jlimit (-1.0f, 1.0f, x);

            case Mode::fold:
                // sin() folds the waveform back on itself once it passes +-1.
                return std::sin (x * juce::MathConstants<float>::halfPi);

            case Mode::tube:
                // Positive half saturates harder than the negative half. The
                // asymmetry adds even harmonics (and a DC offset, which the
                // DC blocker in processEffect() removes).
                return x >= 0.0f ? std::tanh (x * 1.2f) : std::tanh (x * 0.8f) * 1.1f;

            case Mode::soft:
            default:
                return std::tanh (x);
        }
    }

    /** Removes any DC offset (a constant shift) that asymmetric shaping adds. */
    struct DcBlocker
    {
        float x1 = 0.0f, y1 = 0.0f;
        float process (float x) noexcept
        {
            const float y = x - x1 + 0.995f * y1;
            x1 = x;
            y1 = y;
            return y;
        }
    };

    std::vector<float> toneState;
    std::vector<DcBlocker> dcBlockers;

    std::atomic<float>* modeParam = nullptr;
    std::atomic<float>* driveParam = nullptr;
    std::atomic<float>* toneParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* autoGainParam = nullptr;
};

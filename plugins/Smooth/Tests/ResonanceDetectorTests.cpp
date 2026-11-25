#include <juce_core/juce_core.h>
#include "Dsp/ResonanceDetector.h"

struct ResonanceDetectorTests : juce::UnitTest
{
    ResonanceDetectorTests() : juce::UnitTest ("Resonance detector", "Smooth") {}

    static constexpr int numBins = 1025;
    static constexpr float binHz = 48000.0f / 2048.0f;

    /** A flat spectrum at `levelDb` with a narrow peak at `peakBin`. */
    static std::vector<float> spectrum (float levelDb, int peakBin = -1, float peakDb = 0.0f)
    {
        std::vector<float> s ((size_t) numBins, levelDb);
        if (peakBin >= 0)
            for (int k = peakBin - 1; k <= peakBin + 1; ++k)
                s[(size_t) k] = levelDb + peakDb;
        return s;
    }

    void runTest() override
    {
        ResonanceDetector detector;
        detector.prepare (numBins, binHz);
        std::vector<float> target ((size_t) numBins);

        ResonanceDetector::Settings settings;
        settings.depth = 10.0f;
        settings.detail = 8.0f;
        detector.setSettings (settings);

        beginTest ("Soft mode cuts a resonance and leaves its surroundings alone");
        auto s = spectrum (-60.0f, 200, 18.0f);
        detector.process (s.data(), nullptr, 1.0f, target.data());
        expect (target[200] > 6.0f, "peak cut: " + juce::String (target[200]));
        expect (target[600] < 0.01f, "elsewhere: " + juce::String (target[600]));

        beginTest ("Soft mode ignores absolute level");
        auto quiet = spectrum (-80.0f, 200, 18.0f);
        std::vector<float> quietTarget ((size_t) numBins);
        detector.process (quiet.data(), nullptr, 1.0f, quietTarget.data());
        expectWithinAbsoluteError (quietTarget[200], target[200], 0.01f);

        beginTest ("Soft mode leaves a flat spectrum untouched; Hard mode cuts it if it's loud");
        auto loudFlat = spectrum (-10.0f);
        detector.process (loudFlat.data(), nullptr, 1.0f, target.data());
        expect (*std::max_element (target.begin(), target.end()) < 0.01f);
        settings.hardMode = true;
        detector.setSettings (settings);
        detector.process (loudFlat.data(), nullptr, 1.0f, target.data());
        expect (target[400] > 3.0f);

        beginTest ("Depth 0 does nothing; Max Cut limits the cut");
        settings.hardMode = false;
        settings.depth = 0.0f;
        detector.setSettings (settings);
        s = spectrum (-60.0f, 200, 30.0f);
        detector.process (s.data(), nullptr, 1.0f, target.data());
        expect (*std::max_element (target.begin(), target.end()) <= 0.0f);
        settings.depth = 20.0f;
        settings.maxCutDb = 4.0f;
        detector.setSettings (settings);
        detector.process (s.data(), nullptr, 1.0f, target.data());
        expect (*std::max_element (target.begin(), target.end()) <= 4.0f);

        beginTest ("Depth curve scale of 0 removes the cut");
        std::vector<float> zero ((size_t) numBins, 0.0f);
        detector.process (s.data(), zero.data(), 1.0f, target.data());
        expect (*std::max_element (target.begin(), target.end()) <= 0.0f);

        beginTest ("Lower Detail gives wider cuts");
        auto width = [&] (float detail)
        {
            settings.detail = detail;
            settings.maxCutDb = 36.0f;
            settings.depth = 10.0f;
            detector.setSettings (settings);
            auto peak = spectrum (-60.0f, 300, 18.0f);
            detector.process (peak.data(), nullptr, 1.0f, target.data());
            return (int) std::count_if (target.begin(), target.end(), [] (float v) { return v > 0.5f; });
        };
        expect (width (1.0f) > width (9.0f));

        beginTest ("Attack is faster than release");
        ReductionSmoother smoother;
        smoother.prepare (numBins, binHz);
        smoother.setSettings ({ 2.0f, 200.0f, 0.0f, 0.0f, 256.0f / 48000.0f });
        std::vector<float> on ((size_t) numBins, 10.0f), off ((size_t) numBins, 0.0f);
        for (int i = 0; i < 5; ++i)
            smoother.process (on.data());
        expect (smoother.get()[100] > 9.0f);
        for (int i = 0; i < 5; ++i)
            smoother.process (off.data());
        expect (smoother.get()[100] > 5.0f);

        beginTest ("Attack Tilt makes the highs react faster");
        smoother.reset();
        smoother.setSettings ({ 20.0f, 200.0f, 1.0f, 0.0f, 256.0f / 48000.0f });
        smoother.process (on.data());
        expect (smoother.get()[800] > smoother.get()[5]);
    }
};

static ResonanceDetectorTests resonanceDetectorTests;

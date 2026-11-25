#include <juce_dsp/juce_dsp.h>
#include "Dsp/SuppressorEngine.h"

/**
    End-to-end tests of the engine on real signals: a loud sine "resonance"
    sitting on top of noise.
*/
struct EngineTests : juce::UnitTest
{
    EngineTests() : juce::UnitTest ("Suppressor engine", "Smooth") {}

    static constexpr double sampleRate = 48000.0;
    static constexpr int blockSize = 256;

    /** Runs `seconds` of noise + a 2 kHz sine through the engine.
        Returns the output (and the matching dry) for channel 0. */
    struct Result { std::vector<float> in, out, dry; };

    static Result run (SuppressorEngine::Settings settings, float seconds = 1.5f, int numChannels = 2,
                       const DepthCurve::Bands& bands = {})
    {
        SuppressorEngine engine;
        engine.applySettings (settings);
        engine.setDepthCurve (bands);
        engine.prepare (sampleRate, numChannels);

        juce::Random rng (3);
        juce::AudioBuffer<float> audio (numChannels, blockSize), dry (numChannels, blockSize);
        Result r;
        const int total = (int) (seconds * sampleRate);
        for (int start = 0; start < total; start += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float n = (float) (start + i);
                const float x = 0.05f * (rng.nextFloat() * 2.0f - 1.0f)
                              + 0.5f * std::sin (juce::MathConstants<float>::twoPi * 2000.0f * n / (float) sampleRate);
                for (int ch = 0; ch < numChannels; ++ch)
                    audio.setSample (ch, i, x);
                r.in.push_back (x);
            }
            engine.process (audio.getArrayOfWritePointers(), audio.getArrayOfWritePointers(),
                            dry.getArrayOfWritePointers(), blockSize);
            for (int i = 0; i < blockSize; ++i)
            {
                r.out.push_back (audio.getSample (0, i));
                r.dry.push_back (dry.getSample (0, i));
            }
        }
        return r;
    }

    /** Level of the 2 kHz component in the last half second (Goertzel). */
    static float levelAt2k (const std::vector<float>& x)
    {
        const int n = (int) sampleRate / 2;
        const auto start = x.size() - (size_t) n;
        const double w = juce::MathConstants<double>::twoPi * 2000.0 / sampleRate;
        double s1 = 0, s2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const double s = x[start + (size_t) i] + 2.0 * std::cos (w) * s1 - s2;
            s2 = s1;
            s1 = s;
        }
        const double power = s1 * s1 + s2 * s2 - 2.0 * std::cos (w) * s1 * s2;
        return Spectral::gainToDb ((float) (2.0 * std::sqrt (power) / n));
    }

    void runTest() override
    {
        SuppressorEngine::Settings settings;
        settings.detector.depth = 10.0f;
        settings.detector.detail = 7.0f;

        beginTest ("Latency: lookahead, plus half the filter in linear phase, zero in low latency");
        {
            SuppressorEngine e;
            e.prepare (sampleRate, 2);
            e.applySettings (settings);
            expectEquals (e.getLatencySamples(), 1024);
            settings.linearPhase = true;
            e.applySettings (settings);
            expectEquals (e.getLatencySamples(), 1024 + 512);
            settings.lowLatency = true;
            e.applySettings (settings);
            expectEquals (e.getLatencySamples(), 0);
            settings.linearPhase = settings.lowLatency = false;
        }

        beginTest ("The dry output is the input delayed by the latency");
        {
            auto r = run (settings, 0.2f);
            bool aligned = true;
            for (size_t i = 1024; i < r.in.size(); ++i)
                aligned = aligned && std::abs (r.dry[i] - r.in[i - 1024]) < 1.0e-6f;
            expect (aligned);
        }

        beginTest ("Depth 0 passes the signal through unchanged");
        {
            auto s = settings;
            s.detector.depth = 0.0f;
            auto r = run (s, 0.3f);
            float maxDiff = 0.0f;
            for (size_t i = 0; i < r.out.size(); ++i)
                maxDiff = juce::jmax (maxDiff, std::abs (r.out[i] - r.dry[i]));
            expect (maxDiff < 1.0e-5f, juce::String (maxDiff));
        }

        for (int mode = 0; mode < 4; ++mode)
        {
            auto s = settings;
            s.linearPhase = mode == 1;
            s.lowLatency = mode == 2;
            s.quality = mode == 3 ? 2 : 0;
            static const char* names[] = { "minimum phase", "linear phase", "low latency", "ultra quality" };
            beginTest (juce::String ("The resonance is reduced (") + names[mode] + ")");
            auto r = run (s);
            const float before = levelAt2k (r.dry), after = levelAt2k (r.out);
            expect (before - after > 6.0f, "reduction " + juce::String (before - after) + " dB");
            logMessage ("    reduction " + juce::String (before - after) + " dB");
            bool finite = true;
            for (auto v : r.out)
                finite = finite && std::isfinite (v);
            expect (finite);
        }

        beginTest ("Hard mode cuts harder than Soft at the same depth");
        {
            auto soft = run (settings);
            auto s = settings;
            s.detector.hardMode = true;
            auto hard = run (s);
            expect (levelAt2k (hard.out) < levelAt2k (soft.out));
        }

        beginTest ("Max Cut limits the reduction");
        {
            auto s = settings;
            s.detector.depth = 20.0f;
            s.detector.maxCutDb = 3.0f;
            auto r = run (s);
            expect (levelAt2k (r.dry) - levelAt2k (r.out) < 3.5f);
        }

        beginTest ("Stereo Focus fully on channel 1 leaves channel 0 alone");
        {
            auto s = settings;
            s.focus = 1.0f;
            auto r = run (s, 0.6f);
            float maxDiff = 0.0f;
            for (size_t i = 0; i < r.out.size(); ++i)
                maxDiff = juce::jmax (maxDiff, std::abs (r.out[i] - r.dry[i]));
            expect (maxDiff < 1.0e-5f);
        }

        beginTest ("A sidechain decides what gets cut");
        {
            // Audio = noise only; detection = a 2 kHz sine. The noise around
            // 2 kHz should be carved out even though the audio has no peak there.
            SuppressorEngine engine;
            auto s = settings;
            s.detector.hardMode = true;
            engine.applySettings (s);
            engine.prepare (sampleRate, 1);
            juce::Random rng (5);
            juce::AudioBuffer<float> audio (1, blockSize), dry (1, blockSize), side (1, blockSize);
            std::vector<float> out, dryOut;
            for (int start = 0; start < (int) sampleRate; start += blockSize)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    audio.setSample (0, i, 0.3f * (rng.nextFloat() * 2.0f - 1.0f));
                    side.setSample (0, i, 0.5f * std::sin (juce::MathConstants<float>::twoPi * 2000.0f * (float) (start + i) / (float) sampleRate));
                }
                engine.process (audio.getArrayOfWritePointers(), side.getArrayOfReadPointers(), dry.getArrayOfWritePointers(), blockSize);
                for (int i = 0; i < blockSize; ++i)
                {
                    out.push_back (audio.getSample (0, i));
                    dryOut.push_back (dry.getSample (0, i));
                }
            }
            expect (levelAt2k (dryOut) - levelAt2k (out) > 3.0f);
        }

        beginTest ("The depth curve can switch suppression off in a region");
        {
            DepthCurve::Bands bands {};
            bands[0].active = true;
            bands[0].type = DepthCurve::BandType::lowCut;   // no suppression below 5 kHz
            bands[0].freq = 5000.0f;
            bands[0].width = 0.5f;
            auto r = run (settings, 1.0f, 2, bands);
            expect (levelAt2k (r.dry) - levelAt2k (r.out) < 0.5f);
        }

        beginTest ("Mono works");
        {
            auto r = run (settings, 1.0f, 1);
            expect (levelAt2k (r.dry) - levelAt2k (r.out) > 6.0f);
        }
    }
};

static EngineTests engineTests;

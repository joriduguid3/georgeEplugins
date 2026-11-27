#include <juce_dsp/juce_dsp.h>
#include "Dsp/StereoTools.h"
#include "Dsp/SeparationEngine.h"

struct StereoTests : juce::UnitTest
{
    StereoTests() : juce::UnitTest ("Stereo and Balance", "CLXSH") {}

    void runTest() override
    {
        beginTest ("Balance shares the reduction between the two channels");
        auto a = StereoTools::channelAmounts (0.0f);
        expectEquals (a[0], 1.0f); expectEquals (a[1], 1.0f);
        a = StereoTools::channelAmounts (-1.0f);
        expectEquals (a[0], 1.0f); expectEquals (a[1], 0.0f);
        a = StereoTools::channelAmounts (0.5f);
        expectEquals (a[0], 0.5f); expectEquals (a[1], 1.0f);

        beginTest ("M/S encode then decode gives back the original");
        juce::Random rng (1);
        std::vector<float> l (256), r (256), l0, r0;
        for (size_t i = 0; i < l.size(); ++i) { l[i] = rng.nextFloat() - 0.5f; r[i] = rng.nextFloat() - 0.5f; }
        l0 = l; r0 = r;
        StereoTools::encodeMidSide (l.data(), r.data(), 256);
        expectWithinAbsoluteError (l[10], 0.5f * (l0[10] + r0[10]), 1.0e-6f);
        StereoTools::decodeMidSide (l.data(), r.data(), 256);
        for (size_t i = 0; i < l.size(); ++i)
        {
            expectWithinAbsoluteError (l[i], l0[i], 1.0e-6f);
            expectWithinAbsoluteError (r[i], r0[i], 1.0e-6f);
        }

        beginTest ("M/S with Balance on Mid: a centred tone is cut, a side-only tone is not");
        {
            constexpr double sr = 48000.0;
            SeparationEngine engine;
            SeparationEngine::Settings s;
            s.content = ContentProfiles::vocals;
            s.reductionDb = 12.0f;
            s.channelAmount = StereoTools::channelAmounts (-1.0f);   // Mid only
            engine.applySettings (s);
            engine.prepare (sr, 2);

            // Main: 2 kHz in the centre (L = R) + 2.5 kHz only in the sides (L = -R)
            const int block = 256, total = (int) (1.5 * sr);
            juce::AudioBuffer<float> main (2, block), dry (2, block);
            std::vector<float> sc ((size_t) block), outL, outR;
            for (int start = 0; start < total; start += block)
            {
                for (int i = 0; i < block; ++i)
                {
                    const double t = (start + i) / sr;
                    const float centre = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 2000.0 * t);
                    const float side = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 2500.0 * t);
                    main.setSample (0, i, centre + side);
                    main.setSample (1, i, centre - side);
                    sc[(size_t) i] = 0.3f * (float) (std::sin (juce::MathConstants<double>::twoPi * 2000.0 * t)
                                                     + std::sin (juce::MathConstants<double>::twoPi * 2500.0 * t));
                }
                StereoTools::encodeMidSide (main.getWritePointer (0), main.getWritePointer (1), block);
                engine.process (main.getArrayOfWritePointers(), sc.data(), dry.getArrayOfWritePointers(), block);
                StereoTools::decodeMidSide (main.getWritePointer (0), main.getWritePointer (1), block);
                for (int i = 0; i < block; ++i)
                {
                    outL.push_back (main.getSample (0, i));
                    outR.push_back (main.getSample (1, i));
                }
            }

            // Mid = (L+R)/2 holds the centre tone, Side = (L-R)/2 the side tone
            std::vector<float> mid, side;
            for (size_t i = 0; i < outL.size(); ++i)
            {
                mid.push_back (0.5f * (outL[i] + outR[i]));
                side.push_back (0.5f * (outL[i] - outR[i]));
            }
            auto rms = [&] (const std::vector<float>& x)
            {
                double sum = 0;
                for (size_t i = x.size() / 2; i < x.size(); ++i) sum += x[i] * x[i];
                return juce::Decibels::gainToDecibels ((float) std::sqrt (sum / (double) (x.size() / 2)) * std::sqrt (2.0f) / 0.3f);
            };
            logMessage ("centre tone " + juce::String (rms (mid), 1) + " dB, side tone " + juce::String (rms (side), 1) + " dB");
            expectLessThan (rms (mid), -6.0f, "centre (mid) reduced");
            expectGreaterThan (rms (side), -0.5f, "sides untouched");
        }
    }
};

static StereoTests stereoTests;

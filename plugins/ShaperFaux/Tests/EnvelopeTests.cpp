#include "Modulation/EnvelopeFollower.h"
#include "Modulation/TransientDetector.h"

struct EnvelopeTests : juce::UnitTest
{
    EnvelopeTests() : juce::UnitTest ("Envelope & transients", "ShaperFaux") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;

        beginTest ("Envelope rises with loud input and falls in silence");
        {
            EnvelopeFollower env;
            env.prepare (sr);
            for (int i = 0; i < 4800; ++i)
                env.process (i % 2 == 0 ? 0.9f : -0.9f);
            expectGreaterThan (env.getValue(), 0.9f);

            for (int i = 0; i < 48000; ++i)
                env.process (0.0f);
            expectLessThan (env.getValue(), 0.05f);
        }

        beginTest ("Silence reads as zero");
        {
            EnvelopeFollower env;
            env.prepare (sr);
            expectEquals (env.process (0.0f), 0.0f);
        }

        beginTest ("Transient detector fires once per hit");
        {
            TransientDetector det;
            det.prepare (sr);
            det.setThreshold (0.3f);

            int hits = 0;
            for (int beat = 0; beat < 4; ++beat)
            {
                for (int i = 0; i < 12000; ++i)   // 250 ms per beat
                {
                    // A short decaying burst at the start of each beat
                    const float decay = std::exp (-(float) i / 800.0f);
                    const float sample = (i % 2 == 0 ? 1.0f : -1.0f) * decay;
                    if (det.process (sample))
                        ++hits;
                }
            }
            expectEquals (hits, 4);
        }

        beginTest ("Steady signal does not trigger repeatedly");
        {
            TransientDetector det;
            det.prepare (sr);
            int hits = 0;
            for (int i = 0; i < 48000; ++i)
                if (det.process (0.5f * std::sin ((float) i * 0.05f)))
                    ++hits;
            expectLessOrEqual (hits, 1);   // only the very first onset
        }
    }
};

static EnvelopeTests envelopeTests;

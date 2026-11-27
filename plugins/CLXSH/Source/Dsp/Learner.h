#pragma once

#include "LogBands.h"

/**
    Learn: listens to both signals for a few seconds and works out WHERE they
    clash, as a profile (0..1 per analysis band) that then replaces the
    content type's generic curve.

    While learning, every STFT frame in which the sidechain is actually
    playing (louder than -60 dB) is averaged, for the sidechain and for the
    main signal. Silence doesn't count, so you can start Learn before the
    vocal comes in. After 6 s of sidechain it finishes by itself (or you can
    stop it early, after at least 1 s).

    The profile is the "frequency masking" estimate:

      importance  where the sidechain has its energy (within 30 dB of its
                  loudest region), weighted by the content type's curve,
                  so e.g. mic rumble on a vocal doesn't count
      overlap     where the main signal ALSO has energy (within 40 dB of its
                  loudest region): that's where the two compete
      profile     importance x (25 % + 75 % overlap), smoothed by 1/6 octave
                  and scaled so its highest point is 1

    About the "AI": this is a deterministic spectral analysis (no trained
    neural network, nothing leaves your computer). It does the job the
    product description gives the analysis engine: find the conflicting
    frequencies so you don't have to.

    Audio thread only (no allocation).
*/
class Learner
{
public:
    using Curve = LogBands::Curve;

    static constexpr float targetSeconds = 6.0f;      // of sidechain actually playing
    static constexpr float minSeconds = 1.0f;          // needed to stop early
    static constexpr float presenceThresholdDb = -60.0f;

    void start() noexcept
    {
        scSum.fill (0.0f);
        mainSum.fill (0.0f);
        heardSeconds = 0.0f;
        frames = 0;
        active = true;
    }

    void cancel() noexcept { active = false; }

    bool isActive() const noexcept { return active; }
    float getProgress() const noexcept { return juce::jlimit (0.0f, 1.0f, heardSeconds / targetSeconds); }

    /** Adds one frame (band levels in dB). Returns true when learning has
        just finished and a profile is ready in getResult(). */
    bool addFrame (const Curve& scDb, const Curve& mainDb, float frameSeconds, const Curve& weighting) noexcept
    {
        if (! active)
            return false;

        float total = 0.0f;
        for (auto db : scDb)
            total += fromDb (db);
        if (10.0f * std::log10 (total + 1.0e-12f) < presenceThresholdDb)
            return false;   // sidechain silent: wait for it

        for (size_t k = 0; k < scSum.size(); ++k)
        {
            scSum[k] += fromDb (scDb[k]);
            mainSum[k] += fromDb (mainDb[k]);
        }
        ++frames;
        heardSeconds += frameSeconds;

        if (heardSeconds >= targetSeconds)
            return finish (weighting);
        return false;
    }

    /** Stop now and use what was heard. False (and nothing changes) if less
        than minSeconds of sidechain was heard. */
    bool finish (const Curve& weighting) noexcept
    {
        if (! active)
            return false;
        active = false;
        if (heardSeconds < minSeconds || frames == 0)
            return false;

        Curve scAvg, mainAvg;
        for (size_t k = 0; k < scAvg.size(); ++k)
        {
            scAvg[k] = toDb (scSum[k] / (float) frames);
            mainAvg[k] = toDb (mainSum[k] / (float) frames);
        }
        return computeProfile (scAvg, mainAvg, weighting, result);
    }

    const Curve& getResult() const noexcept { return result; }

    /** The masking estimate described above. Returns false if the sidechain
        had no usable energy in the weighted region. */
    static bool computeProfile (const Curve& scDb, const Curve& mainDb, const Curve& weighting, Curve& out) noexcept
    {
        const auto sc = LogBands::smoothDb (scDb, 1.0f / 3.0f);
        const auto main = LogBands::smoothDb (mainDb, 1.0f / 3.0f);

        float scMax = -200.0f, mainMax = -200.0f;
        for (size_t k = 0; k < sc.size(); ++k)
        {
            if (weighting[k] > 0.05f)
                scMax = juce::jmax (scMax, sc[k]);
            mainMax = juce::jmax (mainMax, main[k]);
        }
        if (scMax < presenceThresholdDb - 20.0f)
            return false;
        const bool mainPresent = mainMax > presenceThresholdDb - 20.0f;

        Curve profile;
        for (size_t k = 0; k < profile.size(); ++k)
        {
            const float importance = juce::jlimit (0.0f, 1.0f, (sc[k] - (scMax - 30.0f)) / 30.0f) * weighting[k];
            const float overlap = mainPresent ? juce::jlimit (0.0f, 1.0f, (main[k] - (mainMax - 40.0f)) / 40.0f) : 1.0f;
            profile[k] = importance * (0.25f + 0.75f * overlap);
        }
        profile = LogBands::smooth (profile, 1.0f / 6.0f);

        float peak = 0.0f;
        for (auto v : profile)
            peak = juce::jmax (peak, v);
        if (peak < 1.0e-4f)
            return false;
        for (size_t k = 0; k < profile.size(); ++k)
            out[k] = profile[k] / peak;
        return true;
    }

private:
    static float fromDb (float db) noexcept { return std::pow (10.0f, db * 0.1f); }
    static float toDb (float p) noexcept    { return 10.0f * std::log10 (p + 1.0e-12f); }

    Curve scSum {}, mainSum {}, result {};
    float heardSeconds = 0.0f;
    int frames = 0;
    bool active = false;
};

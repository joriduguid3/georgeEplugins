#pragma once

#include "SpectralTools.h"

/**
    Decides, for one analysis frame, how many dB each FFT bin should be cut.

    Input:  the detection spectrum in dB (one value per bin).
    Output: the *target* reduction in dB per bin (0 = leave alone, positive = cut).

    Two algorithms, chosen by the Mode switch:

    Soft  "Is this frequency sticking out from its neighbours?"
          The spectrum is smoothed over a wide window to get its overall shape
          (the "envelope"). A resonance is whatever rises above that envelope.
          Because it compares the signal with itself, it behaves the same at
          -30 dBFS and at -6 dBFS: an adaptive threshold.

    Hard  "Is this frequency simply too loud?"
          Compares each bin (pink-weighted, so the naturally louder lows don't
          dominate) against a fixed internal threshold set by Depth. Loud
          harmonics get cut even if their neighbours are just as loud, which
          allows heavier, more creative processing.

    In both modes the excess is then spread across frequency with a window
    set by Detail: low Detail = wide, gentle cuts; high Detail = narrow,
    surgical notches. Finally the depth curve scales the result per bin and
    Max Cut limits it.

    Allocates only in prepare(); process() is real-time safe.
*/
class ResonanceDetector
{
public:
    struct Settings
    {
        bool hardMode = false;
        float depth = 6.0f;          // 0..20
        float detail = 5.0f;         // 0..10
        float detailTilt = 0.0f;     // -1..1, + = more detail in the highs
        float maxCutDb = 18.0f;

        bool operator== (const Settings& o) const
        {
            return hardMode == o.hardMode && juce::exactlyEqual (depth, o.depth) && juce::exactlyEqual (detail, o.detail)
                && juce::exactlyEqual (detailTilt, o.detailTilt) && juce::exactlyEqual (maxCutDb, o.maxCutDb);
        }
    };

    void prepare (int numBinsToUse, float binHzToUse)
    {
        numBins = numBinsToUse;
        binHz = binHzToUse;
        envelopeSmoother.prepare (numBins);
        excessSmoother.prepare (numBins);
        envelope.assign ((size_t) numBins, 0.0f);
        excess.assign ((size_t) numBins, 0.0f);
        smoothedExcess.assign ((size_t) numBins, 0.0f);
        pinkWeight.assign ((size_t) numBins, 0.0f);
        for (int k = 0; k < numBins; ++k)
            pinkWeight[(size_t) k] = 3.0f * std::log2 (juce::jmax (binFrequency (k), Spectral::minHz) / 1000.0f);
        widthsValid = false;
    }

    void setSettings (const Settings& s)
    {
        if (widthsValid && juce::exactlyEqual (s.detail, settings.detail) && juce::exactlyEqual (s.detailTilt, settings.detailTilt))
        {
            settings = s;
            return;
        }

        settings = s;
        widthsValid = true;

        // Detail 0..1 per bin, shifted by Detail Tilt across the spectrum.
        auto detailAt = [this] (int k)
        {
            const float d = settings.detail / 10.0f + settings.detailTilt * 0.5f * Spectral::tiltPosition (binFrequency (k));
            return juce::jlimit (0.0f, 1.0f, d);
        };
        // Envelope: 2 octaves wide (broad build-ups) .. 1/2 octave (sharp peaks)
        envelopeSmoother.setWidths ([&] (int k) { return 2.0f * std::pow (0.25f, detailAt (k)); });
        // Cut width: 1/2 octave .. 1/24 octave
        excessSmoother.setWidths ([&] (int k) { return 0.5f * std::pow (1.0f / 12.0f, detailAt (k)); });
    }

    const Settings& getSettings() const noexcept { return settings; }

    /** spectrumDb: detection level per bin.
        curveScale: per-bin multiplier from the depth curve (nullptr = 1).
        amount:     extra overall multiplier (Stereo Focus), 0..1.
        targetDb:   receives the wanted reduction (>= 0 dB) per bin. */
    void process (const float* spectrumDb, const float* curveScale, float amount, float* targetDb) noexcept
    {
        const float depth = settings.depth;
        if (depth <= 0.0f || amount <= 0.0f)
        {
            std::fill (targetDb, targetDb + numBins, 0.0f);
            return;
        }

        constexpr float silenceDb = -100.0f;   // ignore bins that are basically silent

        if (! settings.hardMode)
        {
            envelopeSmoother.process (spectrumDb, envelope.data());
            const float threshold = juce::jmax (0.0f, 6.0f - depth * 0.5f);   // dB above the envelope
            const float ratio = depth / 10.0f;                                  // 1 = flatten to the envelope
            for (int k = 0; k < numBins; ++k)
            {
                const float prominence = spectrumDb[k] - envelope[(size_t) k];
                excess[(size_t) k] = spectrumDb[k] < silenceDb ? 0.0f : juce::jmax (0.0f, prominence - threshold) * ratio;
            }
        }
        else
        {
            const float threshold = -20.0f - depth * 2.5f;                  // dBFS per bin, pink-weighted
            const float ratio = (0.5f + depth / 40.0f) * juce::jmin (1.0f, depth / 2.0f);
            for (int k = 0; k < numBins; ++k)
            {
                const float level = spectrumDb[k] + pinkWeight[(size_t) k];
                excess[(size_t) k] = spectrumDb[k] < silenceDb ? 0.0f : juce::jmax (0.0f, level - threshold) * ratio;
            }
        }

        // Spread the excess across the Detail window. A plain average would
        // water down a narrow peak (a 3-bin resonance averaged over 11 bins
        // loses most of its depth), so we average the 4th power and take the
        // 4th root: a "power mean" that keeps peaks deep but still widens them.
        for (auto& e : excess)
            e = (e * e) * (e * e);
        excessSmoother.process (excess.data(), smoothedExcess.data());
        for (auto& e : smoothedExcess)
            e = std::sqrt (std::sqrt (juce::jmax (0.0f, e)));

        const float maxCut = settings.maxCutDb;
        const int firstBin = (int) std::ceil (Spectral::minHz / binHz);
        for (int k = 0; k < numBins; ++k)
        {
            float r = smoothedExcess[(size_t) k] * amount;
            if (curveScale != nullptr)
                r *= curveScale[k];
            targetDb[k] = k < firstBin ? 0.0f : juce::jlimit (0.0f, maxCut, r);
        }
    }

    float binFrequency (int k) const noexcept { return (float) k * binHz; }

private:
    int numBins = 0;
    float binHz = 1.0f;
    Settings settings;
    bool widthsValid = false;

    Spectral::OctaveSmoother envelopeSmoother, excessSmoother;
    std::vector<float> envelope, excess, smoothedExcess, pinkWeight;
};

//==============================================================================
/**
    Gives the per-bin reduction its Attack and Release behaviour.

    Each bin has its own one-pole smoother: when the target cut grows, it moves
    towards it with the attack time; when it shrinks, with the release time.
    Attack/Release Tilt make those times different in the lows and highs
    (e.g. slower attack in the bass keeps kick punch while highs react fast).

    One instance per channel (it holds state). Allocates only in prepare().
*/
class ReductionSmoother
{
public:
    struct Settings
    {
        float attackMs = 5.0f, releaseMs = 80.0f;
        float attackTilt = 0.0f, releaseTilt = 0.0f;   // -1..1, + = faster in the highs
        float hopSeconds = 0.01f;

        bool operator== (const Settings& o) const
        {
            return juce::exactlyEqual (attackMs, o.attackMs) && juce::exactlyEqual (releaseMs, o.releaseMs)
                && juce::exactlyEqual (attackTilt, o.attackTilt) && juce::exactlyEqual (releaseTilt, o.releaseTilt)
                && juce::exactlyEqual (hopSeconds, o.hopSeconds);
        }
    };

    void prepare (int numBinsToUse, float binHzToUse)
    {
        numBins = numBinsToUse;
        binHz = binHzToUse;
        state.assign ((size_t) numBins, 0.0f);
        attackCoef.assign ((size_t) numBins, 0.0f);
        releaseCoef.assign ((size_t) numBins, 0.0f);
        coefficientsValid = false;
    }

    void reset() { std::fill (state.begin(), state.end(), 0.0f); }

    void setSettings (const Settings& s)
    {
        if (coefficientsValid && s == settings)
            return;
        settings = s;
        coefficientsValid = true;

        for (int k = 0; k < numBins; ++k)
        {
            const float pos = Spectral::tiltPosition ((float) k * binHz);
            // Tilt +100% makes the highs 4x faster and the lows 4x slower.
            const float attackSec  = settings.attackMs  * 0.001f * std::pow (4.0f, -settings.attackTilt * pos);
            const float releaseSec = settings.releaseMs * 0.001f * std::pow (4.0f, -settings.releaseTilt * pos);
            attackCoef[(size_t) k]  = std::exp (-settings.hopSeconds / juce::jmax (1.0e-5f, attackSec));
            releaseCoef[(size_t) k] = std::exp (-settings.hopSeconds / juce::jmax (1.0e-5f, releaseSec));
        }
    }

    /** Moves the state towards targetDb; the result is available via get(). */
    void process (const float* targetDb) noexcept
    {
        for (int k = 0; k < numBins; ++k)
        {
            auto& s = state[(size_t) k];
            const float t = targetDb[k];
            const float c = t > s ? attackCoef[(size_t) k] : releaseCoef[(size_t) k];
            s = t + c * (s - t);
        }
    }

    const float* get() const noexcept { return state.data(); }
    float* getMutable() noexcept { return state.data(); }

private:
    int numBins = 0;
    float binHz = 1.0f;
    Settings settings;
    bool coefficientsValid = false;
    std::vector<float> state, attackCoef, releaseCoef;
};

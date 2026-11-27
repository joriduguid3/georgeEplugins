#pragma once

#include "Stft.h"
#include "LogBands.h"
#include "ContentProfiles.h"
#include "Learner.h"
#include <cstring>

/**
    The heart of CLXSH: listens to the sidechain and carves matching space
    out of the main signal, frequency by frequency.

    Every STFT frame (about every 10 ms):

      1. Measure the sidechain (and the main signal, for the display and for
         Learn) on the 120-band log grid, in dB.
      2. Activity, 0..1 per band: how much the sidechain is "there" right now.
           Dynamic mode: per band. A band is active when the sidechain is
             loud there compared with its recent loudest band (fully within
             12 dB, fading out by 36 dB below) and loud enough in absolute
             terms. So cuts follow the sidechain note by note, frequency by
             frequency, and stop when it stops.
           Steady mode: one value for all bands: is the sidechain playing at
             all (with a 2 s hold)? The learned profile is then applied as a
             steady cut while the part plays, without pumping.
         (While Learn is running, the measurements also go to the Learner.)
      3. Conflict = profile x activity. The profile (0..1 per band) is the
         content type's curve until Learn has run, then the learned one.
      4. Precision shapes the conflict curve: low precision spreads it out
         (up to ~2 octaves wide, smooth and transparent), high precision
         narrows and sharpens it (down to ~1/8 octave, surgical).
      5. Target reduction (dB) = Master Reduction x band amount (Low,
         Low-Mid, High-Mid, High, blended across the crossovers) x conflict.
      6. Attack/Release move the actual reduction towards the target.
      7. The reduction (per main channel, scaled by that channel's amount
         from Balance) becomes a gain per FFT bin, applied to the spectrum.

    The output (and the dry copy for Delta / Bypass) is delayed by the FFT
    size: see Stft.h. The engine never allocates in process().
*/
class SeparationEngine
{
public:
    static constexpr int maxChannels = Stft::maxChannels;
    static constexpr float maxReductionDb = 30.0f;
    using Curve = LogBands::Curve;

    struct Settings
    {
        int content = ContentProfiles::vocals;
        bool steady = false;
        float reductionDb = 6.0f;
        float precision = 0.5f;           // 0..1
        float attackMs = 10.0f, releaseMs = 150.0f;
        std::array<float, LogBands::numUserBands> bandAmounts { 1.0f, 1.0f, 1.0f, 1.0f };
        std::array<float, 3> crossovers { 120.0f, 800.0f, 5000.0f };
        std::array<float, maxChannels> channelAmount { 1.0f, 1.0f };   // from Balance
    };

    /** FFT size grows with the sample rate so the frequency resolution (and
        the time per frame) stays about the same: 2048 up to 48 kHz. */
    static int fftOrderFor (double sampleRate)
    {
        return sampleRate <= 50000.0 ? 11 : (sampleRate <= 100000.0 ? 12 : 13);
    }

    //==========================================================================
    void prepare (double newSampleRate, int numMainChannels)
    {
        sampleRate = newSampleRate;
        numMain = juce::jlimit (1, maxChannels, numMainChannels);
        stft.prepare (fftOrderFor (sampleRate), numMain, 1);
        binMap.prepare (sampleRate, stft.getFftSize());
        binPower.assign ((size_t) stft.getNumBins(), 0.0f);
        binReduction.assign ((size_t) stft.getNumBins(), 0.0f);

        const int latency = stft.getLatencySamples();
        for (auto& d : dryDelay)
            d.assign ((size_t) latency, 0.0f);

        hopSeconds = (float) stft.getHopSize() / (float) sampleRate;
        for (int t = 0; t < ContentProfiles::numTypes; ++t)   // (allocates, so not on the audio thread)
            contentCurves[(size_t) t] = ContentProfiles::weighting (t);
        settingsChanged = true;
        reset();
    }

    void reset()
    {
        stft.reset();
        for (auto& d : dryDelay)
            std::fill (d.begin(), d.end(), 0.0f);
        dryPos = 0;
        reduction.fill (0.0f);
        scReferenceDb = -120.0f;
        scDb.fill (-120.0f);
        mainDb.fill (-120.0f);
        presence = 0.0f;
        holdSeconds = 0.0f;
    }

    /** Audio thread, once per block. Cheap when nothing changed. */
    void applySettings (const Settings& s)
    {
        const bool shapeChanged = s.content != settings.content
                                  || std::memcmp (&s.precision, &settings.precision, sizeof (float)) != 0
                                  || std::memcmp (s.bandAmounts.data(), settings.bandAmounts.data(), sizeof (s.bandAmounts)) != 0
                                  || std::memcmp (s.crossovers.data(), settings.crossovers.data(), sizeof (s.crossovers)) != 0;
        settings = s;
        if (shapeChanged)
            settingsChanged = true;
    }

    /** The profile to use instead of the content type's curve (after Learn).
        Pass nullptr to go back to the content curve. Audio thread. */
    void setLearnedProfile (const Curve* newProfile)
    {
        hasLearnedProfile = newProfile != nullptr;
        if (newProfile != nullptr)
            learnedProfile = *newProfile;
        updateShape();
    }

    //==========================================================================
    // Learn (audio thread). When learning finishes, the new profile is used
    // straight away and getLearnCount() goes up by one.
    void startLearning() noexcept   { learner.start(); }
    void cancelLearning() noexcept  { learner.cancel(); }
    void finishLearning() noexcept  { if (learner.finish (contentWeighting())) useLearnedResult(); }
    bool isLearning() const noexcept { return learner.isActive(); }
    float getLearnProgress() const noexcept { return learner.getProgress(); }
    int getLearnCount() const noexcept { return learnCount; }

    /** The learned profile, if there is one (copy it on the audio thread). */
    const Curve& getLearnedProfile() const noexcept { return learnedProfile; }

    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }
    int getFftSize() const noexcept { return stft.getFftSize(); }

    /** The profile in use right now (content curve or learned). */
    const Curve& getProfile() const noexcept { return profile; }
    bool isUsingLearnedProfile() const noexcept { return hasLearnedProfile; }

    // Latest analysis, for the display (read on the audio thread after process()).
    const Curve& getReductionDb() const noexcept { return reduction; }
    const Curve& getSidechainDb() const noexcept { return scDb; }
    const Curve& getMainDb() const noexcept { return mainDb; }
    int getFrameCount() const noexcept { return frameCount; }

    /**
        Processes n samples in place.
          main:      the main channels (numMain), become the processed output
          sidechain: one mono sidechain channel, or nullptr if there is none
          dry:       receives the main input delayed by the latency (for Delta,
                     Bypass and Mix), numMain channels of n samples
    */
    void process (float* const* main, const float* sidechain, float* const* dry, int n) noexcept
    {
        // Dry copy, delayed by the same latency as the processed signal
        const int latency = (int) dryDelay[0].size();
        for (int ch = 0; ch < numMain; ++ch)
        {
            auto& d = dryDelay[(size_t) ch];
            int pos = dryPos;
            for (int i = 0; i < n; ++i)
            {
                dry[ch][i] = d[(size_t) pos];
                d[(size_t) pos] = main[ch][i];
                if (++pos == latency) pos = 0;
            }
        }
        dryPos = (dryPos + n) % latency;

        const float* analysis[] = { sidechain };
        haveSidechain = sidechain != nullptr;
        stft.process (main, analysis, n, [this] (Stft& s) { processFrame (s); });
    }

private:
    void updateShape()
    {
        settingsChanged = false;
        profile = hasLearnedProfile ? learnedProfile : contentWeighting();
        bandCurve = LogBands::userBandCurve (settings.bandAmounts, settings.crossovers);

        // Precision 0 -> 2 octaves wide, 1 -> 1/8 octave. Sharpening exponent 1..3.
        smoothingOctaves = 2.0f * std::pow (1.0f / 16.0f, juce::jlimit (0.0f, 1.0f, settings.precision));
        sharpness = 1.0f + 2.0f * juce::jlimit (0.0f, 1.0f, settings.precision);
    }

    const Curve& contentWeighting() const noexcept
    {
        return contentCurves[(size_t) juce::jlimit (0, ContentProfiles::numTypes - 1, settings.content)];
    }

    void useLearnedResult() noexcept
    {
        setLearnedProfile (&learner.getResult());
        ++learnCount;
    }

    static float toDb (float power) noexcept { return 10.0f * std::log10 (power + 1.0e-12f); }

    void measure (Stft& s, int firstChannel, int numChannels, Curve& outDb) noexcept
    {
        // Scale so a full-scale sine reads about 0 dB in its band.
        const float norm = juce::square (juce::MathConstants<float>::pi / (float) s.getFftSize()) * 2.0f;
        std::fill (binPower.begin(), binPower.end(), 0.0f);
        for (int ch = firstChannel; ch < firstChannel + numChannels; ++ch)
        {
            const auto* spec = s.spectrum (ch);
            for (int k = 0; k < s.getNumBins(); ++k)
                binPower[(size_t) k] += std::norm (spec[k]) * norm / (float) numChannels;
        }
        Curve energy;
        binMap.bandEnergy (binPower.data(), energy);
        for (int k = 0; k < LogBands::numBands; ++k)
            outDb[(size_t) k] = toDb (energy[(size_t) k]);
    }

    void processFrame (Stft& s) noexcept
    {
        if (settingsChanged)
            updateShape();
        ++frameCount;

        // 1. Measure
        measure (s, 0, numMain, mainDb);
        if (haveSidechain)
            measure (s, numMain, 1, scDb);
        else
            scDb.fill (-120.0f);

        if (learner.addFrame (scDb, mainDb, hopSeconds, contentWeighting()))
            useLearnedResult();

        // 2. Activity
        Curve activity {};
        if (settings.steady)
        {
            float total = 0.0f;
            for (auto db : scDb)
                total += std::pow (10.0f, db * 0.1f);
            const bool playing = toDb (total) > presenceThresholdDb;
            holdSeconds = playing ? steadyHoldSeconds : juce::jmax (0.0f, holdSeconds - hopSeconds);
            presence = holdSeconds > 0.0f ? 1.0f : 0.0f;
            activity.fill (presence);
        }
        else
        {
            // The sidechain's recent loudest band is the reference: bands
            // within 12 dB of it are fully active, 36 dB below it not at all.
            const auto scSmooth = LogBands::smoothDb (scDb, 1.0f / 3.0f);
            float loudest = -120.0f;
            for (auto v : scSmooth)
                loudest = juce::jmax (loudest, v);
            scReferenceDb = juce::jmax (loudest, scReferenceDb - peakDecayDbPerSecond * hopSeconds);

            for (size_t k = 0; k < (size_t) LogBands::numBands; ++k)
            {
                const float relative = (scSmooth[k] - (scReferenceDb - activityRangeDb - 12.0f)) / activityRangeDb;
                const float loudEnough = (scSmooth[k] - bandFloorDb) / 20.0f;
                activity[k] = juce::jlimit (0.0f, 1.0f, relative) * juce::jlimit (0.0f, 1.0f, loudEnough);
            }
        }

        // 3 + 4. Conflict, shaped by Precision
        Curve conflict;
        float peakBefore = 0.0f;
        for (size_t k = 0; k < conflict.size(); ++k)
        {
            conflict[k] = profile[k] * activity[k];
            peakBefore = juce::jmax (peakBefore, conflict[k]);
        }
        if (peakBefore > 1.0e-4f)
        {
            conflict = LogBands::smooth (conflict, smoothingOctaves);
            float peakAfter = 0.0f;
            for (auto v : conflict)
                peakAfter = juce::jmax (peakAfter, v);
            if (peakAfter > 1.0e-6f)
                for (auto& v : conflict)   // keep the deepest point as deep as before smoothing
                    v = peakBefore * std::pow (v / peakAfter, sharpness);
        }
        else
        {
            conflict.fill (0.0f);
        }

        // 5 + 6. Target in dB, then Attack / Release
        const float attackCoef  = std::exp (-hopSeconds / juce::jmax (0.0005f, settings.attackMs * 0.001f));
        const float releaseCoef = std::exp (-hopSeconds / juce::jmax (0.0005f, settings.releaseMs * 0.001f));
        for (size_t k = 0; k < reduction.size(); ++k)
        {
            const float target = juce::jlimit (0.0f, maxReductionDb, settings.reductionDb * bandCurve[k] * conflict[k]);
            const float coef = target > reduction[k] ? attackCoef : releaseCoef;
            reduction[k] = target + coef * (reduction[k] - target);
        }

        // 7. Apply: reduction curve -> gain per bin, per channel
        binMap.binCurve (reduction, binReduction.data());
        for (int ch = 0; ch < numMain; ++ch)
        {
            const float amount = settings.channelAmount[(size_t) ch];
            if (amount <= 0.0f)
                continue;
            auto* spec = s.spectrum (ch);
            const float dbToLn = -amount * 0.05f * 2.302585093f;   // gain = 10^(-amount*dB/20)
            for (int k = 0; k < s.getNumBins(); ++k)
                spec[k] *= std::exp (binReduction[(size_t) k] * dbToLn);
        }
    }

    // Tuning constants (see the class comment)
    static constexpr float peakDecayDbPerSecond = 10.0f;
    static constexpr float activityRangeDb = 24.0f;
    static constexpr float bandFloorDb = -80.0f;
    static constexpr float presenceThresholdDb = -60.0f;
    static constexpr float steadyHoldSeconds = 2.0f;

    double sampleRate = 48000.0;
    int numMain = 2;
    Stft stft;
    LogBands::BinMap binMap;
    std::vector<float> binPower, binReduction;
    std::array<std::vector<float>, maxChannels> dryDelay;
    int dryPos = 0;
    float hopSeconds = 0.01f;

    Settings settings;
    bool settingsChanged = true, haveSidechain = false, hasLearnedProfile = false;
    Curve learnedProfile {}, profile {}, bandCurve {};
    std::array<Curve, ContentProfiles::numTypes> contentCurves {};
    float smoothingOctaves = 0.5f, sharpness = 2.0f;

    Curve reduction {}, scDb {}, mainDb {};
    float scReferenceDb = -120.0f;
    float presence = 0.0f, holdSeconds = 0.0f;
    int frameCount = 0;

    Learner learner;
    int learnCount = 0;
};

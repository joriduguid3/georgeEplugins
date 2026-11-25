#pragma once

#include <juce_core/juce_core.h>
#include "../Dsp/SpectralTools.h"
#include <array>
#include <atomic>

/**
    Carries what the graph displays (current reduction + input spectrum) from
    the audio thread to the UI.

    The audio thread must never wait, so publish() only *tries* the lock: if
    the UI is reading at that moment, that frame is simply skipped (the next
    one comes a few milliseconds later). The UI side may wait briefly.

    The spectrum is resampled onto `numPoints` log-spaced frequencies, which
    is all a graph needs and keeps the copy small whatever the FFT size.
*/
class AnalysisFeed
{
public:
    static constexpr int numPoints = 400;

    struct Frame
    {
        std::array<float, numPoints> reductionDb {};   // >= 0, max over channels
        std::array<float, numPoints> spectrumDb {};    // detection spectrum
        std::array<float, 2> maxReductionDb {};        // per channel, for metering
        int numChannels = 0;
    };

    /** Frequency of display point i (log-spaced 20 Hz .. 20 kHz). */
    static float pointFrequency (int i)
    {
        return Spectral::minHz * std::pow (Spectral::maxHz / Spectral::minHz, (float) i / (float) (numPoints - 1));
    }

    /** Audio thread (prepare): work out which FFT bins each display point covers. */
    void prepare (float binHz, int numBins)
    {
        for (int i = 0; i < numPoints; ++i)
        {
            const float edgeLo = std::sqrt (pointFrequency (juce::jmax (0, i - 1)) * pointFrequency (i));
            const float edgeHi = std::sqrt (pointFrequency (i) * pointFrequency (juce::jmin (numPoints - 1, i + 1)));
            const int lo = juce::jlimit (0, numBins - 1, (int) std::floor (edgeLo / binHz));
            const int hi = juce::jlimit (lo, numBins - 1, (int) std::ceil (edgeHi / binHz));
            binRange[(size_t) i] = { lo, hi };
        }
    }

    /** Audio thread: build a frame from per-channel bin data and offer it to the UI. */
    void publish (const float* const* reduction, const float* const* spectrum, int numChannels) noexcept
    {
        const juce::SpinLock::ScopedTryLockType lock (mutex);
        if (! lock.isLocked())
            return;

        pending.numChannels = numChannels;
        pending.maxReductionDb = {};
        for (int i = 0; i < numPoints; ++i)
        {
            const auto [lo, hi] = binRange[(size_t) i];
            float r = 0.0f, s = -200.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                for (int k = lo; k <= hi; ++k)
                {
                    r = juce::jmax (r, reduction[ch][k]);   // max: narrow cuts stay visible
                    s = juce::jmax (s, spectrum[ch][k]);
                }
            pending.reductionDb[(size_t) i] = r;
            pending.spectrumDb[(size_t) i] = s;
        }
        for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
            for (int i = 0; i < numPoints; ++i)
            {
                const auto [lo, hi] = binRange[(size_t) i];
                for (int k = lo; k <= hi; ++k)
                    pending.maxReductionDb[(size_t) ch] = juce::jmax (pending.maxReductionDb[(size_t) ch], reduction[ch][k]);
            }
        hasNew.store (true, std::memory_order_release);
    }

    /** UI thread: copies the newest frame into dest. Returns false if nothing new. */
    bool read (Frame& dest)
    {
        if (! hasNew.load (std::memory_order_acquire))
            return false;
        const juce::SpinLock::ScopedLockType lock (mutex);
        dest = pending;
        hasNew.store (false, std::memory_order_relaxed);
        return true;
    }

private:
    juce::SpinLock mutex;
    Frame pending;
    std::atomic<bool> hasNew { false };
    std::array<std::pair<int, int>, numPoints> binRange {};
};

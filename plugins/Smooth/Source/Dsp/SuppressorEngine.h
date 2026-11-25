#pragma once

#include "ResonanceDetector.h"
#include "FilterDesigner.h"
#include "TimeVaryingFir.h"
#include "DepthCurve.h"

/**
    The heart of Smooth: analyse -> decide -> filter, per channel.

        detection signal ──► sliding FFT every `hop` samples
                                │
                                ▼
                     ResonanceDetector (Soft/Hard, Detail, Depth, Max Cut)
                                │   + Stereo Link / Focus
                                ▼
                     ReductionSmoother (Attack/Release + tilts)
                                │
                                ▼
                     FilterDesigner (min- or linear-phase FIR)
                                │
        audio ──► lookahead ──► TimeVaryingFir ──► wet output
           └────► delay (same total latency) ────► dry output (for Mix/Delta/Bypass)

    Quality sets the hop size (how often the cuts are re-computed):
        Normal = FFT/4, High = FFT/8, Ultra = FFT/16.
    Lookahead (FFT/2) lines the audio up with the centre of the analysis
    window, so cuts land on the resonance instead of just after it.
    Low Latency mode removes the lookahead and forces Normal + minimum phase:
    zero samples of latency.

    The engine works on whatever channels it is given. The processor turns
    L/R into M/S (and back) around it when Stereo Mode is M/S.

    Allocates only in prepare(); process() is real-time safe.
*/
class SuppressorEngine
{
public:
    static constexpr int maxChannels = 2;

    struct Settings
    {
        ResonanceDetector::Settings detector;
        float attackMs = 5.0f, releaseMs = 80.0f, attackTilt = 0.0f, releaseTilt = 0.0f;
        int quality = 0;              // 0 Normal, 1 High, 2 Ultra
        bool linearPhase = false;
        bool lowLatency = false;
        float link = 1.0f;            // 0 = independent, 1 = fully linked
        float focus = 0.0f;           // -1 = only channel 0 (L/M), +1 = only channel 1 (R/S)
    };

    //==========================================================================
    void prepare (double sampleRateToUse, int numChannelsToUse)
    {
        sampleRate = sampleRateToUse;
        numChannels = juce::jlimit (1, maxChannels, numChannelsToUse);

        fftOrder = Spectral::fftOrderForSampleRate (sampleRate);
        fftSize = 1 << fftOrder;
        numBins = fftSize / 2 + 1;
        binHz = (float) (sampleRate / fftSize);

        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        fftBuffer.assign ((size_t) fftSize * 2, 0.0f);
        window.resize ((size_t) fftSize);
        float windowSum = 0.0f;
        for (int i = 0; i < fftSize; ++i)
        {
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);
            windowSum += window[(size_t) i];
        }
        magnitudeScale = 2.0f / windowSum;   // a full-scale sine reads ~0 dB

        designer.prepare (fftOrder, fftSize / 2);
        detector.prepare (numBins, binHz);
        linkedTarget.assign ((size_t) numBins, 0.0f);
        linkedPower.assign ((size_t) numBins, 0.0f);
        linkedDb.assign ((size_t) numBins, 0.0f);
        coeffs.assign ((size_t) designer.getFirLength(), 0.0f);
        for (auto& c : curveScale)
            c.assign ((size_t) numBins, 1.0f);
        curveValid = false;
        setDepthCurve (bands);
        gainDb.assign ((size_t) numBins, 0.0f);

        for (auto& c : channels)
        {
            c.analysisRing.assign ((size_t) fftSize, 0.0f);
            c.delayLine.assign ((size_t) fftSize + 1, 0.0f);
            c.spectrumDb.assign ((size_t) numBins, -200.0f);
            c.power.assign ((size_t) numBins, 0.0f);
            c.target.assign ((size_t) numBins, 0.0f);
            c.smoother.prepare (numBins, binHz);
            c.fir.prepare (designer.getFirLength());
        }

        modeValid = false;
        applySettings (settings);
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            std::fill (c.analysisRing.begin(), c.analysisRing.end(), 0.0f);
            std::fill (c.delayLine.begin(), c.delayLine.end(), 0.0f);
            c.smoother.reset();
            c.fir.setLength (designer.getFirLength(), identityDelay());
        }
        ringPos = delayPos = hopCounter = 0;
    }

    /** Call before process() (cheap if nothing changed). Mode changes
        (quality / phase / low latency) reset the filters, so they cause a
        brief dropout, just like changing latency does in any plugin. */
    void applySettings (const Settings& s)
    {
        settings = s;
        if (s.lowLatency)
        {
            settings.quality = 0;
            settings.linearPhase = false;
        }

        const int newHop = fftSize / (4 << juce::jlimit (0, 2, settings.quality));
        const int newLookahead = settings.lowLatency ? 0 : fftSize / 2;
        const bool modeChanged = ! modeValid || newHop != hop || newLookahead != lookahead || settings.linearPhase != linearPhase;

        hop = newHop;
        lookahead = newLookahead;
        linearPhase = settings.linearPhase;

        detector.setSettings (settings.detector);
        for (auto& c : channels)
            c.smoother.setSettings ({ settings.attackMs, settings.releaseMs, settings.attackTilt, settings.releaseTilt,
                                      (float) hop / (float) sampleRate });

        if (modeChanged && fftSize > 0)
        {
            modeValid = true;
            for (auto& c : channels)
                c.fir.setLength (designer.getFirLength(), identityDelay());
            hopCounter = 0;
        }
    }

    /** Updates the depth curve. Cheap if the bands haven't changed; otherwise
        re-computes the per-bin multipliers (no allocation). */
    void setDepthCurve (const DepthCurve::Bands& newBands) noexcept
    {
        if (curveValid && newBands == bands)
            return;
        bands = newBands;
        hasCurve = DepthCurve::anyAudible (bands);
        if (numBins == 0 || ! hasCurve)
            return;
        curveValid = true;
        for (int i = 0; i < 3; ++i)   // linked, channel 0, channel 1
            DepthCurve::computeScale (bands, i - 1, binHz, curveScale[(size_t) i].data(), numBins);
    }

    /** Total delay from input to output, in samples. */
    int getLatencySamples() const noexcept
    {
        return lookahead + (linearPhase ? designer.getLinearPhaseDelay() : 0);
    }

    /** Latency a given setting combination would produce (for the UI). */
    int getFftSize() const noexcept { return fftSize; }
    int getNumBins() const noexcept { return numBins; }
    float getBinHz() const noexcept { return binHz; }
    int getNumChannels() const noexcept { return numChannels; }

    //==========================================================================
    /**
        audio:     the signal to process, in place (numChannels channels).
        detection: what to analyse. Pass the audio itself, or a sidechain.
        dry:       receives the input delayed by getLatencySamples(), so that
                   dry and wet line up for Mix, Delta and Bypass.
    */
    void process (float* const* audio, const float* const* detection, float* const* dry, int numSamples) noexcept
    {
        const int latency = getLatencySamples();
        const int delaySize = (int) channels[0].delayLine.size();

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
                channels[(size_t) ch].analysisRing[(size_t) ringPos] = detection[ch][i];
            ringPos = (ringPos + 1) % fftSize;

            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                analyse();
            }

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = channels[(size_t) ch];
                c.delayLine[(size_t) delayPos] = audio[ch][i];
                const float lookaheadSample = c.delayLine[(size_t) ((delayPos - lookahead + delaySize) % delaySize)];
                dry[ch][i] = c.delayLine[(size_t) ((delayPos - latency + delaySize) % delaySize)];
                audio[ch][i] = c.fir.processSample (lookaheadSample);
            }
            delayPos = (delayPos + 1) % delaySize;
        }
    }

    /** Goes up by one every analysis hop (lets callers notice new data). */
    int getAnalysisCount() const noexcept { return analysisCount; }

    /** Current smoothed reduction (dB, positive = cut) of one channel. */
    const float* getReduction (int channel) const noexcept { return channels[(size_t) channel].smoother.get(); }
    /** Most recent detection spectrum (dB) of one channel. */
    const float* getSpectrum (int channel) const noexcept { return channels[(size_t) channel].spectrumDb.data(); }

private:
    struct Channel
    {
        std::vector<float> analysisRing, delayLine, spectrumDb, power, target;
        ReductionSmoother smoother;
        TimeVaryingFir fir;
    };

    int identityDelay() const noexcept { return linearPhase ? designer.getLinearPhaseDelay() : 0; }

    void analyse() noexcept
    {
        ++analysisCount;

        // 1. Spectrum of the last fftSize samples of each channel's detection signal
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& c = channels[(size_t) ch];
            for (int i = 0; i < fftSize; ++i)
                fftBuffer[(size_t) i] = c.analysisRing[(size_t) ((ringPos + i) % fftSize)] * window[(size_t) i];
            std::fill (fftBuffer.begin() + fftSize, fftBuffer.end(), 0.0f);
            fft->performFrequencyOnlyForwardTransform (fftBuffer.data(), true);

            for (int k = 0; k < numBins; ++k)
            {
                const float mag = fftBuffer[(size_t) k] * magnitudeScale;
                c.power[(size_t) k] = mag * mag;
                c.spectrumDb[(size_t) k] = Spectral::powerToDb (c.power[(size_t) k]);
            }
        }

        // 2. Stereo link: analyse the combined signal as well
        const float link = numChannels > 1 ? settings.link : 0.0f;
        if (link > 0.0f)
        {
            for (int k = 0; k < numBins; ++k)
            {
                float sum = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                    sum += channels[(size_t) ch].power[(size_t) k];
                linkedDb[(size_t) k] = Spectral::powerToDb (sum / (float) numChannels);
            }
            detector.process (linkedDb.data(), curveFor (-1), 1.0f, linkedTarget.data());
        }

        // 3. Per channel: blend own/linked, apply focus, smooth, design, install
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& c = channels[(size_t) ch];

            if (link < 1.0f)
                detector.process (c.spectrumDb.data(), curveFor (ch), 1.0f, c.target.data());

            const float focusAmount = numChannels > 1 ? juce::jmin (1.0f, ch == 0 ? 1.0f - settings.focus : 1.0f + settings.focus) : 1.0f;
            for (int k = 0; k < numBins; ++k)
            {
                float t = link >= 1.0f ? linkedTarget[(size_t) k]
                        : (link > 0.0f ? c.target[(size_t) k] + link * (linkedTarget[(size_t) k] - c.target[(size_t) k])
                                       : c.target[(size_t) k]);
                c.target[(size_t) k] = t * focusAmount;
            }

            c.smoother.process (c.target.data());
            const float* reduction = c.smoother.get();
            for (int k = 0; k < numBins; ++k)
                gainDb[(size_t) k] = -reduction[k];

            const bool identity = designer.design (gainDb.data(), linearPhase, coeffs.data());
            c.fir.setFilter (coeffs.data(), identity, identityDelay(), hop);
        }
    }

    /** Depth-curve scale for a channel (-1 = linked), or nullptr if flat. */
    const float* curveFor (int channel) const noexcept
    {
        return hasCurve ? curveScale[(size_t) (channel + 1)].data() : nullptr;
    }

    double sampleRate = 48000.0;
    int numChannels = 2, fftOrder = 11, fftSize = 0, numBins = 0;
    float binHz = 1.0f, magnitudeScale = 1.0f;
    int analysisCount = 0;
    int hop = 512, lookahead = 0, ringPos = 0, delayPos = 0, hopCounter = 0;
    bool linearPhase = false, modeValid = false;
    Settings settings;

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> fftBuffer, window, linkedTarget, linkedPower, linkedDb, coeffs, gainDb;
    ResonanceDetector detector;
    FilterDesigner designer;

    DepthCurve::Bands bands {};
    std::array<std::vector<float>, 3> curveScale;
    bool hasCurve = false, curveValid = false;
    std::array<Channel, maxChannels> channels;
};

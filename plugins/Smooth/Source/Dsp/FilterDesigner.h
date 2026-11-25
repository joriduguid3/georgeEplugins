#pragma once

#include <juce_dsp/juce_dsp.h>
#include "SpectralTools.h"

/**
    Turns a gain curve (dB per FFT bin) into the impulse response (FIR
    coefficients) of a filter that applies exactly that curve.

    Two flavours, chosen by the Phase setting:

    Linear phase
        Every frequency is delayed by the same amount, so the waveform shape
        is preserved; ideal for parallel processing and for M/S work where
        phase differences between channels matter. The cost: the filter is
        symmetric around its middle, so it adds length/2 samples of latency.

    Minimum phase
        All of the filter's energy is pushed to the start of the impulse
        response, so it adds no latency of its own. Like an analogue EQ it
        shifts the phase a little around the frequencies it cuts.
        Built with the "real cepstrum" method:
            log|H|  --IFFT-->  cepstrum  --fold-->  --FFT-->  exp  --IFFT-->  h
        which is the textbook way to get the minimum-phase filter that has a
        given magnitude response.

    Allocates only in prepare(); design() is real-time safe.
*/
class FilterDesigner
{
public:
    void prepare (int fftOrderToUse, int firLengthToUse)
    {
        fft = std::make_unique<juce::dsp::FFT> (fftOrderToUse);
        fftSize = 1 << fftOrderToUse;
        firLength = firLengthToUse;
        jassert (firLength <= fftSize);

        bufferA.assign ((size_t) fftSize, {});
        bufferB.assign ((size_t) fftSize, {});

        // Window for the linear-phase filter (Hann over its whole length) and a
        // short fade-out for the tail of the minimum-phase filter.
        linearWindow.resize ((size_t) firLength);
        for (int i = 0; i < firLength; ++i)
            linearWindow[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / (float) firLength);

        tailFade.assign ((size_t) firLength, 1.0f);
        const int fadeLen = firLength / 4;
        for (int i = 0; i < fadeLen; ++i)
            tailFade[(size_t) (firLength - fadeLen + i)] = 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i + 1) / (float) fadeLen);

        // Measure how this FFT engine scales its inverse transform, so the
        // code below is correct whichever backend JUCE picked (vDSP, FFTW, ...).
        std::fill (bufferA.begin(), bufferA.end(), Complex (1.0f, 0.0f));
        fft->perform (bufferA.data(), bufferB.data(), true);
        inverseScale = 1.0f / bufferB[0].real();
    }

    int getFftSize() const noexcept     { return fftSize; }
    int getNumBins() const noexcept     { return fftSize / 2 + 1; }
    int getFirLength() const noexcept   { return firLength; }
    int getLinearPhaseDelay() const noexcept { return firLength / 2; }

    /** Designs the filter for gainDb (getNumBins() values) into h (getFirLength()
        values). Returns true if the curve is flat, in which case h is a plain
        delay and the caller can skip the convolution. */
    bool design (const float* gainDb, bool linearPhase, float* h) noexcept
    {
        const int numBins = getNumBins();

        float maxAbs = 0.0f;
        for (int k = 0; k < numBins; ++k)
            maxAbs = juce::jmax (maxAbs, std::abs (gainDb[k]));

        if (maxAbs < 0.01f)
        {
            std::fill (h, h + firLength, 0.0f);
            h[linearPhase ? getLinearPhaseDelay() : 0] = 1.0f;
            return true;
        }

        if (linearPhase)
            designLinear (gainDb, h);
        else
            designMinimum (gainDb, h);
        return false;
    }

private:
    using Complex = std::complex<float>;

    /** Fills bufferA with a full, conjugate-symmetric spectrum from a function of the bin. */
    template <typename Fn>
    void fillSymmetric (Fn&& valueAt)
    {
        const int half = fftSize / 2;
        for (int k = 0; k <= half; ++k)
            bufferA[(size_t) k] = Complex (valueAt (k), 0.0f);
        for (int k = half + 1; k < fftSize; ++k)
            bufferA[(size_t) k] = bufferA[(size_t) (fftSize - k)];
    }

    void designLinear (const float* gainDb, float* h) noexcept
    {
        // Zero-phase response -> symmetric impulse response centred on sample 0.
        fillSymmetric ([gainDb] (int k) { return Spectral::dbToGain (gainDb[k]); });
        fft->perform (bufferA.data(), bufferB.data(), true);

        // Rotate so the centre lands at firLength/2, then window the edges.
        const int centre = getLinearPhaseDelay();
        for (int i = 0; i < firLength; ++i)
        {
            const int src = (i - centre + fftSize) % fftSize;
            h[i] = bufferB[(size_t) src].real() * inverseScale * linearWindow[(size_t) i];
        }
    }

    void designMinimum (const float* gainDb, float* h) noexcept
    {
        const int half = fftSize / 2;
        constexpr float dbToNeper = 0.11512925f;   // ln(10) / 20

        // 1. Real cepstrum of the log magnitude
        fillSymmetric ([gainDb] (int k) { return gainDb[k] * dbToNeper; });
        fft->perform (bufferA.data(), bufferB.data(), true);

        // 2. Fold the cepstrum: keep n = 0 and N/2, double 1..N/2-1, zero the rest
        for (int n = 0; n < fftSize; ++n)
        {
            const float c = bufferB[(size_t) n].real() * inverseScale;
            const float w = (n == 0 || n == half) ? 1.0f : (n < half ? 2.0f : 0.0f);
            bufferA[(size_t) n] = Complex (c * w, 0.0f);
        }

        // 3. Back to the frequency domain and exponentiate -> min-phase spectrum
        fft->perform (bufferA.data(), bufferB.data(), false);
        for (int k = 0; k < fftSize; ++k)
            bufferA[(size_t) k] = std::exp (bufferB[(size_t) k]);

        // 4. Impulse response: take the start (where the energy is) and fade the tail
        fft->perform (bufferA.data(), bufferB.data(), true);
        for (int i = 0; i < firLength; ++i)
            h[i] = bufferB[(size_t) i].real() * inverseScale * tailFade[(size_t) i];
    }

    std::unique_ptr<juce::dsp::FFT> fft;
    int fftSize = 0, firLength = 0;
    float inverseScale = 1.0f;
    std::vector<Complex> bufferA, bufferB;
    std::vector<float> linearWindow, tailFade;
};

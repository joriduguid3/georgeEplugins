#pragma once

#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <vector>

/**
    Short-time Fourier transform with overlap-add: the frame that every other
    part of CLXSH's processing hangs off.

    The audio is cut into overlapping frames (fftSize long, a new one every
    hop = fftSize / 4 samples). Each frame is windowed and turned into a
    spectrum. A callback then gets the spectra of all channels at once: it
    may read them (analysis) and change the main channels' bins (the
    frequency-dependent reduction). The changed spectra are turned back into
    audio and added together.

    Windows: square-root Hann for analysis and synthesis, so an untouched
    spectrum comes back exactly as it went in (Hann^2 summed at 75 % overlap
    is constant). The sidechain is framed in the same way but only analysed,
    never resynthesised.

    Latency: exactly fftSize samples. Because the reduction for a frame is
    worked out from the sidechain in that SAME frame, the cut lines up with
    the sidechain hit in the output: a built-in look-ahead.

    Real-time safe: everything is allocated in prepare().
*/
class Stft
{
public:
    static constexpr int maxChannels = 2;
    using Complex = std::complex<float>;

    /** fftOrder 11 = 2048 samples. */
    void prepare (int fftOrder, int numMainChannels, int numAnalysisChannels)
    {
        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        size = 1 << fftOrder;
        hop = size / 4;
        numMain = juce::jlimit (1, maxChannels, numMainChannels);
        numAnalysis = juce::jlimit (0, maxChannels, numAnalysisChannels);

        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size));

        for (int ch = 0; ch < maxChannels * 2; ++ch)
        {
            input[(size_t) ch].assign ((size_t) size, 0.0f);
            work[(size_t) ch].assign ((size_t) size * 2, 0.0f);
        }
        for (int ch = 0; ch < maxChannels; ++ch)
            output[(size_t) ch].assign ((size_t) size * 2, 0.0f);

        reset();
    }

    void reset()
    {
        for (auto& b : input)  std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : output) std::fill (b.begin(), b.end(), 0.0f);
        writePos = 0;
        sinceFrame = 0;
    }

    int getFftSize() const noexcept     { return size; }
    int getHopSize() const noexcept     { return hop; }
    int getNumBins() const noexcept     { return size / 2 + 1; }
    int getLatencySamples() const noexcept { return size; }

    /** Spectrum of channel ch in the current frame (inside the callback).
        Main channels come first (0 .. numMain-1), then the analysis-only
        channels (numMain ..). */
    Complex* spectrum (int ch) noexcept { return reinterpret_cast<Complex*> (work[(size_t) ch].data()); }
    int getNumMainChannels() const noexcept { return numMain; }
    int getNumAnalysisChannels() const noexcept { return numAnalysis; }

    /**
        Processes n samples in place on the main channels. `analysis` holds
        the analysis-only channels (may be null if there are none).
        `onFrame` is called once per hop with this Stft (use spectrum()).
    */
    template <typename Callback>
    void process (float* const* main, const float* const* analysis, int n, Callback&& onFrame) noexcept
    {
        const int total = numMain + numAnalysis;
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < numMain; ++ch)
                input[(size_t) ch][(size_t) writePos] = main[ch][i];
            for (int ch = 0; ch < numAnalysis; ++ch)
                input[(size_t) (numMain + ch)][(size_t) writePos] = analysis != nullptr && analysis[ch] != nullptr ? analysis[ch][i] : 0.0f;

            // The output slot for the sample that came in `size` samples ago
            const int outPos = (int) ((absolutePos + size) % (juce::int64) (size * 2));
            ++absolutePos;
            writePos = (writePos + 1) % size;

            if (++sinceFrame == hop)
            {
                sinceFrame = 0;
                runFrame (total, onFrame);
            }

            // Output lags the input by exactly `size` samples.
            for (int ch = 0; ch < numMain; ++ch)
            {
                auto& out = output[(size_t) ch];
                main[ch][i] = out[(size_t) outPos];
                out[(size_t) outPos] = 0.0f;
            }
        }
    }

private:
    template <typename Callback>
    void runFrame (int total, Callback& onFrame) noexcept
    {
        // 1. Window the last `size` input samples (oldest first) and transform
        for (int ch = 0; ch < total; ++ch)
        {
            auto& w = work[(size_t) ch];
            const auto& in = input[(size_t) ch];
            for (int i = 0; i < size; ++i)
                w[(size_t) i] = in[(size_t) ((writePos + i) % size)] * window[(size_t) i];
            std::fill (w.begin() + size, w.end(), 0.0f);
            fft->performRealOnlyForwardTransform (w.data(), true);
        }

        // 2. Let the caller analyse / change the spectra
        onFrame (*this);

        // 3. Back to audio, window again, and add into the output ring.
        //    The frame covers absolute samples [absolutePos - size, absolutePos).
        //    (sqrt-Hann)^2 = Hann, and Hann at 75 % overlap sums to 2, hence 0.5.
        constexpr float olaGain = 0.5f;
        const juce::int64 frameStart = absolutePos - size;
        for (int ch = 0; ch < numMain; ++ch)
        {
            auto& w = work[(size_t) ch];
            fft->performRealOnlyInverseTransform (w.data());
            auto& out = output[(size_t) ch];
            for (int i = 0; i < size; ++i)
            {
                const auto pos = (size_t) ((frameStart + i + size * 2) % (size * 2));
                out[pos] += w[(size_t) i] * window[(size_t) i] * olaGain;
            }
        }
    }

    std::unique_ptr<juce::dsp::FFT> fft;
    int size = 0, hop = 0, numMain = 1, numAnalysis = 0;
    std::vector<float> window;
    std::array<std::vector<float>, maxChannels * 2> input, work;
    std::array<std::vector<float>, maxChannels> output;
    int writePos = 0, sinceFrame = 0;
    juce::int64 absolutePos = 0;
};

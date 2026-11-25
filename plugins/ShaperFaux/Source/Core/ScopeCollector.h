#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Collects data for the waveform display, from the audio thread to the UI.

    Every `segmentLength` samples we record one Frame:
        input peak, output peak, and the selected Shaper's modulation value.
    Frames go into a lock-free FIFO (juce::AbstractFifo). The audio thread
    writes, the UI timer reads; neither ever waits for the other. If the UI
    falls behind, new frames are simply dropped.
*/
class ScopeCollector
{
public:
    struct Frame
    {
        float input = 0.0f;
        float output = 0.0f;
        float modulation = 0.0f;
    };

    static constexpr int segmentLength = 256;
    static constexpr int maxSegmentsPerBlock = 64;

    /** Audio thread, BEFORE processing: remember the input peaks. */
    void captureInput (const juce::AudioBuffer<float>& buffer)
    {
        numSegments = 0;
        for (int start = 0; start < buffer.getNumSamples() && numSegments < maxSegmentsPerBlock; start += segmentLength)
        {
            const int n = juce::jmin (segmentLength, buffer.getNumSamples() - start);
            inputPeaks[(size_t) numSegments++] = peak (buffer, start, n);
        }
    }

    /** Audio thread, AFTER processing: pair up with output peaks and push. */
    void captureOutput (const juce::AudioBuffer<float>& buffer, float modulation)
    {
        for (int s = 0; s < numSegments; ++s)
        {
            const int start = s * segmentLength;
            const int n = juce::jmin (segmentLength, buffer.getNumSamples() - start);
            if (n <= 0)
                break;

            const auto scope = fifo.write (1);
            if (scope.blockSize1 > 0)
                frames[(size_t) scope.startIndex1] = { inputPeaks[(size_t) s], peak (buffer, start, n), modulation };
        }
    }

    /** UI thread: copies up to maxFrames new frames into dest. Returns count. */
    int pull (Frame* dest, int maxFrames)
    {
        const auto scope = fifo.read (juce::jmin (maxFrames, fifo.getNumReady()));
        for (int i = 0; i < scope.blockSize1; ++i)
            dest[i] = frames[(size_t) (scope.startIndex1 + i)];
        for (int i = 0; i < scope.blockSize2; ++i)
            dest[scope.blockSize1 + i] = frames[(size_t) (scope.startIndex2 + i)];
        return scope.blockSize1 + scope.blockSize2;
    }

private:
    static float peak (const juce::AudioBuffer<float>& b, int start, int n)
    {
        float p = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            p = juce::jmax (p, b.getMagnitude (ch, start, n));
        return p;
    }

    static constexpr int capacity = 4096;
    juce::AbstractFifo fifo { capacity };
    std::array<Frame, capacity> frames {};

    std::array<float, maxSegmentsPerBlock> inputPeaks {};
    int numSegments = 0;
};

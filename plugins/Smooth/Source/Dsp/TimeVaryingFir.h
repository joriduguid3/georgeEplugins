#pragma once

#include <juce_core/juce_core.h>
#include <vector>

#if JUCE_MAC || JUCE_IOS
 #include <Accelerate/Accelerate.h>
#endif

/**
    Convolves one channel of audio with an FIR filter that changes over time.

    Smooth designs a new filter every analysis hop (a few milliseconds). If we
    simply swapped coefficients, every swap would cause a tiny click. Instead,
    for a short while after each swap we run BOTH the old and the new filter
    and crossfade their outputs.

    Processing is sample-by-sample with no block delay, which is what makes
    Low Latency mode truly zero-latency.

    "Identity" filters (a plain delay, used when nothing needs cutting) skip
    the convolution entirely, so an idle Smooth costs almost no CPU.

    Allocates only in prepare().
*/
class TimeVaryingFir
{
public:
    void prepare (int maxLength)
    {
        maxLen = maxLength;
        history.assign ((size_t) maxLen * 2, 0.0f);
        current.assign ((size_t) maxLen, 0.0f);
        previous.assign ((size_t) maxLen, 0.0f);
        setLength (maxLen, 0);
    }

    /** Changes the filter length (<= maxLength) and resets to a plain delay. */
    void setLength (int newLength, int identityDelay)
    {
        length = juce::jlimit (1, maxLen, newLength);
        std::fill (history.begin(), history.end(), 0.0f);
        writePos = 0;
        currentIsIdentity = previousIsIdentity = true;
        currentDelay = previousDelay = juce::jlimit (0, length - 1, identityDelay);
        fadeRemaining = 0;
    }

    void reset() { setLength (length, currentDelay); }

    /** Installs new coefficients (getLength() values), crossfading from the
        old filter over fadeSamples. */
    void setFilter (const float* h, bool isIdentity, int identityDelay, int fadeSamples) noexcept
    {
        std::swap (current, previous);
        previousIsIdentity = currentIsIdentity;
        previousDelay = currentDelay;

        currentIsIdentity = isIdentity;
        currentDelay = identityDelay;
        if (! isIdentity)
            std::copy (h, h + length, current.begin());

        const bool bothIdentical = isIdentity && previousIsIdentity && identityDelay == previousDelay;
        fadeLength = juce::jmax (1, fadeSamples);
        fadeRemaining = bothIdentical ? 0 : fadeLength;
    }

    float processSample (float x) noexcept
    {
        // History is stored twice, newest first, so x[n-k] = history[writePos + k]
        // is always one contiguous run of `length` samples.
        writePos = (writePos == 0 ? length : writePos) - 1;
        history[(size_t) writePos] = x;
        history[(size_t) (writePos + length)] = x;
        const float* past = history.data() + writePos;

        const float y = currentIsIdentity ? past[currentDelay] : dot (current.data(), past);
        if (fadeRemaining <= 0)
            return y;

        const float yOld = previousIsIdentity ? past[previousDelay] : dot (previous.data(), past);
        const float t = (float) fadeRemaining / (float) fadeLength;   // 1 -> 0
        --fadeRemaining;
        return y + t * (yOld - y);
    }

    int getLength() const noexcept { return length; }

private:
    float dot (const float* a, const float* b) const noexcept
    {
       #if JUCE_MAC || JUCE_IOS
        float result = 0.0f;
        vDSP_dotpr (a, 1, b, 1, &result, (vDSP_Length) length);
        return result;
       #else
        // Four independent sums let the CPU overlap the multiply-adds.
        float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
        int i = 0;
        for (; i + 3 < length; i += 4)
        {
            s0 += a[i] * b[i];
            s1 += a[i + 1] * b[i + 1];
            s2 += a[i + 2] * b[i + 2];
            s3 += a[i + 3] * b[i + 3];
        }
        for (; i < length; ++i)
            s0 += a[i] * b[i];
        return (s0 + s1) + (s2 + s3);
       #endif
    }

    int maxLen = 0, length = 1, writePos = 0;
    std::vector<float> history, current, previous;
    bool currentIsIdentity = true, previousIsIdentity = true;
    int currentDelay = 0, previousDelay = 0;
    int fadeLength = 1, fadeRemaining = 0;
};

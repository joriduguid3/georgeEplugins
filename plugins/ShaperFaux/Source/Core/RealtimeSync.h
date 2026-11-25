#pragma once

#include <juce_core/juce_core.h>
#include <atomic>

/**
    Hands a value from the UI ("message") thread to the audio thread safely.

    The audio thread must never wait on a lock: if it blocks, you hear a
    dropout. So:
      - the UI thread calls publish(), which takes the lock briefly;
      - the audio thread calls fetch() at the start of a block, which only
        *tries* the lock. If the UI happens to hold it at that instant, the
        audio thread simply keeps its old copy and picks up the new value on
        the next block (a few milliseconds later). No waiting, ever.

    T should be a plain copyable value (an array of floats, a small struct).
*/
template <typename T>
class RealtimeSync
{
public:
    /** Message thread: offer a new value to the audio thread. */
    void publish (const T& newValue)
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        pending = newValue;
        hasNewValue.store (true, std::memory_order_release);
    }

    /** Audio thread: copies the newest value into dest if there is one.
        Returns true if dest was updated. Never blocks. */
    bool fetch (T& dest) noexcept
    {
        if (! hasNewValue.load (std::memory_order_acquire))
            return false;

        const juce::SpinLock::ScopedTryLockType lock (mutex);
        if (! lock.isLocked())
            return false;

        dest = pending;
        hasNewValue.store (false, std::memory_order_relaxed);
        return true;
    }

private:
    juce::SpinLock mutex;
    T pending {};
    std::atomic<bool> hasNewValue { false };
};

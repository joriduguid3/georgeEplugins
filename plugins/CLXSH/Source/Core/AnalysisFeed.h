#pragma once

#include <juce_core/juce_core.h>
#include "../Dsp/LogBands.h"
#include <atomic>

/**
    Carries what the display shows from the audio thread to the UI: the
    sidechain and main spectra, the reduction being applied right now, and
    the profile in use (content curve or learned), all on the 120-band grid.

    The audio thread must never wait, so publish() only *tries* the lock: if
    the UI is reading at that moment, that frame is simply skipped (the next
    one comes ~10 ms later). The UI side may wait briefly.
*/
class AnalysisFeed
{
public:
    using Curve = LogBands::Curve;

    struct Frame
    {
        Curve sidechainDb {}, mainDb {}, reductionDb {}, profile {};
        bool sidechainConnected = false;
    };

    /** Audio thread. */
    void publish (const Curve& sidechainDb, const Curve& mainDb, const Curve& reductionDb,
                  const Curve& profile, bool sidechainConnected) noexcept
    {
        const juce::SpinLock::ScopedTryLockType lock (mutex);
        if (! lock.isLocked())
            return;
        pending.sidechainDb = sidechainDb;
        pending.mainDb = mainDb;
        pending.reductionDb = reductionDb;
        pending.profile = profile;
        pending.sidechainConnected = sidechainConnected;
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

    /** UI thread: the newest frame, whether or not it was read before. */
    Frame latest()
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return pending;
    }

private:
    juce::SpinLock mutex;
    Frame pending;
    std::atomic<bool> hasNew { false };
};

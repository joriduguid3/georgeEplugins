#pragma once

#include "TempoSync.h"

/**
    A phase clock that drives a ModShape.

    It produces a phase that runs from 0 to 1 once per cycle. The shape is then
    read at that phase to get the modulation value. The clock can run:

      - Synced + locked to the song: phase is computed directly from the host's
        play position, so the LFO always lines up with bars and beats, even
        after you jump around the timeline.
      - Synced + retriggered: runs at the tempo-based rate, but restarts from 0
        whenever retrigger() is called (MIDI note, transient, ...).
      - Free: runs at a rate in Hz and ignores the song position.

    With looping turned off (one-shot), the clock stops at the end of the
    cycle after each retrigger and holds there until the next trigger. That
    turns the shape into a one-shot envelope, e.g. a duck on every MIDI note.

    Usage on the audio thread:
        lfo.beginBlock (transport);
        for each sample: float phase = lfo.next();
*/
class Lfo
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept { phase = 0.0; finished = ! looping; }

    //==========================================================================
    void setSynced (bool shouldSync) noexcept          { synced = shouldSync; }
    void setDivision (int divisionIndex) noexcept      { division = divisionIndex; }
    void setRateHz (float hz) noexcept                 { rateHz = juce::jmax (0.0f, hz); }
    void setPhaseOffset (float offset01) noexcept      { phaseOffset = offset01; }

    /** When true, the phase follows the host's song position while playing. */
    void setLockToSong (bool shouldLock) noexcept      { lockToSong = shouldLock; }

    /** false = one-shot: stop at the end of the cycle until retriggered. */
    void setLooping (bool shouldLoop) noexcept
    {
        if (shouldLoop)
            finished = false;
        looping = shouldLoop;
    }

    bool isSynced() const noexcept { return synced; }

    //==========================================================================
    /** Call once at the start of each audio block. */
    void beginBlock (const TransportInfo& transport) noexcept
    {
        const double qnPerCycle = TempoDivisions::lengthInQuarterNotes (division, transport.quarterNotesPerBar);

        if (synced)
        {
            const double qnPerSample = transport.bpm / 60.0 / sampleRate;
            increment = qnPerSample / qnPerCycle;

            // Snap to the song position. Recomputing each block (rather than
            // only accumulating) means we never drift and we follow loops/jumps.
            if (lockToSong && transport.isPlaying)
                phase = wrap (transport.ppqPosition / qnPerCycle);
        }
        else
        {
            increment = rateHz / sampleRate;
        }
    }

    /** Returns the current phase (0..1, including offset) and advances one sample. */
    float next() noexcept
    {
        if (finished)
            return 1.0f;   // one-shot done: hold the end of the shape

        const auto out = (float) wrap (phase + phaseOffset);
        phase += increment;

        if (phase >= 1.0)
        {
            if (looping)
                phase = wrap (phase);
            else
                finished = true;
        }
        return out;
    }

    /** Current phase without advancing (e.g. for drawing a playhead). */
    float current() const noexcept { return finished ? 1.0f : (float) wrap (phase + phaseOffset); }

    /** Restart the cycle from the beginning. */
    void retrigger() noexcept
    {
        phase = 0.0;
        finished = false;
    }

    /** How many samples one full cycle takes at the current rate. */
    double samplesPerCycle() const noexcept { return increment > 0.0 ? 1.0 / increment : 0.0; }

private:
    static double wrap (double x) noexcept { return x - std::floor (x); }

    double sampleRate = 44100.0;
    double phase = 0.0;
    double increment = 0.0;

    bool synced = true;
    bool lockToSong = true;
    bool looping = true;
    bool finished = false;
    int division = TempoDivisions::defaultIndex;
    float rateHz = 1.0f;
    float phaseOffset = 0.0f;
};

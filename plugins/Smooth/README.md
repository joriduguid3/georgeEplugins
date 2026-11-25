# Smooth

A dynamic resonance suppressor. Smooth keeps listening to the signal, finds
frequencies that stick out (harshness, ringing, build-ups) and turns down only
those frequencies, only while they're sticking out. Unlike a static EQ cut,
nothing is removed when the problem isn't there.

Formats: AU (Logic Pro), VST3, Standalone. Mono or stereo, with an optional
external sidechain.

## Quick start

1. Put Smooth on a track (Logic: Audio FX → Audio Units → Music Plugins → Smooth).
2. Turn **depth** up until you hear the harshness go, then back off a little.
3. Click **delta** to hear only what's being removed. If you hear the "good"
   part of the sound, lower depth or shape the curve. Click delta again to go back.
4. Use **detail**: low for broad build-ups (mud, boom), high for narrow
   ringing resonances (snares, overheads, whistly vocals).
5. **attack**: slower lets transients through untouched.
6. Shape *where* Smooth works: double-click the graph to add a band, drag it
   up (more suppression there) or down (less). Use a Low Cut or High Cut band to
   switch suppression off below/above a frequency.
7. Compare with **bypass** (click-free), or with the **A / B** buttons.

## The window

| Area | What's there |
| --- | --- |
| Left column | **depth**, **detail** (broad ↔ fine), **attack** (fast ↔ slow) |
| Band column | the selected band: **enable**, type (LC/LS/HS/HC/bell/BP/BR/tilt), **width** (octaves), **freq**, **sens** (dB); then **sidechain** on/off, **mix**, **trim** (wet level before the mix), **delta**, **bypass** |
| Graph | dark area = reduction happening right now (scale on the right, dB); white line = depth curve; dots = bands |
| Top strip | hint bar (name / value / help of whatever is under the mouse), preset bar, A / B / copy, undo / redo, **advanced**, **?** (settings) |
| Advanced drawer | mode (Soft/Hard), release, max cut, detail/attack/release tilt, out gain, stereo mode (L/R, M/S), link, focus, quality, phase, low latency (with the resulting latency), sidechain listen, band focus |

Every number box can be dragged up/down or double-clicked to type a value.
Double-clicking a knob resets it.

### Graph mouse controls

| Action | Result |
| --- | --- |
| Double-click empty space | add a bell band there (up to 8 bands) |
| Right-click empty space | add a band of any type |
| Drag a dot | move it (frequency left/right, sens up/down). Hold Option/Alt for fine moves |
| Shift- or Cmd-click / drag a box | select several bands; dragging moves them all |
| Mouse wheel over a dot | change width |
| Drag the pink range markers | change the selected band's width |
| Double-click a dot | enable / bypass that band |
| Right-click a dot | type, enable/bypass, **listen** (Delta or Solo), stereo focus, delete |
| Delete / Backspace | delete the selected bands. Cmd+A selects all |

## Controls in detail

- **Mode, Soft**: compares each frequency with its neighbours (the spectral
  envelope), so it reacts to *relative* peaks and behaves the same at any input
  level. Best for vocals and dynamic sources.
- **Mode, Hard**: compares each frequency with a fixed internal threshold
  (pink-weighted), so loud harmonics get cut even when their neighbours are
  just as loud. Stronger, more "processed", good for sound design.
- **Depth** (0–20): overall amount. In Soft mode 10 flattens a resonance down
  to its surroundings, and 20 goes past that. In Hard mode it also lowers the threshold.
- **Detail** (0–10): width of the cuts, from about 1/2 octave down to 1/24 octave.
- **Attack / Release**: how fast cuts appear and disappear, per frequency.
- **Detail / Attack / Release Tilt**: make those settings different in the
  lows vs. the highs (+ = more detail / faster in the highs). Example: Attack
  Tilt +50% keeps bass punch while the highs are caught quickly.
- **Max Cut**: no frequency is ever reduced by more than this.
- **Stereo mode**: process Left/Right, or Mid/Side.
- **Link**: 100% means both channels get identical cuts from a combined
  analysis (keeps the stereo image); 0% means fully independent.
- **Focus**: shift processing towards L/Mid (−) or R/Side (+).
- **Band focus**: the same, per band (right-click a dot, or the advanced drawer).
- **Trim / Mix / Out Gain**: trim sets the processed level *before* the mix
  (for level-matching), mix blends with the dry signal, out gain sets the final level.
- **Delta**: hear what is removed. **Band listen** (right-click a dot): hear
  only that band's range, either what's removed there (Delta) or the input
  there (Solo).
- **Bypass**: a click-free crossfade, also used for the host's bypass button.

### Quality and latency

| Setting | Re-analysis rate (hop) | Latency at 44.1/48 kHz |
| --- | --- | --- |
| Normal, minimum phase | every 512 samples | 1024 samples (~21 ms) |
| High / Ultra | every 256 / 128 samples | same |
| Linear phase | (as set) | 1536 samples (~32 ms) |
| **Low Latency** on | Normal, minimum phase, no lookahead | **0 samples** |

At 88.2/96 kHz the FFT doubles (and at 176.4/192 kHz it doubles again), so
latency in samples doubles too but stays about the same in milliseconds.
Logic compensates latency automatically. Use Low Latency while recording.

**Quality lock** and **low latency lock** (in the ? menu) keep those settings
when you change presets.

## External sidechain (Logic Pro)

1. Click the **sidechain** power button in Smooth's band column.
2. In the plugin window header, pick the source track in Logic's **Side Chain** menu.
3. Now the sidechain decides *which* frequencies get cut, and the cuts are
   applied to this track. Example: put Smooth on a music bus and sidechain the
   lead vocal. The bus makes room only where, and only when, the vocal is
   singing. The factory preset *Vocal Space (Sidechain)* is a starting point.
4. **sc listen** (advanced drawer) lets you hear the sidechain input.

"no input" under the button means the sidechain is switched on but the host
isn't providing a sidechain input. In that case Smooth keeps analysing the
track itself. If the input exists but is silent, nothing gets cut.

## Presets

- **Factory presets** in categories: General, Vocals, Drums, Instruments, Bass,
  Mix Bus, Mastering, Sound Design.
- Click the preset name to open the **browser**: filter by all / factory /
  user / favourites and by category, search, and see a **preview** of the depth
  curve and main settings before loading.
- **Save current as...** stores a user preset with a name and category in
  `~/Music/Smooth/Presets/<name>.smoothpreset`. Saving with an existing name
  overwrites it, which is how you edit or re-categorise one. Factory presets are
  read-only, so load one and save it under a new name.
- **Favourite** and **default** (the preset new instances start with) are in
  the browser; the default can also be set from the ? menu.
- Global options (favourites, default, locks, window size, tooltips, ...)
  live in `~/Music/Smooth/Settings.xml`.
- Presets and projects carry a state version. Parameters added in later
  versions get their defaults when an older preset or project is loaded.

**Undo / redo** (buttons or Cmd+Z / Shift+Cmd+Z) covers parameter changes and
factory-preset loads. Loading a user preset or switching A/B starts a fresh
undo history. **A / B** keeps two complete setups. "copy" copies the current
one to the other slot. A/B slots aren't saved with the project.

## How it works

```
detection (input or sidechain) ─► FFT every hop ─► ResonanceDetector ─► Attack/Release ─► FIR design
                                                   (Soft/Hard, Detail,   (per bin, tilts)   (min or linear phase)
                                                    depth curve, Max Cut)                          │
audio ─► lookahead ─────────────────────────────────────────────────────────────────────► time-varying FIR ─► trim/mix/delta/out/bypass
```

Each hop, Smooth builds a fresh filter whose response is exactly the wanted
cut curve, and crossfades to it from the previous one (no clicks). In minimum
phase the filter adds no delay of its own; in linear phase it adds half its
length. The same depth-curve maths drives both the audio and the graph.

### Code map

| Path | What |
| --- | --- |
| `Source/Dsp/SpectralTools.h` | octave-based smoothing, frequency helpers |
| `Source/Dsp/ResonanceDetector.h` | Soft/Hard detection, Detail, Max Cut; per-bin attack/release |
| `Source/Dsp/FilterDesigner.h` | gain curve → minimum- or linear-phase FIR |
| `Source/Dsp/TimeVaryingFir.h` | zero-latency convolution with crossfaded filter swaps |
| `Source/Dsp/SuppressorEngine.h` | ties it together: hops, lookahead, link, focus, latency |
| `Source/Dsp/DepthCurve.h` | the 8 band shapes and the combined depth curve |
| `Source/Dsp/BandListenFilter.h` | band listen (delta/solo) filters |
| `Source/Core/AnalysisFeed.h` | reduction/spectrum from the audio thread to the graph |
| `Source/Presets/` | factory presets, preset manager, global settings |
| `Source/UI/` | theme, controls, graph, band column, advanced drawer, browser |
| `Tests/` | unit tests (`ctest`), no DAW needed |

## Checking it on your Mac

```bash
./scripts/build-and-validate-mac.sh      # builds, runs tests, auval for both plugins
# or just Smooth:
killall -9 AudioComponentRegistrar 2>/dev/null
auval -v aufx Smth Mplg                  # should end in "AU VALIDATION SUCCEEDED"
```

## Known limitations / not done yet

- **Multichannel / surround (up to 9.1.6)** with channel-set band assignment,
  per-channel enable/solo/delta/depth, link-all/group-link and per-channel
  metering: **not implemented**. Smooth is mono/stereo only. The engine is
  per-channel already, so this is mostly bus layouts, routing and UI.
- **Automatic update checks**: not implemented. The plugin makes no network
  requests (`JUCE_USE_CURL=0`).
- **Linear phase** and **minimum phase** both use a 1024-tap filter at 48 kHz,
  so cuts below ~100 Hz can't be narrower than roughly 50 Hz.
- Changing Quality, Phase or Low Latency resets the filters (a brief dropout)
  and changes the reported latency. Avoid automating them during playback.
- A/B slots and band-listen state aren't saved with the project.
- Undo covers parameters; graph selection isn't part of it.
- The "?" menu holds settings rather than a manual; tooltips can be switched on there.
- Only tested by unit tests and an offscreen render on Linux. It hasn't been
  run in Logic yet, so please run `auval` first.

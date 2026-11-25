# ShaperFaux

A multi-effect modulation plugin. Eleven effects ("Shapers") in one
instance, each driven by its own drawable modulation curve, with tempo sync,
envelope following, MIDI/audio/sidechain triggering and 3-band processing.

Formats: **AU** (Logic Pro), **VST3**, **Standalone**.

## Using it in Logic Pro

1. Build (see the repository README), then open Logic. ShaperFaux appears
   under **Audio FX → Audio Units → Music Plugins → ShaperFaux**.
2. Pick a Shaper on the left, switch it on, and draw a curve.
3. **Sidechain:** in the plugin window's header, use Logic's **Side Chain**
   menu to pick a track. Then set a Shaper's *Source* to `Sidechain` (follow its
   loudness) or *Trigger* to `Sidechain` (restart on its hits).
4. **MIDI triggering:** use the **MIDI** side-chain selector in the same header
   (ShaperFaux is a "MIDI-controlled effect"), route a MIDI track to it, and set
   a Shaper's *Trigger* to `MIDI`. Turn *Loop* off for one-shot envelopes.

## The Shapers

| Shaper | What the curve controls |
| --- | --- |
| VolumeShaper | Gain (ducking, pumping, tremolo, gating) |
| TimeShaper | Playback position (stutter, tape stop, freeze, reverse) |
| PitchShaper | Pitch, ±Range semitones (risers, drops, wobble) |
| FilterShaper | Cutoff between Min and Max (LP/HP/BP/Notch, 12/24 dB) |
| DriveShaper | Drive amount (Soft, Hard, Fold, Tube) |
| CrushShaper | Bit-depth + sample-rate reduction amount |
| LiquidShaper | Sweep position (Phaser, Flanger, Chorus) |
| ReverbShaper | Reverb send or return level |
| NoiseShaper | Noise level (White, Pink, Crackle) |
| PanShaper | Pan position |
| WidthShaper | Stereo width or mid/side balance |

Every Shaper also has: **Source** (LFO / Envelope / Sidechain), **Trigger**
(Sync / Free / MIDI / Audio / Sidechain), **Loop**, **Sync** + **Division** or
**Rate**, **Phase**, **Depth**, **Mix** and **Band** (Full / Low / Mid / High).

## Code map

```
Source/
├── PluginProcessor.*     host interface: buses, state, processBlock
├── PluginEditor.*        the window layout
├── Parameters/           parameter IDs + layout
├── Modulation/           ModShape, Lfo, TempoSync, EnvelopeFollower, TransientDetector
├── Core/                 RealtimeSync (UI→audio hand-over), ScopeCollector
├── Shapers/              Shaper base class, one header per effect, ShaperRegistry
├── Engine/               ShaperEngine (chain order, multiband, triggers), MultibandSplitter
├── Presets/              PresetManager, FactoryPresets
└── UI/                   Theme, ParamControl, ShapeEditor, ChainList, ShaperPanel, GlobalPanel, Scope, PresetBar
Tests/                    unit tests (ShaperFauxTests target, run with ctest)
```

## Adding a new Shaper

1. Add an entry to `ShaperType` / `shaperInfos` in `Shapers/ShaperTypes.h`.
2. Create `Shapers/MyShaper.h` subclassing `Shaper` (copy `PanShaper.h`, the
   simplest one) and implement `prepareEffect`, `processEffect`,
   `neutralModValue` and a static `addParameters`.
3. Add `makeEntry<MyShaper> (ShaperType::...)` in `Shapers/ShaperRegistry.h`.

The UI picks up its parameters automatically.

## Known limitations / ideas for later

- No oversampling yet: DriveShaper and CrushShaper can alias at extreme
  settings. Wrapping them in `juce::dsp::Oversampling` is the next step.
- PitchShaper is a simple two-head delay-line shifter. It adds ~half a window
  of delay and can sound grainy on sustained material; a phase-vocoder or
  granular engine would be smoother.
- The plugin doesn't report latency to the host (PitchShaper/TimeShaper
  are creative effects, so this is usually fine).
- Chain order is changed with arrows; drag-and-drop would be nicer.
- Shape edits aren't part of the host's undo history.
- Mod sources are one-per-Shaper; a full modulation matrix (one LFO driving
  several parameters) would be a larger redesign.

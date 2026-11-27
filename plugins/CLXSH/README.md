# CLXSH

A dynamic sidechain EQ. Put CLXSH on the track or bus that is in the way,
feed it the part you want to hear (vocal, kick, lead...) on the sidechain,
and it cuts the competing frequencies in your track only where, and only
while, the sidechain needs the space. It's not a ducker: the rest of the
spectrum is left alone.

## Quick start (Logic Pro)

1. Insert **CLXSH** on the track or bus to carve (instrument bus, bass,
   synths, room mics): Audio FX → Audio Units → Music Plugins → CLXSH.
2. In the plugin header, pick the source in the **Side Chain** menu (the
   vocal bus, the kick track...). The pill at the top right turns amber:
   *sidechain in*.
3. Under **Source**, choose what that source is (Vocals, Kick, ...).
4. Play the song and press **Learn**. After 6 seconds of the sidechain
   playing (silence doesn't count) CLXSH has its profile. Click again to stop
   earlier (needs at least 1 s).
5. Set **Reduction**, then shape the four **Bands**, **Precision**, **Attack**
   and **Release** by ear. **Delta** lets you hear exactly what is removed.

It works before Learn too: until then the content type's built-in curve is
the profile.

## Controls

| Control | What it does | Range (default) |
| --- | --- | --- |
| Source | Content type of the sidechain: Vocals, Rap, Dialogue, Choir, Bass, Brass, Guitar, Kick, Piano, Snare, Full Range. Weights the analysis towards that source's important frequencies | (Vocals) |
| Learn | Listens to both signals and builds the conflict profile. *reset* forgets it | 6 s of sidechain |
| Mode: Dynamic | Cuts follow the sidechain frame by frame, band by band | default |
| Mode: Steady | The profile is applied as a steady cut while the sidechain part plays (2 s hold): consistent separation without pumping | |
| Reduction | Master: the deepest cut, where the clash is strongest | 0 – 24 dB (6 dB) |
| Low / Low-Mid / High-Mid / High | How much each band is cut, relative to Reduction | 0 – 200 % (100 %) |
| Crossovers | Drag the lines on the display; double-click to reset | 120 Hz, 800 Hz, 5 kHz |
| Precision | Width of the cuts, like Q: low = broad (≈ 2 octaves) and smooth, high = narrow (≈ 1/8 octave) and surgical | 0 – 100 % (50 %) |
| Attack | How fast the cut comes in | 1 – 200 ms (10 ms) |
| Release | How fast it lets go | 10 – 1000 ms (150 ms) |
| Stereo: L/R, M/S | Process left/right, or mid (centre) and side (width) | (L/R) |
| Balance | Where the cut goes: −100 % = left / mid only, +100 % = right / side only, 0 = both | (0 %) |
| Out Gain | Output level | ±12 dB (0 dB) |
| Delta | Hear only what CLXSH removes | |
| Bypass | Click-free bypass (also the host's bypass button) | |

The product description left the crossover frequencies and every numeric
range open. The values above are our choices. They're all in
`Source/Parameters/ParameterLayout.h` if you want different ones; change
them before you use the plugin in real projects.

## The display

- **grey**: your track's spectrum
- **amber**: the sidechain's spectrum
- **teal fill**, hanging from the top (right-hand dB scale): the cut being
  applied right now
- **dashed teal**: the most CLXSH would cut with the current profile, band
  amounts and Reduction
- the four tinted regions are the bands, labelled with their amounts

## Recipes from the description

| Situation | Preset | Notes |
| --- | --- | --- |
| Vocal clarity on an instrument bus | *Vocal Clarity* | Source Vocals, Dynamic, Low band off |
| Guitars vs vocal in the high-mids | *Vocal vs Guitars* | High Precision, mostly the High-Mid band |
| Kick and bass | *Kick vs Bass* | On the bass; Source Kick, fast attack (1 ms), Low band only |
| Kick and synths | *Kick vs Synths* | A second instance on the synth bus |
| Room mic vocal bleed | *Room Mic Vocal Bleed* | M/S, Balance −100 % (mid only): the ambience in the sides stays |
| Dialogue over music | *Dialogue Over Music* | On the music bus |

There are 16 factory presets in all (General, Vocals & Speech, Drums,
Instruments, Recording). Loading a factory preset clears the learned
profile, so press Learn again. **save** stores the settings AND the learned
profile as a user preset in `~/Music/CLXSH/Presets`.

## Latency

CLXSH works on short overlapping FFT frames, so it delays the audio by the
FFT size: **2048 samples (≈ 43 ms) at 44.1/48 kHz**, 4096 at 88.2/96 kHz,
8192 above. It reports this to the host and Logic compensates
automatically. The upside: the cut for each moment is worked out from the
sidechain at that same moment, so it lines up with the kick or the syllable
(it's like look-ahead). It isn't meant for live tracking through the plugin.

## How it works

1. Both signals are cut into 2048-sample frames (75 % overlap) and turned
   into spectra (`Dsp/Stft.h`), then summarised on a 120-band, 1/12-octave
   grid from 20 Hz to 20 kHz (`Dsp/LogBands.h`).
2. **Activity** (Dynamic): each band of the sidechain is compared with the
   sidechain's recent loudest band: fully active within 12 dB, fading out
   36 dB below, and never below -80 dB. **Steady**: one on/off "is the
   sidechain playing" with a 2 s hold.
3. **Profile** (0..1 per band): the content type's curve
   (`Dsp/ContentProfiles.h`), or the learned one.
4. **Learn** (`Dsp/Learner.h`) averages both spectra while the sidechain
   plays and computes a masking estimate: where the sidechain has its
   (content-weighted) energy × where your track also has energy.
5. Conflict = profile × activity, shaped by Precision (smoothing width and
   sharpening), times Reduction and the band curve (four amounts, with
   1/3-octave crossfades at the crossovers) = target cut per band.
6. Attack/Release move the actual cut towards the target. The cut is turned
   into a gain for every FFT bin and applied, per channel (Balance), in L/R
   or M/S (`Dsp/SeparationEngine.h`).

### About "AI-powered"

The analysis is a deterministic spectral-masking estimate, not a trained
neural network. It does the job the description gives the analysis engine
(find the conflicting frequencies so you don't have to carve them by hand),
it runs entirely on your computer and it gives the same result every time. If
you later want a learned model (e.g. trained on stems), `Learner::computeProfile`
is the one function to replace.

## Code map

```
plugins/CLXSH/
├── CMakeLists.txt              plugin + unit test targets
├── Source/
│   ├── PluginProcessor.*       buses (main + sidechain), parameters, state, Learn plumbing
│   ├── PluginEditor.*          the window
│   ├── Parameters/             IDs and ranges
│   ├── Dsp/
│   │   ├── LogBands.h          1/12-octave grid, smoothing, band crossovers
│   │   ├── ContentProfiles.h   the 11 content-type curves
│   │   ├── Stft.h              overlap-add STFT with a sidechain analysis channel
│   │   ├── Learner.h           Learn: masking analysis
│   │   ├── SeparationEngine.h  activity, precision, bands, attack/release, apply
│   │   └── StereoTools.h       M/S and Balance
│   ├── Core/AnalysisFeed.h     audio thread -> display
│   ├── Presets/                factory + user presets
│   └── UI/                     theme, controls, Learn button, analysis display
└── Tests/                      unit tests (ctest)
```

## What isn't done

- Not built or tested on a Mac or in Logic yet: run
  `auval -v aufx Clxs Mplg` first.
- No zero-latency mode (the STFT needs its 43 ms).
- The sidechain is analysed in mono (both sidechain channels summed).
- No A/B slots and no preset browser window (presets are a menu), unlike Smooth.
- Undo covers parameter changes, not Learn results.

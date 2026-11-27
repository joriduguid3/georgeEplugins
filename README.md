# Music Plugins

A collection of custom audio plugins, built with [JUCE](https://juce.com) and CMake.
Each plugin lives in its own folder under `plugins/`.

| Plugin | Formats | Description |
| --- | --- | --- |
| [ShaperFaux](plugins/ShaperFaux) | AU, VST3, Standalone | Multi-effect modulation plugin |
| [Smooth](plugins/Smooth) | AU, VST3, Standalone | Dynamic resonance suppressor |
| [CLXSH](plugins/CLXSH) | AU, VST3, Standalone | Dynamic sidechain EQ: makes space for a sidechain source |

## Requirements (macOS)

- macOS 11 or newer
- Xcode (from the App Store) and its command-line tools: `xcode-select --install`
- CMake 3.22+: `brew install cmake`
- Git

JUCE is downloaded automatically the first time you configure the project.

## Building

```bash
# Configure (first run downloads JUCE, ~1 minute)
cmake -B build -G Xcode

# Build everything in Release
cmake --build build --config Release
```

Prefer Ninja or Makefiles? `cmake -B build -DCMAKE_BUILD_TYPE=Release` then
`cmake --build build` works too.

### One command: build, test, validate

```bash
./scripts/build-and-validate-mac.sh
```

This builds in Release, runs the unit tests and checks the Audio Unit with
Apple's `auval` (the same validation Logic runs). The build also copies the
plugins into `~/Library/Audio/Plug-Ins/Components` (AU) and `.../VST3`, so
Logic finds them on its next scan.

### Unit tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

### If Logic doesn't show the plugin

1. Run the validate script above and check `auval` passes.
2. Logic Pro → Settings → Plug-in Manager → select ShaperFaux → **Reset & Rescan Selection**.

## Repository layout

```
.
├── CMakeLists.txt     # top-level build: finds every plugins/*/CMakeLists.txt
├── cmake/             # shared CMake helpers (JUCE download)
├── scripts/           # build/validate helpers
├── .github/workflows/ # CI: builds + validates on a Mac for every push
└── plugins/           # one folder per plugin
```

## Adding a new plugin

1. Create `plugins/<Name>/CMakeLists.txt` (copy an existing plugin's as a start).
2. Give it a unique 4-character `PLUGIN_CODE`.
3. Re-run `cmake -B build`. It is picked up automatically.

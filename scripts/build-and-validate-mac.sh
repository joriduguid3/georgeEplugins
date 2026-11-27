#!/usr/bin/env bash
# ---------------------------------------------------------------------------
# Builds every plugin in Release, runs the unit tests, and validates the
# Audio Units (ShaperFaux, Smooth, CLXSH) with Apple's `auval` tool (the same check
# Logic Pro runs when it scans plugins).
#
# Usage (from the repository root):
#   ./scripts/build-and-validate-mac.sh
# ---------------------------------------------------------------------------
set -euo pipefail

BUILD_DIR="${BUILD_DIR:-build}"

echo "==> Configuring (first run downloads JUCE)"
cmake -B "$BUILD_DIR" -G Xcode

echo "==> Building Release"
cmake --build "$BUILD_DIR" --config Release --parallel

echo "==> Running unit tests"
ctest --test-dir "$BUILD_DIR" -C Release --output-on-failure

echo "==> Refreshing the Audio Unit cache"
# The AU was copied to ~/Library/Audio/Plug-Ins/Components by the build.
# Restarting the registrar makes macOS notice the new/updated version.
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 2

echo "==> Validating with auval"
# Type 'aumf' = MIDI-controlled effect, subtype 'Shfx', manufacturer 'Mplg'
# (these match the codes in plugins/ShaperFaux/CMakeLists.txt).
auval -v aumf Shfx Mplg

# Smooth: type 'aufx' = plain effect, subtype 'Smth', manufacturer 'Mplg'
# (codes in plugins/Smooth/CMakeLists.txt).
auval -v aufx Smth Mplg

# CLXSH: type 'aufx' = plain effect, subtype 'Clxs', manufacturer 'Mplg'
# (codes in plugins/CLXSH/CMakeLists.txt).
auval -v aufx Clxs Mplg

echo
echo "All good. Open Logic Pro and look for ShaperFaux, Smooth and CLXSH under"
echo "Audio FX > Audio Units > Music Plugins."

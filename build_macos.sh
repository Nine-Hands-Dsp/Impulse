#!/bin/sh
# Impulse (NINE HANDS | DSP) - compilation locale macOS (Xcode + CMake 3.22+ + Git)
# Option : JUCE_DIR=/chemin/vers/JUCE ./build_macos.sh
set -e
cd "$(dirname "$0")"
EXTRA=""
[ -n "$JUCE_DIR" ] && EXTRA="-DJUCE_LOCAL_DIR=$JUCE_DIR"
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" $EXTRA
cmake --build build --config Release --target Impulse_VST3
echo "Plugin compile : build/Impulse_artefacts/Release/VST3/Impulse.vst3"

# Impulse - compilation locale

Version : 1.7.1 (sources completes, sans GitHub).

## Windows
1. Installer : Visual Studio 2022 (charge « Developpement Desktop en C++ »), CMake 3.22 ou plus, Git.
2. Double-cliquer sur `build_windows.bat` (ou le lancer depuis NineHands Compilateur).
3. Resultat : `build\Impulse_artefacts\Release\VST3\Impulse.vst3`.

Options (variables d'environnement avant le lancement) :
- `JUCE_DIR` : dossier JUCE 8.0.15 deja present sur le PC (sinon il est telecharge depuis le depot public de JUCE au premier lancement).
- `VST3_DEST` : dossier ou copier `Impulse.vst3` a la fin (ex. `C:\Program Files\Common Files\VST3`).

## macOS
`./build_macos.sh` (Xcode + CMake + Git), binaire universel arm64 / x86_64.

## Commandes CMake equivalentes
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Impulse_VST3
```

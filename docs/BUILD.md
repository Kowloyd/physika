# Build instructions

Requirements everywhere: **CMake ≥ 3.22**, a C++17 compiler, Git (JUCE 8.0.4 is fetched
automatically). To use a local JUCE checkout: `-DPHYSIKA_JUCE_DIR=/path/to/JUCE`.

Targets: `PHYSIKA_VST3`, `PHYSIKA_AU` (macOS only), `PHYSIKA_Standalone`,
`PhysikaDspTests`, `PhysikaPluginTests`. Output: `build/PHYSIKA_artefacts/<Config>/<Format>/`.

## Windows (VST3, Standalone)
1. Install Visual Studio 2022 (Desktop development with C++) and CMake.
2. In *x64 Native Tools Command Prompt for VS 2022*:
   ```bat
   cmake -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release --parallel
   ctest --test-dir build -C Release --output-on-failure
   ```
3. Copy `build\PHYSIKA_artefacts\Release\VST3\PHYSIKA.vst3` to `C:\Program Files\Common Files\VST3\`.

## macOS — Apple Silicon and Intel (VST3, AU, Standalone)
The project builds a **universal binary** (`arm64;x86_64`) by default.
```bash
xcode-select --install            # or full Xcode
cmake -B build -G Xcode
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```
* Intel-only or Apple-Silicon-only: add `-DCMAKE_OSX_ARCHITECTURES=x86_64` or `=arm64`.
* Install: `PHYSIKA.component` → `~/Library/Audio/Plug-Ins/Components/`, `PHYSIKA.vst3` → `~/Library/Audio/Plug-Ins/VST3/`.
* For distribution, sign and notarise (`codesign --deep --options runtime`, `notarytool`).

### Logic Pro (AU)
* The AU type is `aumf` (*music effect*: audio effect that also receives MIDI, needed for MIDI learn and the Mod-CC source). Logic lists it under *Audio Units → Physika Audio* in audio-effect slots.
* Validate before opening Logic:
  ```bash
  auval -v aumf Phy1 Phyk
  ```
* Then in Logic: *Logic Pro → Settings → Plug-in Manager → Reset & Rescan Selection*.

## Linux (VST3, Standalone)
```bash
sudo apt install build-essential cmake git pkg-config libasound2-dev libjack-jackd2-dev \
     libfreetype-dev libfontconfig1-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
     libxext-dev libxcomposite-dev libgl1-mesa-dev
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure      # GUI tests need a display: xvfb-run ctest ...
cp -r build/PHYSIKA_artefacts/Release/VST3/PHYSIKA.vst3 ~/.vst3/
```
`-DPHYSIKA_MINIMAL_LINUX=ON` builds without XRandR/Xinerama/Xcursor/ALSA/JACK (headless CI);
the Standalone then has no audio device.

## Running the tests
```bash
build/PhysikaDspTests                                     # DSP, no JUCE, no display
xvfb-run build/PhysikaPluginTests_artefacts/Release/PhysikaPluginTests          # integration
xvfb-run build/PhysikaPluginTests_artefacts/Release/PhysikaPluginTests \
         --host-vst3 build/PHYSIKA_artefacts/Release/VST3/PHYSIKA.vst3          # load the built VST3
xvfb-run build/PhysikaPluginTests_artefacts/Release/PhysikaPluginTests --snapshots shots   # GUI PNGs
```
Recommended extra validation per platform: [pluginval](https://github.com/Tracktion/pluginval)
at strictness 10, and `auval` on macOS.

## Continuous integration
`.github/workflows/build.yml` builds and tests on every push:
Windows x64 (newest Visual Studio on the runner, MSVC), macOS (latest runner) universal binary (VST3, AU, Standalone, plus
`auval`) and Ubuntu 24.04. Each job runs the DSP tests, the plug-in tests, the VST3 host test and
pluginval at strictness 10, and uploads the plug-ins as build artefacts
(Actions tab -> a run -> *Artifacts*).

## Regenerating the factory bank
```bash
python3 tools/presets/design_presets.py              # -> Source/plugin/FactoryPresetsExtended.inc
g++ -std=c++17 -O2 -I Source/dsp tools/presets/calibrate.cpp Source/plugin/FactoryPresets.cpp \
    Source/dsp/*.cpp Source/dsp/modules/*.cpp -o calibrate
./calibrate Source/plugin/FactoryPresetsTrim.inc      # measures all presets, writes output trims
```
